#include "bricks/zlib/DeflateCodec.h"

#include <climits>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include <zlib.h>

namespace mwr
{
namespace zlib
{

/// @brief Records a failed zlib call: the zlib return value (Z_DATA_ERROR, Z_MEM_ERROR...) and its
///        text from zError() become the message.
/// @param[in] code      Error category to report.
/// @param[in] operation What failed, e.g. "inflate".
/// @param[in] zlib_rc   Return value of the zlib function.
/// @return `code`.
static ErrorCode SetZlibError(ErrorCode code, const char* operation, int zlib_rc)
{
    return SetError(
        code, std::string(operation) + " failed (zlib error " + std::to_string(zlib_rc) + ": " + zError(zlib_rc) + ")");
}

/// @brief Incremental raw DEFLATE compressor.
class DeflateCompressor final : public ICompressor
{
public:
    /// @brief Initializes zlib (default compression level 6, 32 KiB window).
    static ErrorCode Create(std::unique_ptr<ICompressor>& out)
    {
        std::unique_ptr<DeflateCompressor> compressor(new DeflateCompressor());
        // windowBits = -15 selects raw DEFLATE (no zlib header / Adler-32 trailer).
        const int rc =
            deflateInit2(&compressor->stream_, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
        if (rc != Z_OK)
        {
            return SetZlibError(ErrorCode::kCompressionFailure, "deflateInit2", rc);
        }
        compressor->initialized_ = true;
        out = std::move(compressor);
        return ErrorCode::kOk;
    }

    ~DeflateCompressor() override
    {
        if (initialized_)
        {
            deflateEnd(&stream_);
        }
    }
    // zlib keeps a pointer back to its z_stream, so the object must never be copied or moved.
    DeflateCompressor(const DeflateCompressor&) = delete;
    DeflateCompressor& operator=(const DeflateCompressor&) = delete;

    ErrorCode Feed(ByteView input, std::vector<std::uint8_t>& output) override
    {
        if (finished_)
        {
            return SetError(ErrorCode::kInternalError, "Compressor used after Finish()");
        }
        while (!input.empty())
        {
            const uInt step = input.size() > 0x40000000u ? 0x40000000u : static_cast<uInt>(input.size());
            stream_.next_in = const_cast<Bytef*>(input.data());  // zlib never writes through next_in
            stream_.avail_in = step;
            ErrorCode rc = Run(Z_NO_FLUSH, output);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            input = input.subspan(step);
        }
        return ErrorCode::kOk;
    }

    ErrorCode Finish(std::vector<std::uint8_t>& output) override
    {
        if (finished_)
        {
            return ErrorCode::kOk;
        }
        stream_.next_in = nullptr;
        stream_.avail_in = 0;
        ErrorCode rc = Run(Z_FINISH, output);
        if (rc == ErrorCode::kOk)
        {
            finished_ = true;
        }
        return rc;
    }

private:
    DeflateCompressor() = default;

    /// @brief Calls deflate() until zlib has no more output for this flush mode.
    ErrorCode Run(int flush, std::vector<std::uint8_t>& output)
    {
        const uInt capacity = static_cast<uInt>(out_buffer_.size());
        int rc = Z_OK;
        do
        {
            stream_.next_out = out_buffer_.data();
            stream_.avail_out = capacity;
            rc = deflate(&stream_, flush);
            if (rc == Z_STREAM_ERROR)
            {
                return SetZlibError(ErrorCode::kCompressionFailure, "deflate", rc);
            }
            const std::size_t produced = capacity - stream_.avail_out;
            output.insert(output.end(), out_buffer_.begin(),
                          out_buffer_.begin() + static_cast<std::ptrdiff_t>(produced));
        }
        while (stream_.avail_out == 0 || (flush == Z_FINISH && rc != Z_STREAM_END));
        return ErrorCode::kOk;
    }

    /// @brief Bytes of compressed output collected per deflate() call.
    static constexpr std::size_t kOutBufferSize = 64 * 1024;

    z_stream stream_{};
    /// Output buffer, allocated once on the heap and reused (a 64 KiB local array would sit on
    /// the thread's limited stack at every call).
    std::vector<std::uint8_t> out_buffer_ = std::vector<std::uint8_t>(kOutBufferSize);
    bool initialized_ = false;
    bool finished_ = false;
};

/// @brief Incremental raw DEFLATE decompressor ("inflate" is zlib's name for decompression).
class InflateDecompressor final : public IDecompressor
{
public:
    static ErrorCode Create(std::unique_ptr<IDecompressor>& out)
    {
        std::unique_ptr<InflateDecompressor> decompressor(new InflateDecompressor());
        // windowBits = -15: raw DEFLATE, matching the compressor.
        const int rc = inflateInit2(&decompressor->stream_, -15);
        if (rc != Z_OK)
        {
            return SetZlibError(ErrorCode::kCompressionFailure, "inflateInit2", rc);
        }
        decompressor->initialized_ = true;
        out = std::move(decompressor);
        return ErrorCode::kOk;
    }

    ~InflateDecompressor() override
    {
        if (initialized_)
        {
            inflateEnd(&stream_);
        }
    }
    InflateDecompressor(const InflateDecompressor&) = delete;
    InflateDecompressor& operator=(const InflateDecompressor&) = delete;

    ErrorCode Decompress(ByteView& input, MutableByteView output, std::size_t& produced) override
    {
        produced = 0;
        if (finished_ || output.empty())
        {
            return ErrorCode::kOk;
        }

        const uInt in_size = input.size() > UINT_MAX ? UINT_MAX : static_cast<uInt>(input.size());
        const uInt out_size = output.size() > UINT_MAX ? UINT_MAX : static_cast<uInt>(output.size());
        stream_.next_in = const_cast<Bytef*>(input.data());  // zlib never writes through next_in
        stream_.avail_in = in_size;
        stream_.next_out = output.data();
        stream_.avail_out = out_size;

        const int rc = inflate(&stream_, Z_NO_FLUSH);
        const std::size_t consumed = in_size - stream_.avail_in;
        input = input.subspan(consumed);

        if (rc == Z_STREAM_END)
        {
            finished_ = true;
        }
        else if (rc == Z_BUF_ERROR)
        {
            // No progress possible: needs more input. Not an error by itself.
        }
        else if (rc != Z_OK)
        {
            return SetZlibError(ErrorCode::kInvalidData, "Decompression (inflate)", rc);
        }
        produced = out_size - stream_.avail_out;
        return ErrorCode::kOk;
    }

    bool finished() const noexcept override
    {
        return finished_;
    }

    /// @brief DEFLATE has an end marker: running out of input before it means truncation.
    ErrorCode Finish() override
    {
        if (!finished_)
        {
            return SetError(ErrorCode::kInvalidData, "Compressed data is truncated");
        }
        return ErrorCode::kOk;
    }

private:
    InflateDecompressor() = default;

    z_stream stream_{};
    bool initialized_ = false;
    bool finished_ = false;
};

std::string DeflateCodec::description() const
{
    return std::string("raw DEFLATE (zlib ") + zlibVersion() + ")";
}

ErrorCode DeflateCodec::CreateCompressor(std::unique_ptr<ICompressor>& out) const
{
    return DeflateCompressor::Create(out);
}

ErrorCode DeflateCodec::CreateDecompressor(std::unique_ptr<IDecompressor>& out) const
{
    return InflateDecompressor::Create(out);
}

}  // namespace zlib
}  // namespace mwr
