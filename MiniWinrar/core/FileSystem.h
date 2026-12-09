#pragma once
/// @file FileSystem.h
/// @brief Interface "file system": everything the pipeline needs from the disk.
///
/// The pipeline (Encryptor, Decryptor) and the key store only talk to these interfaces; the
/// application plugs in a concrete brick (bricks/win32fs: Win32FileSystem). Another brick, for
/// example an in-memory file system for tests, can be plugged in without changing the pipeline.
///
/// Paths are std::wstring in the brick's own syntax; only the brick knows separators and naming
/// rules, which is why Join(), ParentDirectory(), IsValidName() and SameName() are part of the
/// interface.
///
/// Terms:
/// - Interface: a class with only pure virtual functions (`= 0`). It says WHAT can be done, a
///   brick that derives from it says HOW.
/// - Stream: sequential access to one open file (read or write from start to end).
/// - Atomic replace: the destination either keeps its old content or gets the complete new file.
///
/// Example:
/// @code
///   // Read a whole small file.
///   std::vector<std::uint8_t> bytes;
///   ErrorCode rc = ReadAll(fs, L"C:\\data\\a.txt", 1024 * 1024, bytes);
///
///   // Write a file atomically: temp file first, then replace the destination.
///   std::unique_ptr<IWriteStream> out;
///   rc = fs.Create(L"C:\\data\\b.txt.tmp", CreateMode::kReplace, out);
///   rc = out->Write(ByteView(bytes));
///   rc = out->Close();  // always call Close(): it reports flush errors
///   rc = fs.MoveReplace(L"C:\\data\\b.txt.tmp", L"C:\\data\\b.txt");
///
///   // Stream a big file piece by piece.
///   std::unique_ptr<IReadStream> in;
///   rc = fs.OpenRead(L"C:\\data\\big.bin", in);
///   std::vector<std::uint8_t> buffer(64 * 1024);
///   std::size_t got = 0;
///   do
///   {
///       rc = ReadFull(*in, MutableByteView(buffer), got);
///       // use buffer[0 .. got)
///   } while (rc == ErrorCode::kOk && got == buffer.size());
///
///   // Walk a folder; never build paths by hand, use Join().
///   std::vector<DirectoryEntry> children;
///   rc = fs.List(L"C:\\data", children);
///   for (const DirectoryEntry& child : children)
///   {
///       std::wstring path = fs.Join(L"C:\\data", child.name);
///   }
/// @endcode
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Bytes.h"
#include "core/Metadata.h"
#include "core/Error.h"

namespace mwr
{

/// @brief An open file for reading, start to end.
class IReadStream
{
public:
    virtual ~IReadStream() = default;
    /// @brief Reads up to buffer.size() bytes.
    /// @param[out] bytes_read Number of bytes read; 0 means end of file.
    virtual ErrorCode Read(MutableByteView buffer, std::size_t& bytes_read) = 0;
    /// @param[out] size Size of the whole file in bytes.
    virtual ErrorCode Size(std::uint64_t& size) const = 0;
};

/// @brief An open file for writing, start to end.
///
/// Close() reports flush/close errors; destroying the stream only releases it, so writers must
/// call Close() explicitly to learn whether the data reached the disk.
class IWriteStream
{
public:
    virtual ~IWriteStream() = default;
    /// @brief Writes all of `data`.
    virtual ErrorCode Write(ByteView data) = 0;
    /// @brief Closes the file and reports errors.
    virtual ErrorCode Close() = 0;
};

/// @brief One child of a directory.
struct DirectoryEntry
{
    std::wstring name;          ///< File or folder name (no path).
    bool is_directory = false;  ///< true for folders (links included: they are not followed).
};

/// @brief How Create() treats an existing file.
enum class CreateMode : std::uint8_t
{
    kNew,      ///< Fail if the file exists.
    kReplace,  ///< Truncate an existing file to 0 bytes.
};

/// @brief The file system brick.
class IFileSystem
{
public:
    virtual ~IFileSystem() = default;

    /// @name Paths
    /// @{
    /// @brief Absolute, normalized path without trailing separators (except a drive root).
    virtual ErrorCode FullPath(const std::wstring& path, std::wstring& out) const = 0;
    /// @brief Joins a directory and a name with exactly one separator.
    virtual std::wstring Join(const std::wstring& directory, const std::wstring& name) const = 0;
    /// @brief Directory part of a path; empty when there is none.
    virtual std::wstring ParentDirectory(const std::wstring& path) const = 0;
    /// @brief Last path component; empty for a drive root.
    virtual std::wstring FileName(const std::wstring& path) const = 0;
    /// @brief Platform naming rules for ONE path segment (e.g. Windows rejects "CON", "a:b",
    ///        names ending in '.' or ' '). Generic rules ("..", separators, control characters)
    ///        are checked by the pipeline itself.
    virtual bool IsValidName(const std::wstring& name) const = 0;
    /// @brief true when two names refer to the same entry (case-insensitive on Windows).
    virtual bool SameName(const std::wstring& a, const std::wstring& b) const = 0;
    /// @}

    /// @name Queries
    /// @{
    /// @return true when a file or directory exists at `path`.
    virtual bool Exists(const std::wstring& path) const = 0;
    /// @brief Times, type, size and extension. Links are inspected, not followed.
    /// @param[out] out Metadata with an empty `path` field (the caller sets the archive path).
    /// @note Call it BEFORE opening the file for reading, because reading may update atime.
    virtual ErrorCode Stat(const std::wstring& path, FileMetadata& out) const = 0;
    /// @brief Children of a directory ("." and ".." excluded), sorted by name.
    virtual ErrorCode List(const std::wstring& directory, std::vector<DirectoryEntry>& out) const = 0;
    /// @}

    /// @name Streams
    /// @{
    /// @brief Opens an existing file for reading.
    virtual ErrorCode OpenRead(const std::wstring& path, std::unique_ptr<IReadStream>& out) const = 0;
    /// @brief Creates a file for writing (see CreateMode).
    virtual ErrorCode Create(const std::wstring& path, CreateMode mode, std::unique_ptr<IWriteStream>& out) const = 0;
    /// @}

    /// @name Changes
    /// @{
    /// @brief Creates the directory if missing (its parent must exist).
    virtual ErrorCode EnsureDirectory(const std::wstring& path) const = 0;
    /// @brief Creates the directory and every missing parent ("mkdir -p").
    virtual ErrorCode EnsureDirectoryTree(const std::wstring& path) const = 0;
    /// @brief Renames a file or directory; fails if `to` exists.
    virtual ErrorCode Move(const std::wstring& from, const std::wstring& to) const = 0;
    /// @brief Renames `from` to `to`, replacing `to` (atomic on the same volume).
    virtual ErrorCode MoveReplace(const std::wstring& from, const std::wstring& to) const = 0;
    /// @brief Deletes a file; does nothing if it does not exist.
    virtual void RemoveFile(const std::wstring& path) const noexcept = 0;
    /// @brief Deletes a directory with everything inside, never following links. Best effort.
    virtual void RemoveTree(const std::wstring& path) const noexcept = 0;
    /// @brief Restores modification and access times (0 = leave unchanged). The creation time is
    ///        not stored in archives, so it stays the time of the extraction.
    virtual ErrorCode SetTimes(const std::wstring& path, const FileMetadata& meta) const = 0;
    /// @brief Sets attribute bits (kAttributeHidden...); used for the staging folder.
    virtual ErrorCode SetAttributes(const std::wstring& path, std::uint32_t attributes) const = 0;
    /// @}
};

/// @brief Reads until `buffer` is full or the end of the stream is reached.
/// @param[out] bytes_read Number of bytes read (less than buffer.size() only at the end).
ErrorCode ReadFull(IReadStream& stream, MutableByteView buffer, std::size_t& bytes_read);

/// @brief Reads a whole (small) file into memory.
/// @param[in]  max_bytes Safety limit; larger files are rejected with kInvalidData.
/// @param[out] out       The file content.
ErrorCode ReadAll(const IFileSystem& fs, const std::wstring& path, std::uint64_t max_bytes,
                  std::vector<std::uint8_t>& out);

/// @brief Creates or truncates a file and writes `data` into it.
ErrorCode WriteAll(const IFileSystem& fs, const std::wstring& path, ByteView data);

}  // namespace mwr
