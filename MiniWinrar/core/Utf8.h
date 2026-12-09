#pragma once
/// @file Utf8.h
/// @brief Text conversion between wide strings (std::wstring, UTF-16 on Windows) and UTF-8
///        (stored in the .mwr file), written in standard C++ only (no operating system calls).
///
/// Terms:
/// - Code point: the number of one Unicode character (U+0041 = 'A', U+1F600 = an emoji).
/// - UTF-16: Unicode encoding with 2-byte units; characters above U+FFFF use two units
///   (a "surrogate pair"). It is what Windows "W" APIs and std::wstring use on Windows.
/// - UTF-8: Unicode encoding with 1-byte units (1 to 4 bytes per character); compact and portable.
/// - U+FFFD: the Unicode "replacement character" substituted for invalid sequences by the lenient
///   functions, which is why they never fail.
///
/// Example:
/// @code
///   std::string utf8 = ToUtf8(L"Tài liệu.txt");  // to store in the archive
///   std::wstring wide = FromUtf8(utf8);          // lenient: for display
///
///   // Strict: for names read from an untrusted .mwr file.
///   std::wstring name;
///   ErrorCode rc = FromUtf8Strict(entry_path, name);  // kInvalidData for bad UTF-8
///
///   return SetError(ErrorCode::kNotFound, "Cannot open " + Quote(path));  // 'C:\a b\c.txt'
/// @endcode
#include <string>

#include "core/Error.h"

namespace mwr
{

/// @brief Converts wide text to UTF-8; invalid UTF-16 (a lone surrogate) becomes U+FFFD.
std::string ToUtf8(const std::wstring& text);

/// @brief Converts UTF-8 text to wide text; invalid bytes become U+FFFD.
std::wstring FromUtf8(const std::string& text);

/// @brief Converts UTF-8 to wide text, rejecting invalid UTF-8 instead of replacing it.
/// Used for paths read from a .mwr file, where silently changing a name could make two entries
/// collide.
/// @param[out] out The converted text.
/// @return kOk, or kInvalidData for invalid UTF-8.
ErrorCode FromUtf8Strict(const std::string& text, std::wstring& out);

/// @brief A path in single quotes, as UTF-8, for error messages: 'C:\a b\c.txt'.
std::string Quote(const std::wstring& path);

}  // namespace mwr
