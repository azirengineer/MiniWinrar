#include "core/Bytes.h"

namespace mwr
{

void SecureZero(MutableByteView bytes) noexcept
{
    // A volatile write is an observable side effect: the optimizer must keep every store,
    // even when the buffer is freed right afterwards.
    volatile std::uint8_t* p = bytes.data();
    for (std::size_t i = 0; i < bytes.size(); ++i)
    {
        p[i] = 0;
    }
}

bool ConstantTimeEquals(ByteView a, ByteView b) noexcept
{
    if (a.size() != b.size())
    {
        return false;
    }
    std::uint8_t difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        difference |= static_cast<std::uint8_t>(a[i] ^ b[i]);
    }
    return difference == 0;
}

}  // namespace mwr
