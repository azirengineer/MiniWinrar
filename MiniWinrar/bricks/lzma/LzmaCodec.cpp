#include "bricks/lzma/LzmaCodec.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <Alloc.h>
#include <Lzma2Dec.h>
#include <Lzma2Enc.h>
#include <Threads.h>

namespace mwr
{
namespace lzma
{

/// @brief 7-Zip compression level: 5 = "Normal" (32 MiB dictionary, binary-tree match finder).
static const int kLevel = 5;

/// @brief Largest dictionary the reader accepts: LZMA2 property 32 = 256 MiB. The decompressor
///        allocates a buffer of the dictionary size, so a forged property byte (up to 4 GiB) must
///        not be able to request more memory than this.
static const unsigned kMaxDictionaryProperty = 32;

/// @brief Input bytes handed to the encoder thread but not yet consumed. Feed() waits when the
///        queue reaches this size, so memory stays bounded however much is fed.
static const std::size_t kMaxQueuedInput = 4 * 1024 * 1024;

/// @brief The encoder thread's consumed prefix of the queue is erased once it reaches this size.
static const std::size_t kCompactThreshold = 1024 * 1024;

/// @brief Text for an SRes code (the LZMA SDK's error number type, see 7zTypes.h).
static const char* SdkErrorName(SRes res)
{
    switch (res)
    {
        case SZ_ERROR_DATA:
            return "data error";
        case SZ_ERROR_MEM:
            return "out of memory";
        case SZ_ERROR_UNSUPPORTED:
            return "unsupported properties";
        case SZ_ERROR_PARAM:
            return "invalid parameter";
        case SZ_ERROR_INPUT_EOF:
            return "unexpected end of input";
        case SZ_ERROR_READ:
            return "read callback failed";
        case SZ_ERROR_WRITE:
            return "write callback failed";
        case SZ_ERROR_THREAD:
            return "thread error";
        default:
            return "error";
    }
}

/// @brief Records a failed LZMA SDK call with its SRes code and text.
/// @param[in] code      Error category to report.
/// @param[in] operation What failed, e.g. "LZMA2 compression".
/// @param[in] res       SRes returned by the SDK.
/// @return `code`.
static ErrorCode SetSdkError(ErrorCode code, const char* operation, SRes res)
{
    return SetError(code, std::string(operation) + " failed (LZMA SDK error " + std::to_string(res) + ": " +
                              SdkErrorName(res) + ")");
}

// ------------------------------------------------------------------------------------ compressor

/// @brief Incremental LZMA2 compressor.
///
/// The SDK encoder PULLS its input through a read callback (ISeqInStream) until the input ends,
/// while ICompressor is PUSHED piece by piece through Feed(). The two are joined by running the
/// encoder on its own thread (the "worker"):
/// - Feed() appends to a bounded input queue and wakes the worker; it waits when the queue is full.
/// - The worker's read callback takes bytes from the queue and waits when it is empty.
/// - The worker's write callback appends compressed bytes to an output buffer, which Feed() and
///   Finish() move to the caller.
/// - Finish() marks the end of input and waits for the worker to finish the stream.
/// The shared fields are guarded by a critical section (a lock: one thread at a time).
class LzmaCompressor final : public ICompressor
{
public:
    /// @brief Creates the encoder, writes the property byte and starts the worker thread.
    static ErrorCode Create(std::unique_ptr<ICompressor>& out)
    {
        std::unique_ptr<LzmaCompressor> compressor(new LzmaCompressor());
        const ErrorCode rc = compressor->Start();
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        out = std::move(compressor);
        return ErrorCode::kOk;
    }

    ~LzmaCompressor() override
    {
        if (Thread_WasCreated(&thread_))
        {
            // Ended early (an error elsewhere): make the read callback fail so the encoder stops.
            CriticalSection_Enter(&lock_);
            abort_ = true;
            CriticalSection_Leave(&lock_);
            Event_Set(&data_event_);
            Thread_Wait_Close(&thread_);
        }
        if (encoder_ != nullptr)
        {
            Lzma2Enc_Destroy(encoder_);
        }
        Event_Close(&data_event_);
        Event_Close(&space_event_);
        if (lock_ready_)
        {
            CriticalSection_Delete(&lock_);
        }
    }
    // The worker thread and the C callbacks keep pointers to this object: never copy or move it.
    LzmaCompressor(const LzmaCompressor&) = delete;
    LzmaCompressor& operator=(const LzmaCompressor&) = delete;

    ErrorCode Feed(ByteView input, std::vector<std::uint8_t>& output) override
    {
        if (finished_)
        {
            return SetError(ErrorCode::kInternalError, "Compressor used after Finish()");
        }
        while (!input.empty())
        {
            CriticalSection_Enter(&lock_);
            while (!worker_done_ && queue_.size() - queue_pos_ >= kMaxQueuedInput)
            {
                CriticalSection_Leave(&lock_);
                Event_Wait(&space_event_);
                CriticalSection_Enter(&lock_);
            }
            if (worker_done_)
            {
                CriticalSection_Leave(&lock_);
                return WorkerStoppedEarly();
            }
            const std::size_t take = input.size() < kMaxQueuedInput ? input.size() : kMaxQueuedInput;
            queue_.insert(queue_.end(), input.data(), input.data() + take);
            CriticalSection_Leave(&lock_);
            Event_Set(&data_event_);
            input = input.subspan(take);
        }
        TakeOutput(output);
        return ErrorCode::kOk;
    }

    ErrorCode Finish(std::vector<std::uint8_t>& output) override
    {
        if (finished_)
        {
            return ErrorCode::kOk;
        }
        CriticalSection_Enter(&lock_);
        end_of_input_ = true;
        CriticalSection_Leave(&lock_);
        Event_Set(&data_event_);

        const WRes wait = Thread_Wait_Close(&thread_);
        if (wait != 0)
        {
            return SetError(
                ErrorCode::kCompressionFailure,
                "LZMA2 compression failed: cannot wait for the encoder thread (error " + std::to_string(wait) + ")");
        }
        if (worker_result_ != SZ_OK)
        {
            return SetSdkError(ErrorCode::kCompressionFailure, "LZMA2 compression", worker_result_);
        }
        TakeOutput(output);
        finished_ = true;
        return ErrorCode::kOk;
    }

private:
    /// @brief C read callback object: the SDK calls vt.Read(&vt, ...); `owner` leads back here.
    struct InStream
    {
        ISeqInStream vt;
        LzmaCompressor* owner;
    };
    /// @brief C write callback object.
    struct OutStream
    {
        ISeqOutStream vt;
        LzmaCompressor* owner;
    };

    LzmaCompressor()
    {
        Thread_CONSTRUCT(&thread_);
        Event_Construct(&data_event_);
        Event_Construct(&space_event_);
        in_stream_.vt.Read = &ReadCallback;
        in_stream_.owner = this;
        out_stream_.vt.Write = &WriteCallback;
        out_stream_.owner = this;
    }

    /// @brief Sets up the lock, events and encoder, then starts the worker thread.
    ErrorCode Start()
    {
        WRes wres = CriticalSection_Init(&lock_);
        if (wres == 0)
        {
            lock_ready_ = true;
            wres = AutoResetEvent_CreateNotSignaled(&data_event_);
        }
        if (wres == 0)
        {
            wres = AutoResetEvent_CreateNotSignaled(&space_event_);
        }
        if (wres != 0)
        {
            return SetError(
                ErrorCode::kCompressionFailure,
                "LZMA2 compression failed: cannot create a lock or event (error " + std::to_string(wres) + ")");
        }

        encoder_ = Lzma2Enc_Create(&g_Alloc, &g_BigAlloc);
        if (encoder_ == nullptr)
        {
            return SetSdkError(ErrorCode::kCompressionFailure, "Lzma2Enc_Create", SZ_ERROR_MEM);
        }
        CLzma2EncProps props;
        Lzma2EncProps_Init(&props);
        props.lzmaProps.level = kLevel;
        // One solid stream: every file can match data of earlier files (best ratio). The match
        // finder still uses 2 threads (lzmaProps.numThreads defaults to 2 at this level).
        props.blockSize = LZMA2_ENC_PROPS_BLOCK_SIZE_SOLID;
        const SRes res = Lzma2Enc_SetProps(encoder_, &props);
        if (res != SZ_OK)
        {
            return SetSdkError(ErrorCode::kCompressionFailure, "Lzma2Enc_SetProps", res);
        }
        // The stream starts with the property byte (dictionary size) the decompressor needs.
        output_.push_back(Lzma2Enc_WriteProperties(encoder_));

        wres = Thread_Create(&thread_, &WorkerMain, this);
        if (wres != 0)
        {
            return SetError(
                ErrorCode::kCompressionFailure,
                "LZMA2 compression failed: cannot start the encoder thread (error " + std::to_string(wres) + ")");
        }
        return ErrorCode::kOk;
    }

    /// @brief Worker thread: runs the whole encoding, pulling input through ReadCallback.
    static THREAD_FUNC_DECL WorkerMain(void* param)
    {
        LzmaCompressor* self = static_cast<LzmaCompressor*>(param);
        const SRes res = Lzma2Enc_Encode2(self->encoder_, &self->out_stream_.vt, nullptr, nullptr, &self->in_stream_.vt,
                                          nullptr, 0, nullptr);
        CriticalSection_Enter(&self->lock_);
        self->worker_result_ = res;
        self->worker_done_ = true;
        CriticalSection_Leave(&self->lock_);
        Event_Set(&self->space_event_);  // a Feed() waiting for space must not wait forever
        return THREAD_FUNC_RET_ZERO;
    }

    /// @brief Read callback (worker thread): copies up to *size queued bytes into buf.
    ///        *size = 0 on return means "end of input".
    static SRes ReadCallback(ISeqInStreamPtr stream, void* buf, size_t* size)
    {
        LzmaCompressor* self = reinterpret_cast<const InStream*>(stream)->owner;
        CriticalSection_Enter(&self->lock_);
        while (self->queue_pos_ == self->queue_.size() && !self->end_of_input_ && !self->abort_)
        {
            CriticalSection_Leave(&self->lock_);
            Event_Wait(&self->data_event_);
            CriticalSection_Enter(&self->lock_);
        }
        if (self->abort_)
        {
            CriticalSection_Leave(&self->lock_);
            *size = 0;
            return SZ_ERROR_READ;
        }
        const std::size_t available = self->queue_.size() - self->queue_pos_;
        const std::size_t n = *size < available ? *size : available;
        if (n > 0)
        {
            std::memcpy(buf, self->queue_.data() + self->queue_pos_, n);
        }
        self->queue_pos_ += n;
        if (self->queue_pos_ == self->queue_.size())
        {
            self->queue_.clear();
            self->queue_pos_ = 0;
        }
        else if (self->queue_pos_ >= kCompactThreshold)
        {
            self->queue_.erase(self->queue_.begin(),
                               self->queue_.begin() + static_cast<std::ptrdiff_t>(self->queue_pos_));
            self->queue_pos_ = 0;
        }
        CriticalSection_Leave(&self->lock_);
        Event_Set(&self->space_event_);
        *size = n;
        return SZ_OK;
    }

    /// @brief Write callback (worker thread): keeps compressed bytes for the next Feed()/Finish().
    /// @return Bytes accepted; anything other than `size` makes the encoder fail with SZ_ERROR_WRITE.
    static size_t WriteCallback(ISeqOutStreamPtr stream, const void* buf, size_t size)
    {
        LzmaCompressor* self = reinterpret_cast<const OutStream*>(stream)->owner;
        const std::uint8_t* bytes = static_cast<const std::uint8_t*>(buf);
        CriticalSection_Enter(&self->lock_);
        self->output_.insert(self->output_.end(), bytes, bytes + size);
        CriticalSection_Leave(&self->lock_);
        return size;
    }

    /// @brief Appends the compressed bytes produced so far to `output`.
    void TakeOutput(std::vector<std::uint8_t>& output)
    {
        CriticalSection_Enter(&lock_);
        output.insert(output.end(), output_.begin(), output_.end());
        output_.clear();
        CriticalSection_Leave(&lock_);
    }

    /// @brief The encoder ended before Finish(): report its error (lock not held).
    ErrorCode WorkerStoppedEarly()
    {
        if (worker_result_ != SZ_OK)
        {
            return SetSdkError(ErrorCode::kCompressionFailure, "LZMA2 compression", worker_result_);
        }
        return SetError(ErrorCode::kInternalError, "LZMA2 encoder ended before the end of input");
    }

    CLzma2EncHandle encoder_ = nullptr;
    CThread thread_;
    CCriticalSection lock_;
    bool lock_ready_ = false;
    CAutoResetEvent data_event_;   ///< Set when input is queued, or at end of input / abort.
    CAutoResetEvent space_event_;  ///< Set when the worker consumed input, or has ended.
    InStream in_stream_;
    OutStream out_stream_;
    bool finished_ = false;  ///< Finish() succeeded (caller thread only).

    // Shared with the worker thread, guarded by lock_:
    std::vector<std::uint8_t> queue_;  ///< Input not consumed yet starts at queue_pos_.
    std::size_t queue_pos_ = 0;
    std::vector<std::uint8_t> output_;  ///< Compressed bytes not handed to the caller yet.
    bool end_of_input_ = false;
    bool abort_ = false;
    bool worker_done_ = false;
    SRes worker_result_ = SZ_OK;
};

// ---------------------------------------------------------------------------------- decompressor

/// @brief Incremental LZMA2 decompressor: reads the property byte, then decodes packets.
class LzmaDecompressor final : public IDecompressor
{
public:
    static ErrorCode Create(std::unique_ptr<IDecompressor>& out)
    {
        out.reset(new LzmaDecompressor());
        return ErrorCode::kOk;
    }

    ~LzmaDecompressor() override
    {
        if (allocated_)
        {
            Lzma2Dec_Free(&decoder_, &g_Alloc);
        }
    }
    LzmaDecompressor(const LzmaDecompressor&) = delete;
    LzmaDecompressor& operator=(const LzmaDecompressor&) = delete;

    ErrorCode Decompress(ByteView& input, MutableByteView output, std::size_t& produced) override
    {
        produced = 0;
        if (finished_ || output.empty())
        {
            return ErrorCode::kOk;
        }
        if (!allocated_)
        {
            if (input.empty())
            {
                return ErrorCode::kOk;
            }
            const ErrorCode rc = Begin(input[0]);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            input = input.subspan(1);
        }

        SizeT out_size = output.size();
        SizeT in_size = input.size();
        ELzmaStatus status = LZMA_STATUS_NOT_SPECIFIED;
        const SRes res =
            Lzma2Dec_DecodeToBuf(&decoder_, output.data(), &out_size, input.data(), &in_size, LZMA_FINISH_ANY, &status);
        input = input.subspan(in_size);
        if (res != SZ_OK)
        {
            return SetSdkError(ErrorCode::kInvalidData, "Decompression (LZMA2)", res);
        }
        produced = out_size;
        if (status == LZMA_STATUS_FINISHED_WITH_MARK)
        {
            finished_ = true;
        }
        return ErrorCode::kOk;
    }

    bool finished() const noexcept override
    {
        return finished_;
    }

    /// @brief LZMA2 has an end marker (control byte 0): running out of input before it is truncation.
    ErrorCode Finish() override
    {
        if (!finished_)
        {
            return SetError(ErrorCode::kInvalidData, "Compressed data is truncated");
        }
        return ErrorCode::kOk;
    }

private:
    LzmaDecompressor()
    {
        Lzma2Dec_CONSTRUCT(&decoder_);
    }

    /// @brief Checks the property byte and allocates the dictionary it asks for.
    ErrorCode Begin(std::uint8_t property)
    {
        if (property > kMaxDictionaryProperty)
        {
            return SetError(ErrorCode::kInvalidData,
                            "Unsupported LZMA2 dictionary size (property " + std::to_string(property) + ")");
        }
        const SRes res = Lzma2Dec_Allocate(&decoder_, property, &g_Alloc);
        if (res == SZ_ERROR_MEM)
        {
            return SetSdkError(ErrorCode::kCompressionFailure, "Lzma2Dec_Allocate", res);
        }
        if (res != SZ_OK)
        {
            return SetSdkError(ErrorCode::kInvalidData, "Lzma2Dec_Allocate", res);
        }
        allocated_ = true;
        Lzma2Dec_Init(&decoder_);
        return ErrorCode::kOk;
    }

    CLzma2Dec decoder_;
    bool allocated_ = false;  ///< The property byte was read and the dictionary allocated.
    bool finished_ = false;
};

// ------------------------------------------------------------------------------------- LzmaCodec

std::string LzmaCodec::description() const
{
    return "LZMA2 level 5, 32 MiB dictionary (LZMA SDK 25.01)";
}

ErrorCode LzmaCodec::CreateCompressor(std::unique_ptr<ICompressor>& out) const
{
    return LzmaCompressor::Create(out);
}

ErrorCode LzmaCodec::CreateDecompressor(std::unique_ptr<IDecompressor>& out) const
{
    return LzmaDecompressor::Create(out);
}

}  // namespace lzma
}  // namespace mwr
