#include "core/FileSystem.h"

#include <cstddef>
#include <vector>

#include "core/Utf8.h"

namespace mwr
{

/// @brief Bytes read per call by ReadAll (kept on the heap, not on the stack).
constexpr std::size_t kReadAllBufferSize = 16 * 1024;

ErrorCode ReadFull(IReadStream& stream, MutableByteView buffer, std::size_t& bytes_read)
{
    std::size_t total = 0;
    while (total < buffer.size())
    {
        std::size_t got = 0;
        ErrorCode rc = stream.Read(buffer.subspan(total), got);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        if (got == 0)
        {
            break;
        }
        total += got;
    }
    bytes_read = total;
    return ErrorCode::kOk;
}

ErrorCode ReadAll(const IFileSystem& fs, const std::wstring& path, std::uint64_t max_bytes,
                  std::vector<std::uint8_t>& out)
{
    std::unique_ptr<IReadStream> file;
    ErrorCode rc = fs.OpenRead(path, file);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    std::vector<std::uint8_t> data;
    // Read buffer on the heap: a large local array would use the thread's limited stack.
    std::vector<std::uint8_t> buffer(kReadAllBufferSize);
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
        if (data.size() + got > max_bytes)
        {
            return SetError(ErrorCode::kInvalidData, "File is unexpectedly large: " + Quote(path));
        }
        data.insert(data.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(got));
    }
    out = std::move(data);
    return ErrorCode::kOk;
}

ErrorCode WriteAll(const IFileSystem& fs, const std::wstring& path, ByteView data)
{
    std::unique_ptr<IWriteStream> file;
    ErrorCode rc = fs.Create(path, CreateMode::kReplace, file);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    rc = file->Write(data);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    return file->Close();
}

}  // namespace mwr
