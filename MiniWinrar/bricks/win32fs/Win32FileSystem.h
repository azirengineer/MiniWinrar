#pragma once
/// @file Win32FileSystem.h
/// @brief Brick "file system" for Windows: implements IFileSystem with the Win32 API
///        (CreateFileW, MoveFileExW, FindFirstFileExW...). No <filesystem>/<fstream>, no exceptions.
///
/// Depends on: core (interfaces) and platform/windows (handles, error messages).
///
/// Terms:
/// - Win32 API: the C functions of Windows. The "W" suffix means the wide (UTF-16) version
///   that supports every language in file names.
/// - FILETIME: Windows time format, 100-nanosecond intervals since 1601-01-01 UTC; converted
///   here to and from the Unix milliseconds stored in the archive.
///
/// Example:
/// @code
///   win32fs::Win32FileSystem fs;  // stateless: share one instance
///   std::wstring full;
///   ErrorCode rc = fs.FullPath(L"..\\docs", full);  // absolute, normalized
///   if (fs.Exists(full) && fs.IsValidName(L"report.txt"))
///   {
///       std::wstring path = fs.Join(full, L"report.txt");
///       FileMetadata meta;
///       rc = fs.Stat(path, meta);
///   }
///   fs.RemoveTree(staging_dir);  // best effort, never follows links
/// @endcode
#include "core/FileSystem.h"

namespace mwr
{
namespace win32fs
{

/// @brief IFileSystem on top of the Win32 API. Stateless: one instance can be shared.
class Win32FileSystem final : public IFileSystem
{
public:
    /// @name IFileSystem (documented in core/FileSystem.h)
    /// @{
    ErrorCode FullPath(const std::wstring& path, std::wstring& out) const override;
    std::wstring Join(const std::wstring& directory, const std::wstring& name) const override;
    std::wstring ParentDirectory(const std::wstring& path) const override;
    std::wstring FileName(const std::wstring& path) const override;
    /// @brief Windows naming rules: no `<>:"|?*`, no trailing '.' or ' ', no reserved device
    ///        names (CON, PRN, AUX, NUL, COM1-9, LPT1-9, also with an extension).
    bool IsValidName(const std::wstring& name) const override;
    /// @brief Case-insensitive comparison (CompareStringOrdinal), like NTFS.
    bool SameName(const std::wstring& a, const std::wstring& b) const override;
    bool Exists(const std::wstring& path) const override;
    ErrorCode Stat(const std::wstring& path, FileMetadata& out) const override;
    ErrorCode List(const std::wstring& directory, std::vector<DirectoryEntry>& out) const override;
    ErrorCode OpenRead(const std::wstring& path, std::unique_ptr<IReadStream>& out) const override;
    ErrorCode Create(const std::wstring& path, CreateMode mode, std::unique_ptr<IWriteStream>& out) const override;
    ErrorCode EnsureDirectory(const std::wstring& path) const override;
    ErrorCode EnsureDirectoryTree(const std::wstring& path) const override;
    ErrorCode Move(const std::wstring& from, const std::wstring& to) const override;
    ErrorCode MoveReplace(const std::wstring& from, const std::wstring& to) const override;
    void RemoveFile(const std::wstring& path) const noexcept override;
    void RemoveTree(const std::wstring& path) const noexcept override;
    ErrorCode SetTimes(const std::wstring& path, const FileMetadata& meta) const override;
    ErrorCode SetAttributes(const std::wstring& path, std::uint32_t attributes) const override;
    /// @}
};

}  // namespace win32fs
}  // namespace mwr
