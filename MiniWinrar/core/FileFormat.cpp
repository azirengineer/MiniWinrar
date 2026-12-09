#include "core/FileFormat.h"

#include <cstring>
#include <utility>

#include "core/Bytes.h"

namespace mwr
{

ErrorCode BuildHeader(const HeaderInfo& header, std::vector<std::uint8_t>& out)
{
    if (header.enc_session_key.empty() || header.enc_session_key.size() > 0xFFFF - kHeaderFixedSize)
    {
        return SetError(ErrorCode::kInvalidData, "Invalid EncSessionKey length");
    }
    const auto header_size = static_cast<std::uint16_t>(kHeaderFixedSize + header.enc_session_key.size());

    ByteWriter w;
    w.Bytes(ByteView(kSignature));                                     //  0 Signature
    w.U16(kFormatVersion);                                             //  8 FormatVersion
    w.U16(header_size);                                                // 10 HeaderSize
    w.U8(header.sym_algo);                                             // 12 SymAlgo
    w.U8(header.key_wrap_algo);                                        // 13 KeyWrapAlgo
    w.U8(header.compression);                                          // 14 CompressionAlgo
    w.U8(header.archive_type);                                         // 15 ArchiveType
    w.U64(header.original_size);                                       // 16 OriginalSize
    w.Bytes(ByteView(header.key_id));                                  // 24 KeyID
    w.U32(header.chunk_size);                                          // 40 ChunkSize
    w.U32(header.entry_count);                                         // 44 EntryCount
    w.U16(static_cast<std::uint16_t>(header.enc_session_key.size()));  // 48 EncSessionKeyLen
    w.Bytes(ByteView(header.enc_session_key));                         // 50 EncSessionKey

    if (w.size() != header_size)
    {
        return SetError(ErrorCode::kInternalError, "Header length does not match HeaderSize");
    }
    out = w.Take();
    return ErrorCode::kOk;
}

ErrorCode BuildEntryRecord(const FileMetadata& meta, std::vector<std::uint8_t>& out)
{
    if (meta.path.empty() || meta.path.size() > 0xFFFF || meta.extension.size() > 0xFFFF)
    {
        return SetError(ErrorCode::kInvalidData, "Invalid entry path or extension length: " + meta.path);
    }
    ByteWriter body;
    body.U16(kEntryVersion);
    body.I64(meta.atime_ms);
    body.I64(meta.ctime_ms);
    body.I64(meta.mtime_ms);
    body.U8(static_cast<std::uint8_t>(meta.file_type));
    body.U64(meta.size);
    body.U16(static_cast<std::uint16_t>(meta.path.size()));
    body.Bytes(AsBytes(meta.path));
    body.U16(static_cast<std::uint16_t>(meta.extension.size()));
    body.Bytes(AsBytes(meta.extension));

    ByteWriter record;
    record.U32(static_cast<std::uint32_t>(body.size()));
    record.Bytes(ByteView(body.data()));
    out = record.Take();
    return ErrorCode::kOk;
}

ErrorCode PeekHeaderSize(ByteView prefix, std::uint16_t& header_size)
{
    if (prefix.size() < kHeaderPrefixSize)
    {
        return SetError(ErrorCode::kInvalidData, "File too short - header is truncated");
    }
    if (std::memcmp(prefix.data(), kSignature, sizeof(kSignature)) != 0)
    {
        return SetError(ErrorCode::kInvalidData, "Invalid signature - not a MiniWinrar (.mwr) file");
    }
    ByteReader r(prefix.subspan(sizeof(kSignature)));
    const std::uint16_t version = r.U16();
    const std::uint16_t size = r.U16();
    if (version != kFormatVersion)
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported format version " + std::to_string(version));
    }
    if (size <= kHeaderFixedSize)
    {
        return SetError(ErrorCode::kInvalidData, "Invalid header size: " + std::to_string(size));
    }
    header_size = size;
    return ErrorCode::kOk;
}

ErrorCode ParseHeader(ByteView bytes, HeaderInfo& out)
{
    std::uint16_t header_size = 0;
    ErrorCode rc = PeekHeaderSize(bytes, header_size);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (bytes.size() != header_size)
    {
        return SetError(ErrorCode::kInvalidData, "File too short - header is truncated");
    }

    ByteReader r(bytes.subspan(kHeaderPrefixSize));
    HeaderInfo h;
    h.sym_algo = r.U8();
    h.key_wrap_algo = r.U8();
    h.compression = r.U8();
    h.archive_type = r.U8();
    h.original_size = r.U64();
    const ByteView key_id = r.Bytes(kKeyIdSize);
    h.chunk_size = r.U32();
    h.entry_count = r.U32();
    const std::uint16_t enc_length = r.U16();
    const ByteView enc_session_key = r.Bytes(enc_length);
    if (!r.ok() || r.remaining() != 0 || kHeaderFixedSize + enc_length != header_size)
    {
        return SetError(ErrorCode::kInvalidData, "EncSessionKeyLen does not match HeaderSize");
    }
    std::memcpy(h.key_id.data(), key_id.data(), h.key_id.size());
    h.enc_session_key.assign(enc_session_key.begin(), enc_session_key.end());

    if (h.archive_type != kArchiveSingleFile && h.archive_type != kArchiveFolder)
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported ArchiveType " + std::to_string(h.archive_type));
    }
    if (h.chunk_size == 0 || h.chunk_size > kMaxChunkSize)
    {
        return SetError(ErrorCode::kInvalidData, "Invalid ChunkSize: " + std::to_string(h.chunk_size));
    }
    if (h.entry_count == 0 || (h.archive_type == kArchiveSingleFile && h.entry_count != 1))
    {
        return SetError(ErrorCode::kInvalidData, "Invalid EntryCount: " + std::to_string(h.entry_count));
    }
    out = std::move(h);
    return ErrorCode::kOk;
}

ErrorCode ParseEntryRecord(ByteView body, FileMetadata& out)
{
    ByteReader r(body);
    FileMetadata meta;
    const std::uint16_t version = r.U16();
    if (!r.ok() || (version != kEntryVersion && version != kEntryVersionLegacy))
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported entry version " + std::to_string(version));
    }
    const bool legacy = version == kEntryVersionLegacy;
    meta.atime_ms = r.I64();
    meta.ctime_ms = r.I64();
    meta.mtime_ms = r.I64();
    if (legacy)
    {
        r.I64();  // birthtime: no longer used
    }
    const std::uint8_t file_type = r.U8();
    if (legacy)
    {
        r.U32();  // attributes: no longer used
    }
    meta.size = r.U64();
    const ByteView path = r.Bytes(r.U16());
    const ByteView extension = r.Bytes(r.U16());
    if (!r.ok() || r.remaining() != 0)
    {
        return SetError(ErrorCode::kInvalidData, "Malformed entry record");
    }
    if (file_type != static_cast<std::uint8_t>(FileType::kRegular) &&
        file_type != static_cast<std::uint8_t>(FileType::kDirectory))
    {
        return SetError(ErrorCode::kInvalidData, "Unsupported entry file type " + std::to_string(file_type));
    }
    meta.file_type = static_cast<FileType>(file_type);
    if (meta.file_type == FileType::kDirectory && meta.size != 0)
    {
        return SetError(ErrorCode::kInvalidData, "Directory entry with data");
    }
    meta.path.assign(path.begin(), path.end());
    meta.extension.assign(extension.begin(), extension.end());
    out = std::move(meta);
    return ErrorCode::kOk;
}

}  // namespace mwr
