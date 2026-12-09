#pragma once
/// @file Metadata.h
/// @brief File metadata (times, type, size) stored for every archive entry.
///
/// Terms:
/// - Metadata: data ABOUT a file (when it changed, its type...), as opposed to its content.
/// - Unix timestamp: milliseconds since 1970-01-01 00:00:00 UTC, stored as int64; 0 = unknown.
/// - Reparse point: an NTFS object that redirects somewhere else (symbolic link, junction).
///   It is never followed, to avoid escaping the folder or looping forever.
///
/// Since EntryVersion 2 the creation time (birthtime) and the attribute bits are no longer stored:
/// an extracted file gets the creation time of the extraction and default attributes.
///
/// Example:
/// @code
///   FileMetadata meta;
///   ErrorCode rc = fs.Stat(L"C:\\docs\\a.pdf", meta);  // call BEFORE opening the file
///   meta.path = "docs/a.pdf";                          // archive path: UTF-8, '/' separators
///   if (meta.file_type == FileType::kSymlink)
///   {
///       // links are skipped, never followed
///   }
/// @endcode
#include <cstdint>
#include <string>

namespace mwr
{

/// @brief Kind of filesystem object (value stored in the entry record).
enum class FileType : std::uint8_t
{
    kUnknown = 0,
    kRegular = 1,    ///< Normal file with content.
    kDirectory = 2,  ///< Folder.
    kSymlink = 3,    ///< Any link / reparse point; skipped by the archiver.
};

/// Attribute bit "hidden" for IFileSystem::SetAttributes (value of Windows FILE_ATTRIBUTE_HIDDEN).
/// Used for the temporary staging folder only; attributes are not stored in archives.
constexpr std::uint32_t kAttributeHidden = 0x02;

/// @brief Everything stored about one entry, except its data.
struct FileMetadata
{
    std::int64_t atime_ms = 0;  ///< Access time: last time the content was read.
    std::int64_t ctime_ms = 0;  ///< Change time: last metadata change.
    std::int64_t mtime_ms = 0;  ///< Modification time: last time the content was written.
    FileType file_type = FileType::kUnknown;
    std::uint64_t size = 0;  ///< Data size in bytes (0 for directories).
    std::string path;        ///< UTF-8 path inside the archive, '/' separators (set by the archiver).
    std::string extension;   ///< UTF-8 file type by extension, e.g. ".pdf".
};

}  // namespace mwr
