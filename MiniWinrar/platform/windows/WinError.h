#pragma once
/// @file WinError.h
/// @brief Turns Windows error numbers into ErrorCode values (recorded with core/Error.h). Shared by the Windows bricks
///        (win32fs, cng); the core never includes this file.
///
/// Terms:
/// - GetLastError(): the Win32 error number of the last failed call (e.g. 2 = file not found).
/// - NTSTATUS: the error type of CNG (BCrypt*) functions; negative values mean failure.
///
/// Example:
/// @code
///   // Win32: read GetLastError() IMMEDIATELY after the failing call.
///   HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
///   if (file == INVALID_HANDLE_VALUE)
///   {
///       return SetWin32Error(ErrorCode::kNotFound, "Cannot open " + Quote(path), GetLastError());
///   }
///
///   // CNG: negative NTSTATUS means failure.
///   NTSTATUS status = BCryptGenRandom(nullptr, buffer, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
///   if (status < 0)
///   {
///       return SetNtStatusError("BCryptGenRandom failed", status);
///   }
/// @endcode

#include "core/Error.h"

namespace mwr
{

/// @brief Records the error of a failed Win32 API call (BOOL FALSE / INVALID_HANDLE_VALUE + GetLastError()).
/// @param[in] code    Error category to report.
/// @param[in] context What we were doing, e.g. "Cannot open 'a.txt'".
/// @param[in] error   Value of GetLastError() right after the failing call.
/// @return `code`; the recorded message is "<context> (Win32 error N: <system message>)".
ErrorCode SetWin32Error(ErrorCode code, const std::string& context, unsigned long error);

/// @brief Records the error of a failed CNG (BCrypt*) call as kCryptoFailure.
/// @param[in] context   What we were doing.
/// @param[in] nt_status NTSTATUS returned by the call (negative values mean failure).
/// @return kCryptoFailure; the recorded message is "<context> (NTSTATUS 0xXXXXXXXX)".
ErrorCode SetNtStatusError(const std::string& context, long nt_status);

}  // namespace mwr
