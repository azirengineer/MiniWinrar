#include "core/Decryptor.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "core/KeyId.h"
#include "core/Utf8.h"

namespace mwr
{

constexpr std::size_t kCopyBufferSize = 64 * 1024;

static ErrorCode Truncated(const std::string& where)
{
    return SetError(ErrorCode::kInvalidData, "File is truncated " + std::string(where));
}

// ------------------------------------------------------------------------------------- ChunkReader

/// @brief Reads chunks [u32 CipherLen][IV][Ciphertext][Tag] one by one, authenticates and decrypts them.
///
/// A chunk is the final one exactly when it ends at the end of the file; that flag is
/// authenticated, so cutting chunks off the end (truncation) is detected.
class ChunkReader
{
public:
    ChunkReader(IReadStream& in, std::uint64_t file_size, std::uint64_t offset, const IChunkCipher& cipher,
                const ICipherSuite& suite, std::uint32_t chunk_size)
        : in_(in), file_size_(file_size), offset_(offset), cipher_(cipher), suite_(suite), chunk_size_(chunk_size)
    {
        chunk_.iv.resize(suite.iv_size());
        chunk_.tag.resize(suite.tag_size());
    }

    /// @brief Decrypts the next chunk into `plaintext`.
    /// @param[out] has_chunk true if a chunk was read, false after the final chunk.
    ErrorCode Next(std::vector<std::uint8_t>& plaintext, bool& has_chunk)
    {
        has_chunk = false;
        if (final_)
        {
            return ErrorCode::kOk;
        }

        std::uint8_t length_bytes[4] = {};
        std::size_t got = 0;
        ErrorCode rc = ReadFull(in_, MutableByteView(length_bytes), got);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (got == 0)
        {
            return Truncated("- final chunk is missing");
        }
        if (got < sizeof(length_bytes))
        {
            return Truncated("inside a chunk");
        }
        ByteReader reader{ByteView(length_bytes)};
        const std::uint32_t length = reader.U32();
        if (!suite_.IsValidCiphertextSize(length, chunk_size_))
        {
            return SetError(ErrorCode::kInvalidData,
                            "Invalid length of chunk " + std::to_string(index_) + ": " + std::to_string(length));
        }

        chunk_.ciphertext.resize(length);
        const MutableByteView parts[] = {MutableByteView(chunk_.iv), MutableByteView(chunk_.ciphertext),
                                         MutableByteView(chunk_.tag)};
        for (const MutableByteView& part : parts)
        {
            std::size_t read = 0;
            rc = ReadFull(in_, part, read);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            if (read != part.size())
            {
                return Truncated("inside a chunk");
            }
        }
        offset_ += sizeof(length_bytes) + chunk_.iv.size() + length + chunk_.tag.size();
        const bool is_final = offset_ == file_size_;

        rc = cipher_.Open(index_, is_final, chunk_, plaintext);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (!is_final && plaintext.size() != chunk_size_)
        {
            return SetError(ErrorCode::kInvalidData, "Chunk " + std::to_string(index_) + " has an invalid size");
        }
        ++index_;
        final_ = is_final;
        has_chunk = true;
        return ErrorCode::kOk;
    }

    /// @return Number of chunks decrypted so far.
    std::uint64_t chunk_count() const noexcept
    {
        return index_;
    }

private:
    IReadStream& in_;
    std::uint64_t file_size_;
    std::uint64_t offset_;  ///< Bytes of the file consumed so far (header + chunks).
    const IChunkCipher& cipher_;
    const ICipherSuite& suite_;
    std::uint32_t chunk_size_;
    SealedChunk chunk_;  ///< Reused read buffer.
    std::uint64_t index_ = 0;
    bool final_ = false;
};

// ------------------------------------------------------------------------------------- PlainReader

/// @brief The decrypted and decompressed content as a byte stream:
///        [Entry record 0][Data 0][Entry record 1][Data 1]...
class PlainReader
{
public:
    PlainReader(ChunkReader& chunks, IDecompressor& decompressor) : chunks_(chunks), decompressor_(decompressor) {}

    /// @brief Reads up to out.size() bytes.
    /// @param[out] bytes_read Bytes read; 0 means the content has ended.
    ErrorCode Read(MutableByteView out, std::size_t& bytes_read)
    {
        bytes_read = 0;
        if (out.empty())
        {
            return ErrorCode::kOk;
        }
        for (;;)
        {
            if (ended_ || decompressor_.finished())
            {
                ended_ = true;
                return ErrorCode::kOk;
            }
            ByteView input(buffer_.data() + pos_, buffer_.size() - pos_);
            if (input.empty() && !chunks_done_)
            {
                ErrorCode rc = Refill();
                if (rc != ErrorCode::kOk)
                {
                    return rc;
                }
                continue;
            }
            // Also called with NO input left: a decompressor may still hold buffered bits (e.g.
            // DEFLATE's end-of-stream marker) when the previous call filled the output exactly.
            const std::size_t before = input.size();
            std::size_t produced = 0;
            ErrorCode rc = decompressor_.Decompress(input, out, produced);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            pos_ = buffer_.size() - input.size();
            if (produced > 0)
            {
                bytes_read = produced;
                return ErrorCode::kOk;
            }
            if (decompressor_.finished())
            {
                ended_ = true;
                return ErrorCode::kOk;
            }
            if (before == 0)
            {
                // Every chunk was read and nothing more comes out: may the stream end here?
                rc = decompressor_.Finish();
                if (rc != ErrorCode::kOk)
                {
                    return rc;
                }
                ended_ = true;
                return ErrorCode::kOk;
            }
            if (input.size() == before)
            {
                return SetError(ErrorCode::kInvalidData, "Compressed data is corrupt");
            }
        }
    }

    /// @brief Reads exactly out.size() bytes.
    ErrorCode ReadExact(MutableByteView out)
    {
        while (!out.empty())
        {
            std::size_t got = 0;
            ErrorCode rc = Read(out, got);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            if (got == 0)
            {
                return SetError(ErrorCode::kInvalidData, "File data is truncated");
            }
            out = out.subspan(got);
        }
        return ErrorCode::kOk;
    }

    /// @brief After the last entry: no more content, compressed stream ended, final chunk authenticated.
    ErrorCode VerifyEnd()
    {
        std::uint8_t extra = 0;
        std::size_t got = 0;
        ErrorCode rc = Read(MutableByteView(&extra, 1), got);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (got != 0)
        {
            return SetError(ErrorCode::kInvalidData, "Unexpected data after the last entry");
        }
        // Read the remaining chunks too: they must be authenticated and must not carry data.
        while (pos_ == buffer_.size() && !chunks_done_)
        {
            rc = Refill();
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
        }
        if (pos_ != buffer_.size())
        {
            return SetError(ErrorCode::kInvalidData, "Unexpected data after the compressed stream");
        }
        return ErrorCode::kOk;
    }

private:
    ErrorCode Refill()
    {
        bool has_chunk = false;
        ErrorCode rc = chunks_.Next(buffer_, has_chunk);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (!has_chunk)
        {
            buffer_.clear();
            chunks_done_ = true;
        }
        pos_ = 0;
        return ErrorCode::kOk;
    }

    ChunkReader& chunks_;
    IDecompressor& decompressor_;
    std::vector<std::uint8_t> buffer_;  ///< Plaintext of the current chunk.
    std::size_t pos_ = 0;               ///< Bytes of buffer_ already used.
    bool chunks_done_ = false;          ///< The final chunk has been read.
    bool ended_ = false;                ///< The decompressed content has ended.
};

// ---------------------------------------------------------------------------------- OpenedArchive

/// @brief An open .mwr file whose header was parsed and whose algorithms are available.
struct OpenedArchive
{
    std::unique_ptr<IReadStream> file;
    std::uint64_t file_size = 0;
    std::vector<std::uint8_t> raw_header;  ///< Exact header bytes (authenticated by every chunk).
    HeaderInfo header;
    const ICipherSuite* cipher = nullptr;            ///< Brick for header.sym_algo (never null after OpenArchive).
    const ICompressionCodec* compression = nullptr;  ///< Brick for header.compression (never null).
};

/// @brief Picks the bricks named by the header from the registry.
static ErrorCode ResolveAlgorithms(const AlgorithmRegistry& algorithms, OpenedArchive& archive)
{
    const HeaderInfo& h = archive.header;
    archive.cipher = algorithms.FindCipher(h.sym_algo);
    if (archive.cipher == nullptr)
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported SymAlgo " + std::to_string(h.sym_algo));
    }
    if (algorithms.FindKeyWrap(h.key_wrap_algo) == nullptr)
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported KeyWrapAlgo " + std::to_string(h.key_wrap_algo));
    }
    archive.compression = algorithms.FindCompression(h.compression);
    if (archive.compression == nullptr)
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported CompressionAlgo " + std::to_string(h.compression));
    }
    if (!archive.cipher->IsValidChunkSize(h.chunk_size))
    {
        return SetError(ErrorCode::kInvalidData, "Invalid ChunkSize: " + std::to_string(h.chunk_size));
    }
    return ErrorCode::kOk;
}

static ErrorCode OpenArchive(const Components& parts, const std::wstring& path, OpenedArchive& archive)
{
    ErrorCode rc = parts.fs.OpenRead(std::wstring(path), archive.file);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    IReadStream& in = *archive.file;
    rc = in.Size(archive.file_size);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    std::vector<std::uint8_t>& raw = archive.raw_header;
    raw.resize(kHeaderPrefixSize);
    std::size_t got = 0;
    rc = ReadFull(in, MutableByteView(raw), got);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (got != raw.size())
    {
        return SetError(ErrorCode::kInvalidData, "File too short - header is truncated");
    }
    std::uint16_t header_size = 0;
    rc = PeekHeaderSize(ByteView(raw), header_size);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    raw.resize(header_size);
    rc = ReadFull(in, MutableByteView(raw).subspan(kHeaderPrefixSize), got);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (got != raw.size() - kHeaderPrefixSize)
    {
        return SetError(ErrorCode::kInvalidData, "File too short - header is truncated");
    }
    rc = ParseHeader(ByteView(raw), archive.header);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    return ResolveAlgorithms(parts.algorithms, archive);
}

/// @brief Loads the private key named by the header's KeyID and unwraps the session key with it.
/// @param[out] cipher The chunk cipher for this file.
static ErrorCode UnwrapSessionKey(const Components& parts, const OpenedArchive& archive,
                                  std::unique_ptr<IChunkCipher>& cipher)
{
    std::unique_ptr<IPrivateKey> key;
    ErrorCode rc = parts.keys.LoadPrivate(archive.header.key_id, key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (key->public_key().wrap_algorithm() != archive.header.key_wrap_algo)
    {
        return SetError(ErrorCode::kInvalidData, "Key " + ToHex(ByteView(archive.header.key_id)) +
                                                     " does not use KeyWrapAlgo " +
                                                     std::to_string(archive.header.key_wrap_algo));
    }
    SecretBytes session_key;
    rc = key->Unwrap(ByteView(archive.header.enc_session_key), session_key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (session_key.size() != archive.cipher->session_key_size())
    {
        return SetError(ErrorCode::kAuthFailure, "Session key has an invalid length");
    }
    return archive.cipher->CreateCipher(session_key.view(), ByteView(archive.raw_header), cipher);
}

/// @brief Reads entry record + data for every entry and calls `visit` for each one.
///
/// `visit(meta, relative_path, plain)` must consume exactly meta.size bytes of data from `plain`
/// and return an ErrorCode. Afterwards the end of the stream and the total size are verified.
template <typename Visitor>
static ErrorCode ForEachEntry(const IFileSystem& fs, OpenedArchive& archive, const IChunkCipher& cipher, Visitor visit,
                              std::uint64_t& chunk_count)
{
    const HeaderInfo& h = archive.header;
    ChunkReader chunks(*archive.file, archive.file_size, archive.raw_header.size(), cipher, *archive.cipher,
                       h.chunk_size);
    std::unique_ptr<IDecompressor> decompressor;
    ErrorCode rc = archive.compression->CreateDecompressor(decompressor);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    PlainReader plain(chunks, *decompressor);

    std::wstring top_name;
    std::uint64_t total = 0;
    std::vector<std::uint8_t> record;
    for (std::uint32_t i = 0; i < h.entry_count; ++i)
    {
        std::uint8_t length_bytes[4] = {};
        rc = plain.ReadExact(MutableByteView(length_bytes));
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        ByteReader reader{ByteView(length_bytes)};
        const std::uint32_t length = reader.U32();
        if (length > kMaxEntryLen)
        {
            return SetError(ErrorCode::kInvalidData, "Invalid entry record length");
        }
        record.resize(length);
        rc = plain.ReadExact(MutableByteView(record));
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }

        FileMetadata meta;
        rc = ParseEntryRecord(ByteView(record), meta);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        std::wstring relative;
        rc = ValidateEntryPath(fs, h, meta, i, top_name, relative);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (meta.size > h.original_size - total)
        {
            return SetError(ErrorCode::kInvalidData, "Entry sizes exceed the header's File Size");
        }
        rc = visit(meta, relative, plain);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        total += meta.size;
    }

    rc = plain.VerifyEnd();
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (total != h.original_size)
    {
        return SetError(ErrorCode::kInvalidData, "Total size (" + std::to_string(total) + ") differs from header (" +
                                                     std::to_string(h.original_size) + ")");
    }
    chunk_count = chunks.chunk_count();
    return ErrorCode::kOk;
}

/// @brief Copies `count` bytes of entry data from `plain` to `out` (nullptr = discard).
static ErrorCode CopyData(PlainReader& plain, IWriteStream* out, std::uint64_t count)
{
    std::vector<std::uint8_t> buffer(kCopyBufferSize);
    while (count > 0)
    {
        const std::size_t step = count < buffer.size() ? static_cast<std::size_t>(count) : buffer.size();
        const MutableByteView part = MutableByteView(buffer).subspan(0, step);
        ErrorCode rc = plain.ReadExact(part);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (out != nullptr)
        {
            rc = out->Write(part);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
        }
        count -= step;
    }
    return ErrorCode::kOk;
}

/// @brief Non-fatal failure (a timestamp or attribute not restored): keep its message as a warning.
static void AddWarning(ExtractResult& result, ErrorCode rc)
{
    if (rc != ErrorCode::kOk)
    {
        result.warnings.push_back(LastErrorMessage());
    }
}

/// @brief Deletes the staging folder (and any backup inside it) when the scope ends (RAII).
class StagingGuard
{
public:
    StagingGuard(const IFileSystem& fs, std::wstring path) : fs_(fs), path_(std::move(path)) {}
    ~StagingGuard()
    {
        fs_.RemoveTree(path_);
    }
    StagingGuard(const StagingGuard&) = delete;
    StagingGuard& operator=(const StagingGuard&) = delete;

private:
    const IFileSystem& fs_;
    std::wstring path_;
};

/// @brief Moves staging\<top> to root\<top>. With overwrite, an existing item is first moved to a
///        backup inside staging (deleted with it later) and moved back if the final move fails.
static ErrorCode MoveIntoPlace(const IFileSystem& fs, const std::wstring& staging, const std::wstring& root,
                               const std::wstring& top, bool overwrite, std::wstring& final_path)
{
    final_path = fs.Join(root, top);
    const std::wstring source = fs.Join(staging, top);
    std::wstring backup;
    if (fs.Exists(final_path))
    {
        if (!overwrite)
        {
            return SetError(ErrorCode::kIoFailure,
                            "Output already exists: " + Quote(final_path) + " (use --overwrite)");
        }
        backup = fs.Join(staging, L".old-" + top);
        ErrorCode rc = fs.Move(final_path, backup);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
    }
    ErrorCode rc = fs.Move(source, final_path);
    if (rc != ErrorCode::kOk && !backup.empty() && !fs.Exists(final_path))
    {
        // Best-effort rollback. It may record its own error, so the original message is kept
        // and recorded again afterwards.
        const std::string message = LastErrorMessage();
        if (fs.Move(backup, final_path) != ErrorCode::kOk)
        {
            // Nothing more can be done; the old item stays in the staging folder's backup.
        }
        return SetError(rc, message);
    }
    return rc;
}

/// @brief Rules every file system shares: no empty name, no "." or "..", no separator and no
///        control character (bytes 0-31).
static bool IsGenericSafeSegment(const std::wstring& segment)
{
    if (segment.empty() || segment == L"." || segment == L"..")
    {
        return false;
    }
    for (const wchar_t c : segment)
    {
        if (c < 32 || c == L'/' || c == L'\\')
        {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------------------- public API

ErrorCode ValidateEntryPath(const IFileSystem& fs, const HeaderInfo& header, const FileMetadata& meta,
                            std::uint32_t index, std::wstring& top_name, std::wstring& relative)
{
    const std::string unsafe = "Unsafe entry path: " + meta.path;
    std::wstring wide;
    if (FromUtf8Strict(meta.path, wide) != ErrorCode::kOk || wide.empty())
    {
        return SetError(ErrorCode::kInvalidData, unsafe);
    }

    // Split at '/' into segments: "root/docs/a.txt" -> {"root", "docs", "a.txt"}.
    std::vector<std::wstring> segments;
    std::size_t start = 0;
    for (;;)
    {
        const std::size_t slash = wide.find(L'/', start);
        if (slash == std::wstring::npos)
        {
            segments.push_back(wide.substr(start));
            break;
        }
        segments.push_back(wide.substr(start, slash - start));
        start = slash + 1;
    }
    for (const std::wstring& segment : segments)
    {
        if (!IsGenericSafeSegment(segment) || !fs.IsValidName(segment))
        {
            return SetError(ErrorCode::kInvalidData, unsafe);
        }
    }

    const bool is_directory = meta.file_type == FileType::kDirectory;
    if (header.archive_type == kArchiveSingleFile && (is_directory || segments.size() != 1))
    {
        return SetError(ErrorCode::kInvalidData, "Single-file archive contains an unexpected entry: " + meta.path);
    }
    if (header.archive_type == kArchiveFolder && index == 0 && (!is_directory || segments.size() != 1))
    {
        return SetError(ErrorCode::kInvalidData, "First entry of a folder archive must be its root folder");
    }
    if (index == 0)
    {
        top_name = segments[0];
    }
    else if (segments.size() < 2 || !fs.SameName(segments[0], top_name))
    {
        return SetError(ErrorCode::kInvalidData, "Entry outside the archive root folder: " + meta.path);
    }

    std::wstring path;
    for (const std::wstring& segment : segments)
    {
        path = path.empty() ? segment : fs.Join(path, segment);
    }
    relative = std::move(path);
    return ErrorCode::kOk;
}

ErrorCode ReadArchiveInfo(const Components& parts, const std::wstring& mwr_path, ArchiveInfo& info)
{
    info = ArchiveInfo();
    OpenedArchive archive;
    ErrorCode rc = OpenArchive(parts, mwr_path, archive);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    info.header = archive.header;

    std::unique_ptr<IChunkCipher> cipher;
    if (UnwrapSessionKey(parts, archive, cipher) != ErrorCode::kOk)
    {
        info.entries_error = LastErrorMessage();
        return ErrorCode::kOk;
    }
    std::uint64_t chunk_count = 0;
    rc = ForEachEntry(
        parts.fs, archive, *cipher,
        [&info](const FileMetadata& meta, const std::wstring&, PlainReader& plain)
        {
            info.entries.push_back(meta);
            return CopyData(plain, nullptr, meta.size);
        },
        chunk_count);
    if (rc != ErrorCode::kOk)
    {
        info.entries_error = LastErrorMessage();
    }
    return ErrorCode::kOk;
}

ErrorCode DecryptMwr(const Components& parts, const std::wstring& mwr_path, const std::wstring& out_dir, bool overwrite,
                     ExtractResult& result)
{
    const IFileSystem& fs = parts.fs;
    result = ExtractResult();

    // 1. Header, bricks, private key, session key.
    OpenedArchive archive;
    ErrorCode rc = OpenArchive(parts, mwr_path, archive);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::unique_ptr<IChunkCipher> cipher;
    rc = UnwrapSessionKey(parts, archive, cipher);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // 2. Output directory and hidden staging folder inside it (same volume -> moves are renames).
    std::wstring root;
    rc = fs.FullPath(out_dir, root);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = fs.EnsureDirectoryTree(root);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::uint8_t random[6] = {};
    rc = parts.random.Fill(MutableByteView(random));
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    const std::wstring staging = fs.Join(root, L".mwr-extract-" + FromUtf8(ToHex(ByteView(random))));
    rc = fs.EnsureDirectory(staging);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    StagingGuard staging_guard(fs, staging);
    if (fs.SetAttributes(staging, kAttributeHidden) != ErrorCode::kOk)
    {
        // Cosmetic only: a visible staging folder still works.
    }

    // 3. Decrypt + decompress every entry into staging.
    result.header = archive.header;
    std::wstring top_name;
    std::vector<std::pair<std::wstring, FileMetadata>> directories;
    rc = ForEachEntry(
        fs, archive, *cipher,
        [&](const FileMetadata& meta, const std::wstring& relative, PlainReader& plain) -> ErrorCode
        {
            if (top_name.empty())
            {
                top_name = relative;
            }
            const std::wstring target = fs.Join(staging, relative);
            if (meta.file_type == FileType::kDirectory)
            {
                ErrorCode step = fs.EnsureDirectoryTree(target);
                if (step != ErrorCode::kOk)
                {
                    return step;
                }
                directories.emplace_back(relative, meta);
                ++result.directory_count;
                return ErrorCode::kOk;
            }
            ErrorCode step = fs.EnsureDirectoryTree(fs.ParentDirectory(target));
            if (step != ErrorCode::kOk)
            {
                return step;
            }
            std::unique_ptr<IWriteStream> out;
            step = fs.Create(target, CreateMode::kNew, out);
            if (step != ErrorCode::kOk)
            {
                return step;
            }
            step = CopyData(plain, out.get(), meta.size);
            if (step == ErrorCode::kOk)
            {
                step = out->Close();
            }
            if (step != ErrorCode::kOk)
            {
                return step;
            }
            AddWarning(result, fs.SetTimes(target, meta));
            ++result.file_count;
            result.bytes_written += meta.size;
            return ErrorCode::kOk;
        },
        result.chunk_count);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // 4. Every check passed: move into place.
    rc = MoveIntoPlace(fs, staging, root, top_name, overwrite, result.output_path);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // 5. Directory times last and deepest first, because writing into a directory changes its times.
    for (auto it = directories.rbegin(); it != directories.rend(); ++it)
    {
        AddWarning(result, fs.SetTimes(fs.Join(root, it->first), it->second));
    }
    return ErrorCode::kOk;
}

/// @brief Appends `count` bytes of entry data from `plain` to `out`, one buffer at a time, so memory
///        grows with the data actually decrypted rather than with a size claimed by the archive.
static ErrorCode AppendData(PlainReader& plain, std::vector<std::uint8_t>& out, std::uint64_t count)
{
    while (count > 0)
    {
        const std::size_t step = count < kCopyBufferSize ? static_cast<std::size_t>(count) : kCopyBufferSize;
        const std::size_t old_size = out.size();
        out.resize(old_size + step);
        const ErrorCode rc = plain.ReadExact(MutableByteView(out).subspan(old_size, step));
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        count -= step;
    }
    return ErrorCode::kOk;
}

ErrorCode DecryptMwrToMemory(const Components& parts, const std::wstring& mwr_path, std::vector<std::uint8_t>& content,
                             HeaderInfo& header)
{
    content.clear();
    header = HeaderInfo();

    // 1. Header, bricks, private key, session key.
    OpenedArchive archive;
    ErrorCode rc = OpenArchive(parts, mwr_path, archive);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    header = archive.header;
    if (archive.header.archive_type != kArchiveSingleFile)
    {
        return SetError(ErrorCode::kInvalidArgument, "The archive holds a folder, not a single file");
    }
    if (archive.header.original_size > static_cast<std::uint64_t>(content.max_size()))
    {
        return SetError(ErrorCode::kInvalidArgument, "The file is too big to be decrypted into memory");
    }
    std::unique_ptr<IChunkCipher> cipher;
    rc = UnwrapSessionKey(parts, archive, cipher);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // 2. Decrypt + decompress the one entry into `content` (ForEachEntry verifies path, end and size).
    std::uint64_t chunk_count = 0;
    rc = ForEachEntry(
        parts.fs, archive, *cipher,
        [&content](const FileMetadata& meta, const std::wstring&, PlainReader& plain) -> ErrorCode
        {
            if (meta.file_type != FileType::kRegular)
            {
                return SetError(ErrorCode::kInvalidData, "The archive entry is not a regular file");
            }
            return AppendData(plain, content, meta.size);
        },
        chunk_count);
    if (rc != ErrorCode::kOk)
    {
        content.clear();
        content.shrink_to_fit();
        return rc;
    }
    return ErrorCode::kOk;
}

}  // namespace mwr
