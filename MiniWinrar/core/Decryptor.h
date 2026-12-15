#pragma once
/// @file Decryptor.h
/// @brief The decryption pipeline (the reverse of Encryptor.h):
///        .mwr -> header -> the private key unwraps the session key stored in the header
///        -> each chunk: verify the tag, then decrypt -> decompress -> entries -> files
///
/// The header's algorithm IDs select the bricks from the AlgorithmRegistry; an ID without a
/// registered brick is reported as "Unsupported ..." (kInvalidData).
///
/// Terms:
/// - Unwrap: decrypt a wrapped (RSA-encrypted) key to get the original session key back.
/// - Staging folder: a hidden temporary folder inside the output directory. Everything is written
///   there first and moved into place only after every check passed, so a failure (wrong key,
///   modified file) never leaves partial output.
/// - Path traversal: an entry name such as "..\..\Windows\x" that tries to write outside the
///   output folder; every entry path is validated before anything is written.
///
/// Example:
/// @code
///   Components parts{fs, random, keys, algorithms};
///
///   // `MiniWinrar info`: header, plus the entries when the private key is in the store.
///   ArchiveInfo info;
///   ErrorCode rc = ReadArchiveInfo(parts, L"C:\\docs.mwr", info);
///   if (rc == ErrorCode::kOk && info.entries_error.empty())
///   {
///       // info.entries holds one FileMetadata per file / folder
///   }
///
///   // `MiniWinrar decrypt`: extract into C:\restored (the old output is kept until success if overwrite).
///   ExtractResult result;
///   rc = DecryptMwr(parts, L"C:\\docs.mwr", L"C:\\restored", false, result);
///   if (rc == ErrorCode::kAuthFailure)
///   {
///       // wrong key or modified file; nothing was written
///   }
/// @endcode
#include <cstdint>
#include <string>
#include <vector>

#include "core/Components.h"
#include "core/FileFormat.h"
#include "core/Metadata.h"
#include "core/Error.h"

namespace mwr
{

/// @brief What `MiniWinrar info` shows: the header, and the entries if the private key is available.
struct ArchiveInfo
{
    HeaderInfo header;
    std::vector<FileMetadata> entries;  ///< Empty when the key is missing (see entries_error).
    std::string entries_error;          ///< Why entries could not be listed; empty on success.
};

/// @brief Summary of a successful extraction.
struct ExtractResult
{
    std::wstring output_path;  ///< Final path of the extracted file or folder.
    HeaderInfo header;
    std::uint32_t file_count = 0;
    std::uint32_t directory_count = 0;
    std::uint64_t bytes_written = 0;    ///< Total size of file contents.
    std::uint64_t chunk_count = 0;      ///< Chunks authenticated and decrypted.
    std::vector<std::string> warnings;  ///< Non-fatal problems (e.g. a timestamp not restored).
};

/// @brief Reads the header and, if the key store has the private key, lists (and fully verifies)
///        every entry without writing anything.
/// @param[out] info Header, and the entries or the reason they could not be listed.
/// @return kOk, or an error when the header itself is invalid or the file cannot be read.
ErrorCode ReadArchiveInfo(const Components& parts, const std::wstring& mwr_path, ArchiveInfo& info);

/// @brief Decrypts and extracts a .mwr file into `out_dir`.
///
/// Steps: parse header -> load private key by KeyID -> unwrap the session key from the header ->
/// decrypt + decompress every entry into a staging folder -> verify the end of the stream ->
/// move into place -> restore modification and access times.
/// @param[in] parts     File system, random generator, key provider (with the matching private
///                      key) and the algorithm registry.
/// @param[in] mwr_path  Encrypted archive.
/// @param[in] out_dir   Directory that receives the file or folder (created if missing).
/// @param[in] overwrite Replace an existing output; the old one is kept as a backup until success.
/// @param[out] result   Summary of the extraction.
/// @return kOk, or an error; on error nothing is left behind.
ErrorCode DecryptMwr(const Components& parts, const std::wstring& mwr_path, const std::wstring& out_dir, bool overwrite,
                     ExtractResult& result);

/// @brief Decrypts and decompresses a single-file .mwr archive into memory; nothing is written to disk.
///
/// The same checks as DecryptMwr (tags, entry path, end of stream, total size), but the file content
/// is returned in `content` instead of being written to a file.
/// @param[in]  parts    File system (to read the archive), key provider (with the private key), registry.
/// @param[in]  mwr_path Encrypted archive; must hold ONE file (made from a file, not a folder).
/// @param[out] content  The decrypted file content; empty on error (no unverified bytes are returned).
/// @param[out] header   The archive header (algorithms, key ID, sizes).
/// @return kOk; kInvalidArgument for a folder archive or one too big for memory; otherwise the
///         errors of DecryptMwr.
ErrorCode DecryptMwrToMemory(const Components& parts, const std::wstring& mwr_path, std::vector<std::uint8_t>& content,
                             HeaderInfo& header);

/// @brief Checks one entry path against the archive layout, the generic rules ("..", separators,
///        control characters) and the file system's own naming rules (IFileSystem::IsValidName).
/// @param[in]     fs       File system the entry will be written to.
/// @param[in]     header   Archive header (archive type).
/// @param[in]     meta     Entry to check (meta.path uses '/' separators, UTF-8).
/// @param[in]     index    Position of the entry (0 = root).
/// @param[in,out] top_name Name of the top-level item: set by entry 0, compared for the others.
/// @param[out]    relative Relative path built with IFileSystem::Join.
/// @return kOk, or kInvalidData for unsafe names ("..", "CON", "a:b", names ending in '.' or ' ',
///         entries outside the root folder...).
ErrorCode ValidateEntryPath(const IFileSystem& fs, const HeaderInfo& header, const FileMetadata& meta,
                            std::uint32_t index, std::wstring& top_name, std::wstring& relative);

}  // namespace mwr
