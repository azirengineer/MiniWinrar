#include "bricks/win32fs/Win32FileSystem.h"

#include <algorithm>
#include <windows.h>

#include "core/Time.h"
#include "core/Utf8.h"
#include "platform/windows/WinError.h"
#include "platform/windows/WinHandles.h"

namespace mwr
{
namespace win32fs
{

constexpr DWORD kMaxIoChunk = 1u << 30;  // keep single ReadFile/WriteFile calls well below 4 GiB
constexpr std::int64_t kEpochDifference = 116444736000000000LL;  // 1601-01-01 -> 1970-01-01 in 100 ns

static bool IsSeparator(wchar_t c) noexcept
{
    return c == L'\\' || c == L'/';
}

/// @brief FILETIME (as a 64-bit number) -> Unix milliseconds; 0 stays 0 ("not set").
static std::int64_t FileTimeToUnixMs(std::int64_t file_time_100ns) noexcept
{
    if (file_time_100ns == 0)
    {
        return 0;
    }
    return (file_time_100ns - kEpochDifference) / 10000;
}

/// @brief Unix milliseconds -> FILETIME; 0 for an unknown time (<= 0 or after year 9999).
static std::int64_t UnixMsToFileTime(std::int64_t unix_ms) noexcept
{
    if (unix_ms <= 0 || unix_ms > kMaxUnixMs)
    {
        return 0;
    }
    return unix_ms * 10000 + kEpochDifference;
}

static FILETIME ToFileTime(std::int64_t value) noexcept
{
    FILETIME ft{};
    ft.dwLowDateTime = static_cast<DWORD>(static_cast<std::uint64_t>(value) & 0xFFFFFFFFu);
    ft.dwHighDateTime = static_cast<DWORD>(static_cast<std::uint64_t>(value) >> 32);
    return ft;
}

/// @brief Extension including the dot ("a.tar.gz" -> ".gz"); empty when there is none or the
///        name starts with its only dot (".profile").
static std::wstring Extension(const std::wstring& file_name)
{
    const std::size_t dot = file_name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0)
    {
        return {};
    }
    return file_name.substr(dot);
}

static ErrorCode OpenErrorCode(DWORD error) noexcept
{
    return (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) ? ErrorCode::kNotFound
                                                                            : ErrorCode::kIoFailure;
}

/// @brief Children with their raw FILE_ATTRIBUTE_* flags (RemoveTree needs ReadOnly/ReparsePoint).
struct RawEntry
{
    std::wstring name;
    DWORD attributes = 0;
};

/// @brief Lists a directory without recording an error (RemoveTree uses it during clean-up).
/// @return ERROR_SUCCESS, or the Win32 error number; the caller decides whether to report it.
static DWORD ListRaw(const std::wstring& directory, const Win32FileSystem& fs, std::vector<RawEntry>& out)
{
    out.clear();
    WIN32_FIND_DATAW data{};
    const std::wstring pattern = fs.Join(directory, L"*");
    UniqueFind find(FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr,
                                     FIND_FIRST_EX_LARGE_FETCH));
    if (!find.valid())
    {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND)
        {
            return ERROR_SUCCESS;
        }
        return error;
    }

    std::vector<RawEntry> entries;
    do
    {
        const std::wstring name(data.cFileName);
        if (name == L"." || name == L"..")
        {
            continue;
        }
        entries.push_back(RawEntry{name, data.dwFileAttributes});
    }
    while (FindNextFileW(find.get(), &data));

    const DWORD error = GetLastError();
    if (error != ERROR_NO_MORE_FILES)
    {
        return error;
    }
    std::sort(entries.begin(), entries.end(),
              [](const RawEntry& a, const RawEntry& b)
              {
                  return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN;
              });
    out = std::move(entries);
    return ERROR_SUCCESS;
}

// ------------------------------------------------------------------------------------------ streams

class Win32ReadStream final : public IReadStream
{
public:
    Win32ReadStream(UniqueFile handle, std::wstring path) noexcept : handle_(std::move(handle)), path_(std::move(path))
    {}

    ErrorCode Read(MutableByteView buffer, std::size_t& bytes_read) override
    {
        bytes_read = 0;
        const DWORD want = static_cast<DWORD>(std::min<std::size_t>(buffer.size(), kMaxIoChunk));
        DWORD got = 0;
        if (!ReadFile(handle_.get(), buffer.data(), want, &got, nullptr))
        {
            return SetWin32Error(ErrorCode::kIoFailure, "Cannot read " + Quote(path_), GetLastError());
        }
        bytes_read = static_cast<std::size_t>(got);
        return ErrorCode::kOk;
    }

    ErrorCode Size(std::uint64_t& size) const override
    {
        LARGE_INTEGER value{};
        if (!GetFileSizeEx(handle_.get(), &value))
        {
            return SetWin32Error(ErrorCode::kIoFailure, "Cannot get the size of " + Quote(path_), GetLastError());
        }
        size = static_cast<std::uint64_t>(value.QuadPart);
        return ErrorCode::kOk;
    }

private:
    UniqueFile handle_;
    std::wstring path_;  ///< Kept for error messages.
};

class Win32WriteStream final : public IWriteStream
{
public:
    Win32WriteStream(UniqueFile handle, std::wstring path) noexcept : handle_(std::move(handle)), path_(std::move(path))
    {}

    ErrorCode Write(ByteView data) override
    {
        if (!handle_.valid())
        {
            return SetError(ErrorCode::kInternalError, "Write after Close: " + Quote(path_));
        }
        while (!data.empty())
        {
            const DWORD want = static_cast<DWORD>(std::min<std::size_t>(data.size(), kMaxIoChunk));
            DWORD written = 0;
            if (!WriteFile(handle_.get(), data.data(), want, &written, nullptr) || written == 0)
            {
                return SetWin32Error(ErrorCode::kIoFailure, "Cannot write " + Quote(path_), GetLastError());
            }
            data = data.subspan(written);
        }
        return ErrorCode::kOk;
    }

    ErrorCode Close() override
    {
        if (!handle_.valid())
        {
            return ErrorCode::kOk;
        }
        // Release first so the destructor never closes the same handle a second time.
        const HANDLE handle = handle_.Release();
        if (!CloseHandle(handle))
        {
            return SetWin32Error(ErrorCode::kIoFailure, "Cannot close " + Quote(path_), GetLastError());
        }
        return ErrorCode::kOk;
    }

private:
    UniqueFile handle_;
    std::wstring path_;
};

// -------------------------------------------------------------------------------------------- paths

ErrorCode Win32FileSystem::FullPath(const std::wstring& path, std::wstring& out) const
{
    const std::wstring input(path);
    const DWORD needed = GetFullPathNameW(input.c_str(), 0, nullptr, nullptr);
    if (needed == 0)
    {
        return SetWin32Error(ErrorCode::kInvalidArgument, "Invalid path " + Quote(input), GetLastError());
    }

    std::wstring full(needed, L'\0');
    const DWORD written = GetFullPathNameW(input.c_str(), needed, &full[0], nullptr);
    if (written == 0 || written >= needed)
    {
        return SetWin32Error(ErrorCode::kInvalidArgument, "Invalid path " + Quote(input), GetLastError());
    }
    full.resize(written);
    while (full.size() > 3 && IsSeparator(full.back()))
    {
        full.pop_back();
    }
    out = std::move(full);
    return ErrorCode::kOk;
}

std::wstring Win32FileSystem::Join(const std::wstring& directory, const std::wstring& name) const
{
    std::wstring out(directory);
    if (!out.empty() && !IsSeparator(out.back()))
    {
        out += L'\\';
    }
    out += name;
    return out;
}

/// @brief `path` without trailing separators.
std::wstring TrimSeparators(const std::wstring& path)
{
    std::wstring trimmed = path;
    while (!trimmed.empty() && IsSeparator(trimmed.back()))
    {
        trimmed.pop_back();
    }
    return trimmed;
}

std::wstring Win32FileSystem::ParentDirectory(const std::wstring& path) const
{
    const std::wstring trimmed = TrimSeparators(path);
    const std::size_t pos = trimmed.find_last_of(L"\\/");
    if (pos == std::wstring::npos)
    {
        return {};
    }
    if (pos == 2 && trimmed[1] == L':')
    {
        return trimmed.substr(0, 3);  // "C:\"
    }
    return trimmed.substr(0, pos);
}

std::wstring Win32FileSystem::FileName(const std::wstring& path) const
{
    const std::wstring trimmed = TrimSeparators(path);
    const std::size_t pos = trimmed.find_last_of(L"\\/");
    const std::wstring name = pos == std::wstring::npos ? trimmed : trimmed.substr(pos + 1);
    if (!name.empty() && name.back() == L':')
    {
        return {};  // drive root such as "C:"
    }
    return name;
}

bool Win32FileSystem::IsValidName(const std::wstring& name) const
{
    static const wchar_t* const kReserved[] = {
        L"CON",  L"PRN",  L"AUX",  L"NUL",  L"COM1", L"COM2", L"COM3", L"COM4", L"COM5", L"COM6", L"COM7",
        L"COM8", L"COM9", L"LPT1", L"LPT2", L"LPT3", L"LPT4", L"LPT5", L"LPT6", L"LPT7", L"LPT8", L"LPT9",
    };
    if (name.empty() || name.back() == L' ' || name.back() == L'.')
    {
        return false;
    }
    if (name.find_first_of(L"<>:\"/\\|?*") != std::wstring::npos)
    {
        return false;
    }
    std::wstring stem(name.substr(0, name.find(L'.')));
    for (wchar_t& c : stem)
    {
        if (c >= L'a' && c <= L'z')
        {
            c = static_cast<wchar_t>(c - L'a' + L'A');
        }
    }
    for (const wchar_t* reserved : kReserved)
    {
        if (stem == reserved)
        {
            return false;
        }
    }
    return true;
}

bool Win32FileSystem::SameName(const std::wstring& a, const std::wstring& b) const
{
    return CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), TRUE) ==
           CSTR_EQUAL;
}

// ------------------------------------------------------------------------------------------ queries

bool Win32FileSystem::Exists(const std::wstring& path) const
{
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

ErrorCode Win32FileSystem::Stat(const std::wstring& path, FileMetadata& out) const
{
    // FILE_FLAG_OPEN_REPARSE_POINT inspects links themselves; BACKUP_SEMANTICS allows directories.
    UniqueFile handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!handle.valid())
    {
        const DWORD error = GetLastError();
        return SetWin32Error(OpenErrorCode(error), "Cannot open " + Quote(path), error);
    }

    FILE_BASIC_INFO basic{};
    LARGE_INTEGER size{};
    if (!GetFileInformationByHandleEx(handle.get(), FileBasicInfo, &basic, sizeof(basic)) ||
        !GetFileSizeEx(handle.get(), &size))
    {
        return SetWin32Error(ErrorCode::kIoFailure, "Cannot read file information of " + Quote(path), GetLastError());
    }

    FileMetadata meta;
    meta.atime_ms = FileTimeToUnixMs(basic.LastAccessTime.QuadPart);
    meta.mtime_ms = FileTimeToUnixMs(basic.LastWriteTime.QuadPart);
    meta.ctime_ms = FileTimeToUnixMs(basic.ChangeTime.QuadPart);
    if (basic.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        meta.file_type = FileType::kSymlink;
    }
    else if (basic.FileAttributes & FILE_ATTRIBUTE_DIRECTORY)
    {
        meta.file_type = FileType::kDirectory;
    }
    else
    {
        meta.file_type = FileType::kRegular;
    }
    if (meta.file_type == FileType::kRegular)
    {
        meta.size = static_cast<std::uint64_t>(size.QuadPart);
        meta.extension = ToUtf8(Extension(FileName(path)));
    }
    out = std::move(meta);
    return ErrorCode::kOk;
}

ErrorCode Win32FileSystem::List(const std::wstring& directory, std::vector<DirectoryEntry>& out) const
{
    std::vector<RawEntry> raw;
    const DWORD error = ListRaw(directory, *this, raw);
    if (error != ERROR_SUCCESS)
    {
        return SetWin32Error(ErrorCode::kIoFailure, "Cannot list directory " + Quote(directory), error);
    }
    out.clear();
    out.reserve(raw.size());
    for (RawEntry& entry : raw)
    {
        out.push_back(DirectoryEntry{std::move(entry.name), (entry.attributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    }
    return ErrorCode::kOk;
}

// ------------------------------------------------------------------------------------------ streams

ErrorCode Win32FileSystem::OpenRead(const std::wstring& path, std::unique_ptr<IReadStream>& out) const
{
    UniqueFile handle(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!handle.valid())
    {
        const DWORD error = GetLastError();
        return SetWin32Error(OpenErrorCode(error), "Cannot open " + Quote(path), error);
    }
    out.reset(new Win32ReadStream(std::move(handle), path));
    return ErrorCode::kOk;
}

ErrorCode Win32FileSystem::Create(const std::wstring& path, CreateMode mode, std::unique_ptr<IWriteStream>& out) const
{
    const DWORD disposition = mode == CreateMode::kNew ? CREATE_NEW : CREATE_ALWAYS;
    UniqueFile handle(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, disposition,
                                  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr));
    if (!handle.valid())
    {
        return SetWin32Error(ErrorCode::kIoFailure, "Cannot create " + Quote(path), GetLastError());
    }
    out.reset(new Win32WriteStream(std::move(handle), path));
    return ErrorCode::kOk;
}

// ------------------------------------------------------------------------------------------ changes

ErrorCode Win32FileSystem::EnsureDirectory(const std::wstring& path) const
{
    if (CreateDirectoryW(path.c_str(), nullptr))
    {
        return ErrorCode::kOk;
    }
    const DWORD error = GetLastError();
    if (error == ERROR_ALREADY_EXISTS)
    {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            return ErrorCode::kOk;
        }
    }
    return SetWin32Error(ErrorCode::kIoFailure, "Cannot create directory " + Quote(path), error);
}

ErrorCode Win32FileSystem::EnsureDirectoryTree(const std::wstring& path) const
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        return ErrorCode::kOk;
    }
    const std::wstring parent = ParentDirectory(path);
    if (!parent.empty() && parent != path)
    {
        ErrorCode status = EnsureDirectoryTree(parent);
        if (status != ErrorCode::kOk)
        {
            return status;
        }
    }
    return EnsureDirectory(path);
}

/// @brief Number of attempts of MoveWithRetry; the waits between them add up to about 2.7 s.
constexpr int kMoveAttempts = 10;

/// @brief MoveFileExW that tries again when the error may be temporary.
///
/// Right after MiniWinrar writes a tree, another process (antivirus scan, Windows Search indexer)
/// may still hold a handle on a file inside it. Renaming the folder then fails with
/// ERROR_ACCESS_DENIED or ERROR_SHARING_VIOLATION for a short time. Other errors are
/// returned at once.
///
/// Terms:
/// - Sharing violation: another process opened the file without allowing this operation.
///
/// @param from   Existing file or folder.
/// @param to     New path.
/// @param flags  MOVEFILE_* flags for MoveFileExW.
/// @return 0 on success, otherwise the Win32 error code of the last attempt.
static DWORD MoveWithRetry(const std::wstring& from, const std::wstring& to, DWORD flags) noexcept
{
    DWORD error = ERROR_SUCCESS;
    for (int attempt = 1; attempt <= kMoveAttempts; ++attempt)
    {
        if (MoveFileExW(from.c_str(), to.c_str(), flags))
        {
            return ERROR_SUCCESS;
        }
        error = GetLastError();
        const bool may_be_temporary =
            error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION;
        if (!may_be_temporary || attempt == kMoveAttempts)
        {
            break;
        }
        Sleep(static_cast<DWORD>(attempt) * 50u);
    }
    return error;
}

ErrorCode Win32FileSystem::Move(const std::wstring& from, const std::wstring& to) const
{
    const DWORD error = MoveWithRetry(from, to, MOVEFILE_WRITE_THROUGH);
    if (error == ERROR_SUCCESS)
    {
        return ErrorCode::kOk;
    }
    return SetWin32Error(ErrorCode::kIoFailure, "Cannot move " + Quote(from) + " to " + Quote(to), error);
}

ErrorCode Win32FileSystem::MoveReplace(const std::wstring& from, const std::wstring& to) const
{
    const DWORD error = MoveWithRetry(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (error == ERROR_SUCCESS)
    {
        return ErrorCode::kOk;
    }
    return SetWin32Error(ErrorCode::kIoFailure, "Cannot rename " + Quote(from) + " to " + Quote(to), error);
}

void Win32FileSystem::RemoveFile(const std::wstring& path) const noexcept
{
    DeleteFileW(path.c_str());
}

void Win32FileSystem::RemoveTree(const std::wstring& path) const noexcept
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
    {
        return;
    }
    if (attributes & FILE_ATTRIBUTE_READONLY)
    {
        SetFileAttributesW(path.c_str(), attributes & ~FILE_ATTRIBUTE_READONLY);
    }
    const bool is_directory = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (!is_directory)
    {
        DeleteFileW(path.c_str());
        return;
    }
    if (!(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
    {  // never descend into a link
        std::vector<RawEntry> children;
        if (ListRaw(path, *this, children) == ERROR_SUCCESS)
        {
            for (const RawEntry& child : children)
            {
                RemoveTree(Join(path, child.name));
            }
        }
    }
    RemoveDirectoryW(path.c_str());
}

ErrorCode Win32FileSystem::SetTimes(const std::wstring& path, const FileMetadata& meta) const
{
    const bool is_directory = meta.file_type == FileType::kDirectory;
    const DWORD flags = is_directory ? FILE_FLAG_BACKUP_SEMANTICS : 0;
    UniqueFile handle(CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                  flags | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!handle.valid())
    {
        return SetWin32Error(ErrorCode::kIoFailure, "Cannot restore timestamps of " + Quote(path), GetLastError());
    }
    const std::int64_t last_write = UnixMsToFileTime(meta.mtime_ms);
    const std::int64_t last_access = UnixMsToFileTime(meta.atime_ms);
    const FILETIME w = ToFileTime(last_write);
    const FILETIME a = ToFileTime(last_access);
    // Creation time: nullptr = unchanged (the time the file was extracted).
    if (!SetFileTime(handle.get(), nullptr, last_access != 0 ? &a : nullptr, last_write != 0 ? &w : nullptr))
    {
        return SetWin32Error(ErrorCode::kIoFailure, "Cannot restore timestamps of " + Quote(path), GetLastError());
    }
    return ErrorCode::kOk;
}

ErrorCode Win32FileSystem::SetAttributes(const std::wstring& path, std::uint32_t attributes) const
{
    if (SetFileAttributesW(path.c_str(), attributes))
    {
        return ErrorCode::kOk;
    }
    return SetWin32Error(ErrorCode::kIoFailure, "Cannot restore attributes of " + Quote(path), GetLastError());
}

}  // namespace win32fs
}  // namespace mwr
