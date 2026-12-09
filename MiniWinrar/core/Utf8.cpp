#include "core/Utf8.h"

#include <utility>

#include <cstdint>
#include <type_traits>

namespace mwr
{

// wchar_t text is UTF-16 on Windows: characters above U+FFFF take two units (a surrogate pair).
static_assert(sizeof(wchar_t) == 2, "MiniWinrar expects UTF-16 wchar_t (Windows)");

constexpr char32_t kReplacement = 0xFFFD;

static bool IsSurrogate(char32_t c) noexcept
{
    return c >= 0xD800 && c <= 0xDFFF;
}

/// @brief Reads one code point from wide text starting at `i` and advances `i`.
static char32_t NextCodePoint(const std::wstring& text, std::size_t& i) noexcept
{
    const auto unit = static_cast<char32_t>(static_cast<std::make_unsigned_t<wchar_t>>(text[i]));
    ++i;
    if (unit >= 0xD800 && unit <= 0xDBFF && i < text.size())
    {
        const auto low = static_cast<char32_t>(static_cast<std::make_unsigned_t<wchar_t>>(text[i]));
        if (low >= 0xDC00 && low <= 0xDFFF)
        {
            ++i;
            return 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
        }
    }
    if (IsSurrogate(unit) || unit > 0x10FFFF)
    {
        return kReplacement;
    }
    return unit;
}

static void AppendUtf8(std::string& out, char32_t c)
{
    if (c < 0x80)
    {
        out.push_back(static_cast<char>(c));
    }
    else if (c < 0x800)
    {
        out.push_back(static_cast<char>(0xC0 | (c >> 6)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else if (c < 0x10000)
    {
        out.push_back(static_cast<char>(0xE0 | (c >> 12)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else
    {
        out.push_back(static_cast<char>(0xF0 | (c >> 18)));
        out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
}

static void AppendWide(std::wstring& out, char32_t c)
{
    if (c >= 0x10000)
    {
        c -= 0x10000;
        out.push_back(static_cast<wchar_t>(0xD800 + (c >> 10)));
        out.push_back(static_cast<wchar_t>(0xDC00 + (c & 0x3FF)));
        return;
    }
    out.push_back(static_cast<wchar_t>(c));
}

/// @brief Decodes one UTF-8 sequence starting at `i`.
/// @param[out] c The code point.
/// @return Bytes used (1..4), or 0 for an invalid sequence: bad first byte, missing or bad
///         continuation byte, "overlong" form (a longer encoding than needed), a surrogate value
///         or a value above U+10FFFF.
static std::size_t DecodeUtf8(const std::string& text, std::size_t i, char32_t& c) noexcept
{
    const auto first = static_cast<std::uint8_t>(text[i]);
    if (first < 0x80)
    {
        c = first;
        return 1;
    }
    std::size_t length = 0;
    char32_t minimum = 0;
    if (first >= 0xC2 && first <= 0xDF)
    {
        length = 2;
        c = first & 0x1F;
        minimum = 0x80;
    }
    else if (first >= 0xE0 && first <= 0xEF)
    {
        length = 3;
        c = first & 0x0F;
        minimum = 0x800;
    }
    else if (first >= 0xF0 && first <= 0xF4)
    {
        length = 4;
        c = first & 0x07;
        minimum = 0x10000;
    }
    else
    {
        return 0;
    }
    if (text.size() - i < length)
    {
        return 0;
    }
    for (std::size_t k = 1; k < length; ++k)
    {
        const auto next = static_cast<std::uint8_t>(text[i + k]);
        if ((next & 0xC0) != 0x80)
        {
            return 0;
        }
        c = (c << 6) | (next & 0x3F);
    }
    if (c < minimum || c > 0x10FFFF || IsSurrogate(c))
    {
        return 0;
    }
    return length;
}

std::string ToUtf8(const std::wstring& text)
{
    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size())
    {
        AppendUtf8(out, NextCodePoint(text, i));
    }
    return out;
}

std::wstring FromUtf8(const std::string& text)
{
    std::wstring out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size())
    {
        char32_t c = 0;
        const std::size_t used = DecodeUtf8(text, i, c);
        if (used == 0)
        {
            AppendWide(out, kReplacement);
            ++i;
            continue;
        }
        AppendWide(out, c);
        i += used;
    }
    return out;
}

ErrorCode FromUtf8Strict(const std::string& text, std::wstring& out)
{
    std::wstring wide;
    wide.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size())
    {
        char32_t c = 0;
        const std::size_t used = DecodeUtf8(text, i, c);
        if (used == 0)
        {
            return SetError(ErrorCode::kInvalidData, "Invalid UTF-8 text");
        }
        AppendWide(wide, c);
        i += used;
    }
    out = std::move(wide);
    return ErrorCode::kOk;
}

std::string Quote(const std::wstring& path)
{
    return "'" + ToUtf8(path) + "'";
}

}  // namespace mwr
