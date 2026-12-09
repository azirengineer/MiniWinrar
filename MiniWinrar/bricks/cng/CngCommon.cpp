#include "bricks/cng/CngCommon.h"

#include <climits>
#include <string>
#include <utility>

#include "platform/windows/WinError.h"

namespace mwr
{
namespace cng
{

PUCHAR InputPointer(ByteView data) noexcept
{
    static std::uint8_t empty = 0;
    return data.empty() ? &empty : const_cast<PUCHAR>(data.data());
}

ErrorCode CheckLength(std::size_t size, const std::string& what)
{
    if (size > ULONG_MAX)
    {
        return SetError(ErrorCode::kInvalidArgument, std::string(what) + " is too large (more than 4 GiB)");
    }
    return ErrorCode::kOk;
}

ULONG Length(std::size_t size) noexcept
{
    return static_cast<ULONG>(size);
}

ErrorCode OpenAlgorithm(LPCWSTR algorithm, ULONG flags, UniqueAlgorithm& out)
{
    UniqueAlgorithm handle;
    const NTSTATUS status = BCryptOpenAlgorithmProvider(handle.Put(), algorithm, nullptr, flags);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("BCryptOpenAlgorithmProvider", status);
    }
    out = std::move(handle);
    return ErrorCode::kOk;
}

ErrorCode SystemRandom(MutableByteView out)
{
    ErrorCode rc = CheckLength(out.size(), "Random buffer");
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (out.empty())
    {
        return ErrorCode::kOk;
    }
    const NTSTATUS status = BCryptGenRandom(nullptr, out.data(), Length(out.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("BCryptGenRandom", status);
    }
    return ErrorCode::kOk;
}

ErrorCode Sha256(ByteView data, Sha256Digest& out)
{
    ErrorCode rc = CheckLength(data.size(), "SHA-256 input");
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    UniqueAlgorithm algorithm;
    rc = OpenAlgorithm(BCRYPT_SHA256_ALGORITHM, 0, algorithm);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }

    UniqueHash hash;
    NTSTATUS status = BCryptCreateHash(algorithm.get(), hash.Put(), nullptr, 0, nullptr, 0, 0);
    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptHashData(hash.get(), InputPointer(data), Length(data.size()), 0);
    }
    Sha256Digest digest{};
    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptFinishHash(hash.get(), digest.data(), Length(digest.size()), 0);
    }
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("SHA-256", status);
    }
    out = digest;
    return ErrorCode::kOk;
}

}  // namespace cng
}  // namespace mwr
