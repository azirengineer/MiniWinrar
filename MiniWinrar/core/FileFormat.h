#pragma once
/// @file FileFormat.h
/// @brief Byte layout of the .mwr file (FormatVersion 2) — full specification in docs/en/FORMAT_SPEC.md.
///
/// Terms:
/// - Header: the unencrypted first part of the file that describes how to read the rest.
/// - Signature (magic number): fixed bytes at offset 0 ("MINIWRAR") that identify the format.
/// - Little-endian: multi-byte numbers are stored least significant byte first (0x01B2 -> B2 01).
/// - Entry record: metadata of one file/folder, followed by its data, inside the compressed stream.
/// - Algorithm ID: one header byte per algorithm slot (SymAlgo, KeyWrapAlgo, CompressionAlgo).
///   This file only stores the numbers; the AlgorithmRegistry maps them to bricks.
///
/// Example:
/// @code
///   // Writer: build the header, then one record per entry.
///   HeaderInfo header;
///   header.sym_algo = suite.id();
///   header.key_wrap_algo = public_key.wrap_algorithm();
///   header.compression = codec.id();
///   header.key_id = public_key.key_id();
///   header.enc_session_key = wrapped;
///   std::vector<std::uint8_t> header_bytes;
///   ErrorCode rc = BuildHeader(header, header_bytes);
///
///   // Reader: read the 12-byte prefix first, then the rest of the header.
///   std::uint16_t header_size = 0;
///   rc = PeekHeaderSize(ByteView(file_bytes).subspan(0, kHeaderPrefixSize), header_size);
///   HeaderInfo parsed;
///   rc = ParseHeader(ByteView(file_bytes).subspan(0, header_size), parsed);
/// @endcode
#include <cstdint>
#include <vector>

#include "core/Bytes.h"
#include "core/KeyId.h"
#include "core/Metadata.h"
#include "core/Error.h"

namespace mwr
{

constexpr std::uint8_t kSignature[8] = {'M', 'I', 'N', 'I', 'W', 'R', 'A', 'R'};  ///< Magic bytes.
constexpr std::uint16_t kFormatVersion = 2;                                       ///< Bumped when the layout changes.
constexpr std::size_t kHeaderFixedSize = 50;                ///< Header bytes before EncSessionKey.
constexpr std::uint8_t kArchiveSingleFile = 1;              ///< ArchiveType: one file.
constexpr std::uint8_t kArchiveFolder = 2;                  ///< ArchiveType: a folder tree.
constexpr std::uint32_t kDefaultChunkSize = 1024 * 1024;    ///< 1 MiB of plaintext per chunk.
constexpr std::uint32_t kMaxChunkSize = 64u * 1024 * 1024;  ///< Reader limit (memory safety).
/// EntryVersion written by this program: atime, ctime, mtime, type, size, path, extension.
constexpr std::uint16_t kEntryVersion = 2;
/// Older EntryVersion, still readable: also had birthtime (i64) and attributes (u32), now ignored.
constexpr std::uint16_t kEntryVersionLegacy = 1;

/// @brief Values of the header. EncSessionKey is the session key encrypted with the recipient's
///        RSA public key: the header carries everything needed to recover the session key.
struct HeaderInfo
{
    std::uint8_t sym_algo = 0;       ///< Chunk cipher suite ID (ICipherSuite::id()).
    std::uint8_t key_wrap_algo = 0;  ///< Key-wrap algorithm ID (IPublicKey::wrap_algorithm()).
    std::uint8_t compression = 0;    ///< Compression codec ID (ICompressionCodec::id()).
    std::uint8_t archive_type = kArchiveSingleFile;
    std::uint64_t original_size = 0;  ///< "File Size": total size of all file contents.
    KeyId key_id{};                   ///< Which key pair can open the file.
    std::uint32_t chunk_size = kDefaultChunkSize;
    std::uint32_t entry_count = 0;              ///< Number of entries (files + folders).
    std::vector<std::uint8_t> enc_session_key;  ///< Session key wrapped with the recipient's public key.
};

/// @brief Serializes the header (50 + N bytes, little-endian).
/// @param[in]  header Field values.
/// @param[out] out    Header bytes.
/// @return kOk, or kInvalidData if EncSessionKey has an invalid length.
ErrorCode BuildHeader(const HeaderInfo& header, std::vector<std::uint8_t>& out);

/// @brief Parses and validates a header (signature, version, sizes, archive type).
///        Whether the algorithm IDs are supported is decided later by the AlgorithmRegistry.
/// @param[in] bytes Exactly HeaderSize bytes (read the first 12 bytes, then the rest; see
///                  PeekHeaderSize()).
/// @param[out] out Header values.
/// @return kOk, or kInvalidData naming the bad field.
ErrorCode ParseHeader(ByteView bytes, HeaderInfo& out);

/// @brief Reads Signature, FormatVersion and HeaderSize from the first kHeaderPrefixSize bytes.
/// @param[out] header_size HeaderSize field.
/// @return kOk, or kInvalidData for a wrong signature / unsupported version.
ErrorCode PeekHeaderSize(ByteView prefix, std::uint16_t& header_size);
constexpr std::size_t kHeaderPrefixSize = 12;  ///< Signature (8) + FormatVersion (2) + HeaderSize (2).

/// @brief Serializes an entry record: [u32 EntryLen][EntryLen bytes of metadata].
/// @param[in] meta Entry metadata; meta.path must be set. The data (meta.size bytes) is written
///                 right after the record by the caller.
/// @param[out] out Record bytes.
ErrorCode BuildEntryRecord(const FileMetadata& meta, std::vector<std::uint8_t>& out);

/// Largest valid EntryLen: fixed fields of the larger (legacy) layout + two strings of at most 65535 bytes.
constexpr std::uint32_t kMaxEntryLen = 51 + 0xFFFF + 2 + 0xFFFF;

/// @brief Parses the body of an entry record (the EntryLen bytes after the u32 length field).
///        Accepts EntryVersion 2 and the legacy EntryVersion 1 (its birthtime and attributes are skipped).
/// @param[out] out Metadata (path and extension as UTF-8, size = DataSize).
/// @return kOk, or kInvalidData (also for an unknown EntryVersion).
ErrorCode ParseEntryRecord(ByteView body, FileMetadata& out);

}  // namespace mwr
