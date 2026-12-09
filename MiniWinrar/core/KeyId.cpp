#include "core/KeyId.h"

#include <utility>

namespace mwr
{

std::string ToHex(ByteView bytes)
{
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const std::uint8_t b : bytes)
    {
        out.push_back(kDigits[b >> 4]);
        out.push_back(kDigits[b & 0x0F]);
    }
    return out;
}

bool IsValidKeyIdHex(const std::string& text) noexcept
{
    if (text.size() != kKeyIdSize * 2)
    {
        return false;
    }
    for (const char c : text)
    {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
        {
            return false;
        }
    }
    return true;
}

ErrorCode NormalizeKeyIdHex(const std::string& text, std::string& out)
{
    // Trim spaces and tabs at both ends.
    std::size_t first = 0;
    std::size_t last = text.size();
    while (first < last && (text[first] == ' ' || text[first] == '\t'))
    {
        ++first;
    }
    while (last > first && (text[last - 1] == ' ' || text[last - 1] == '\t'))
    {
        --last;
    }
    std::string id = text.substr(first, last - first);
    for (char& c : id)
    {
        if (c >= 'A' && c <= 'F')
        {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    if (!IsValidKeyIdHex(id))
    {
        return SetError(ErrorCode::kInvalidArgument,
                        "Invalid key ID (expected 32 hex characters): " + std::string(text));
    }
    out = std::move(id);
    return ErrorCode::kOk;
}

}  // namespace mwr
