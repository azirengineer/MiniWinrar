#include "core/Encryptor.h"

#include <memory>
#include <utility>

#include "core/Utf8.h"

namespace mwr
{

constexpr std::size_t kReadBufferSize = 64 * 1024;

/// @brief One file or folder to put into the archive.
struct ArchiveEntry
{
    std::wstring source;  ///< Absolute path on disk.
    FileMetadata meta;    ///< meta.path = path inside the archive ("Project/docs/a.txt").
};

/// @brief What ScanInput() found.
struct ScanResult
{
    std::uint8_t archive_type = 0;      ///< kArchiveSingleFile or kArchiveFolder.
    std::vector<ArchiveEntry> entries;  ///< Pre-order list (a folder precedes its content).
    std::vector<std::string> skipped;   ///< Links that were not followed.
};

/// @brief Deletes a temporary file when the scope ends, unless Keep() was called.
///        Any early `return rc;` therefore leaves no half-written output behind (RAII).
class TempFileGuard
{
public:
    TempFileGuard(const IFileSystem& fs, std::wstring path) : fs_(fs), path_(std::move(path)) {}
    ~TempFileGuard()
    {
        if (!kept_)
        {
            fs_.RemoveFile(path_);
        }
    }
    TempFileGuard(const TempFileGuard&) = delete;
    TempFileGuard& operator=(const TempFileGuard&) = delete;

    /// @brief Success: the file was renamed, nothing to delete.
    void Keep() noexcept
    {
        kept_ = true;
    }

private:
    const IFileSystem& fs_;
    std::wstring path_;
    bool kept_ = false;
};

/// @brief Checks a chunk size against the format limit and the cipher suite's rules.
/// @return kOk, or kInvalidArgument.
static ErrorCode CheckChunkSize(const ICipherSuite& suite, std::uint32_t chunk_size)
{
    if (chunk_size == 0 || chunk_size > kMaxChunkSize || !suite.IsValidChunkSize(chunk_size))
    {
        return SetError(ErrorCode::kInvalidArgument, "Invalid chunk size: " + std::to_string(chunk_size));
    }
    return ErrorCode::kOk;
}

/// @brief Cuts the plaintext stream into chunks, encrypts them and writes them to the file.
///
/// It always keeps 1..chunk_size bytes in reserve, so that Finish() can encrypt the LAST chunk
/// with is_final = true (this flag is authenticated and defeats truncation attacks).
class ChunkWriter
{
public:
    /// @brief Creates a writer.
    /// @param[in] out        Destination stream (must outlive the writer).
    /// @param[in] cipher     Chunk cipher (must outlive the writer).
    /// @param[in] chunk_size Plaintext bytes per chunk, already checked by CheckChunkSize().
    ChunkWriter(IWriteStream& out, IChunkCipher& cipher, std::uint32_t chunk_size)
        : out_(out), cipher_(cipher), chunk_size_(chunk_size)
    {
        pending_.reserve(static_cast<std::size_t>(chunk_size) * 2);
    }

    /// @brief Adds plaintext; writes every complete chunk except the reserve.
    /// @return kOk, an I/O or crypto error, or kInternalError if called after Finish().
    ErrorCode Append(ByteView data)
    {
        if (finished_)
        {
            return SetError(ErrorCode::kInternalError, "ChunkWriter::Append called after Finish()");
        }
        pending_.insert(pending_.end(), data.begin(), data.end());

        // Strictly greater-than: always keep at least one byte for the final chunk.
        std::size_t offset = 0;
        while (pending_.size() - offset > chunk_size_)
        {
            ErrorCode rc = Emit(ByteView(pending_.data() + offset, chunk_size_), false);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            offset += chunk_size_;
        }
        if (offset > 0)
        {
            pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(offset));
        }
        return ErrorCode::kOk;
    }

    /// @brief Writes the remaining bytes as the final chunk.
    ErrorCode Finish()
    {
        if (finished_)
        {
            return ErrorCode::kOk;
        }
        ErrorCode rc = Emit(ByteView(pending_), true);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        pending_.clear();
        finished_ = true;
        return ErrorCode::kOk;
    }

    /// @return Number of chunks written so far.
    std::uint64_t chunk_count() const noexcept
    {
        return index_;
    }

private:
    /// @brief Encrypts one chunk and writes [u32 CipherLen][IV][ciphertext][tag].
    ErrorCode Emit(ByteView plaintext, bool is_final)
    {
        ErrorCode rc = cipher_.Seal(index_, is_final, plaintext, chunk_);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (chunk_.ciphertext.size() > 0xFFFFFFFFu)
        {
            return SetError(ErrorCode::kInternalError, "Chunk ciphertext does not fit the 32-bit length field");
        }

        ByteWriter length;
        length.U32(static_cast<std::uint32_t>(chunk_.ciphertext.size()));
        const ByteView parts[] = {ByteView(length.data()), ByteView(chunk_.iv), ByteView(chunk_.ciphertext),
                                  ByteView(chunk_.tag)};
        for (const ByteView& part : parts)
        {
            rc = out_.Write(part);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
        }
        ++index_;
        return ErrorCode::kOk;
    }

    IWriteStream& out_;
    IChunkCipher& cipher_;
    std::uint32_t chunk_size_;
    std::vector<std::uint8_t> pending_;  ///< Plaintext waiting to fill a chunk.
    SealedChunk chunk_;                  ///< Reused output buffer.
    std::uint64_t index_ = 0;            ///< Index of the next chunk.
    bool finished_ = false;
};

// Depth-first, pre-order walk that never follows links.
static ErrorCode ScanDirectory(const IFileSystem& fs, const std::wstring& directory,
                               const std::string& archive_directory, ScanResult& result)
{
    std::vector<DirectoryEntry> children;
    ErrorCode rc = fs.List(directory, children);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    for (const DirectoryEntry& child : children)
    {
        const std::wstring source = fs.Join(directory, child.name);
        const std::string archive_path = archive_directory + "/" + ToUtf8(child.name);

        FileMetadata meta;
        rc = fs.Stat(source, meta);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (meta.file_type == FileType::kSymlink || meta.file_type == FileType::kUnknown)
        {
            result.skipped.push_back(archive_path);
            continue;
        }
        meta.path = archive_path;
        const bool is_directory = meta.file_type == FileType::kDirectory;
        result.entries.push_back(ArchiveEntry{source, std::move(meta)});
        if (is_directory)
        {
            rc = ScanDirectory(fs, source, archive_path, result);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
        }
    }
    return ErrorCode::kOk;
}

/// @brief Lists the entries to archive for a file or a whole folder.
static ErrorCode ScanInput(const IFileSystem& fs, const std::wstring& input, ScanResult& result)
{
    std::wstring root;
    ErrorCode rc = fs.FullPath(input, root);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    const std::string root_name = ToUtf8(fs.FileName(root));
    if (root_name.empty())
    {
        return SetError(ErrorCode::kInvalidArgument, "Cannot archive a drive root: " + Quote(root));
    }

    FileMetadata root_meta;
    rc = fs.Stat(root, root_meta);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    root_meta.path = root_name;

    switch (root_meta.file_type)
    {
        case FileType::kRegular:
            result.archive_type = kArchiveSingleFile;
            result.entries.push_back(ArchiveEntry{root, std::move(root_meta)});
            return ErrorCode::kOk;
        case FileType::kDirectory:
        {
            result.archive_type = kArchiveFolder;
            result.entries.push_back(ArchiveEntry{root, std::move(root_meta)});
            rc = ScanDirectory(fs, root, root_name, result);
            if (rc != ErrorCode::kOk)
            {
                return rc;
            }
            if (result.entries.size() > 0xFFFFFFFFull)
            {
                return SetError(ErrorCode::kInvalidArgument, "Too many entries");
            }
            return ErrorCode::kOk;
        }
        default:
            return SetError(ErrorCode::kInvalidArgument,
                            "Input must be a regular file or a folder (not a link): " + Quote(root));
    }
}

/// @brief Compresses `data` and passes the compressed bytes to the chunk writer.
static ErrorCode Push(ICompressor& compressor, ChunkWriter& writer, ByteView data,
                      std::vector<std::uint8_t>& compressed)
{
    compressed.clear();
    ErrorCode rc = compressor.Feed(data, compressed);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    return writer.Append(ByteView(compressed));
}

static ErrorCode StreamFileData(const IFileSystem& fs, const ArchiveEntry& entry, ICompressor& compressor,
                                ChunkWriter& writer, std::vector<std::uint8_t>& compressed)
{
    std::unique_ptr<IReadStream> file;
    ErrorCode rc = fs.OpenRead(entry.source, file);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    std::vector<std::uint8_t> buffer(kReadBufferSize);
    std::uint64_t total = 0;
    for (;;)
    {
        std::size_t got = 0;
        rc = file->Read(MutableByteView(buffer), got);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (got == 0)
        {
            break;
        }
        total += got;
        if (total > entry.meta.size)
        {
            break;
        }
        rc = Push(compressor, writer, ByteView(buffer.data(), got), compressed);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
    }
    if (total != entry.meta.size)
    {
        return SetError(ErrorCode::kIoFailure, "File changed while being encrypted: " + Quote(entry.source));
    }
    return ErrorCode::kOk;
}

/// @brief Writes header + all entries into `out` (step 5 of EncryptToMwr).
static ErrorCode WriteArchive(const Components& parts, const EncryptSettings& settings, const ScanResult& scan,
                              ByteView session_key, ByteView header, IWriteStream& out, std::uint64_t& chunk_count)
{
    ErrorCode rc = out.Write(header);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    std::unique_ptr<IChunkCipher> cipher;
    rc = settings.cipher.CreateCipher(session_key, header, cipher);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    std::unique_ptr<ICompressor> compressor;
    rc = settings.compression.CreateCompressor(compressor);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = CheckChunkSize(settings.cipher, settings.chunk_size);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    ChunkWriter writer(out, *cipher, settings.chunk_size);

    std::vector<std::uint8_t> compressed;
    for (const ArchiveEntry& entry : scan.entries)
    {
        std::vector<std::uint8_t> record;
        rc = BuildEntryRecord(entry.meta, record);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        rc = Push(*compressor, writer, ByteView(record), compressed);
        if (rc == ErrorCode::kOk && entry.meta.file_type == FileType::kRegular)
        {
            rc = StreamFileData(parts.fs, entry, *compressor, writer, compressed);
        }
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
    }
    compressed.clear();
    rc = compressor->Finish(compressed);
    if (rc == ErrorCode::kOk)
    {
        rc = writer.Append(ByteView(compressed));
    }
    if (rc == ErrorCode::kOk)
    {
        rc = writer.Finish();
    }
    if (rc == ErrorCode::kOk)
    {
        rc = out.Close();
    }
    chunk_count = writer.chunk_count();
    return rc;
}

ErrorCode EncryptToMwr(const Components& parts, const EncryptSettings& settings, const std::wstring& input,
                       const std::wstring& output, const std::string& key_id_hex, EncryptResult& result)
{
    result = EncryptResult();

    // 1. Public key by key ID.
    std::unique_ptr<IPublicKey> key;
    ErrorCode rc = parts.keys.LoadPublic(key_id_hex, key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    const IPublicKey& public_key = *key;

    // 2. Entries; metadata is collected before any file is opened for reading.
    ScanResult scan;
    rc = ScanInput(parts.fs, input, scan);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    HeaderInfo header_info;
    header_info.sym_algo = settings.cipher.id();
    header_info.key_wrap_algo = public_key.wrap_algorithm();
    header_info.compression = settings.compression.id();
    header_info.chunk_size = settings.chunk_size;
    header_info.archive_type = scan.archive_type;
    header_info.key_id = public_key.key_id();
    header_info.entry_count = static_cast<std::uint32_t>(scan.entries.size());
    for (const ArchiveEntry& entry : scan.entries)
    {
        header_info.original_size += entry.meta.size;
        if (entry.meta.file_type == FileType::kRegular)
        {
            ++result.file_count;
        }
        else
        {
            ++result.directory_count;
        }
    }

    // 3. Fresh session key, wrapped with the recipient's public key into the header.
    //    SecretBytes wipes it on every exit path.
    SecretBytes session_key(settings.cipher.session_key_size());
    rc = parts.random.Fill(session_key.mutable_view());
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = public_key.Wrap(session_key.view(), header_info.enc_session_key);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // 4. Header.
    std::vector<std::uint8_t> header;
    rc = BuildHeader(header_info, header);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    // 5. Write <output>.tmp: header, then compressed (entry record || data ...) in encrypted chunks.
    const std::wstring final_path(output);
    const std::wstring temp_path = final_path + L".tmp";
    TempFileGuard temp_guard(parts.fs, temp_path);
    {
        std::unique_ptr<IWriteStream> out;
        rc = parts.fs.Create(temp_path, CreateMode::kReplace, out);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        rc = WriteArchive(parts, settings, scan, session_key.view(), ByteView(header), *out, result.chunk_count);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
    }

    // 6. Rename .tmp -> output.
    rc = parts.fs.MoveReplace(temp_path, final_path);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    temp_guard.Keep();

    FileMetadata written;
    if (parts.fs.Stat(final_path, written) == ErrorCode::kOk)
    {
        result.output_size = written.size;
    }
    result.original_size = header_info.original_size;
    result.skipped = std::move(scan.skipped);
    result.key_id_hex = ToHex(ByteView(public_key.key_id()));
    return ErrorCode::kOk;
}

}  // namespace mwr
