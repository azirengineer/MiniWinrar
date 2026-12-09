#pragma once
/// @file Error.h
/// @brief Error reporting without exceptions: a function that can fail returns an ErrorCode, and
///        this module remembers the message of the last error.
///
/// It works like `errno` in C or `GetLastError()` on Windows:
/// 1. A function that can fail returns an ErrorCode; ErrorCode::kOk means success. A result value
///    is written to an output parameter (`T& out`).
/// 2. On failure it calls SetError(), which records the code and a message and returns the code,
///    so failing takes one line:
///    @code
///      return SetError(ErrorCode::kNotFound);                      // default message "Not found"
///      return SetError(ErrorCode::kNotFound, "No key " + key_id);  // custom message
///    @endcode
/// 3. The caller checks the code and passes it on unchanged (the message stays recorded):
///    @code
///      int number = 0;
///      ErrorCode rc = ReadNumber(number);
///      if (rc != ErrorCode::kOk)
///      {
///          return rc;
///      }
///    @endcode
/// 4. main() prints LastErrorMessage() and turns the code into an exit code.
///
/// Errors returned by other libraries are translated next to the code that calls them, so this
/// file stays free of operating-system and library headers:
/// - Windows (BOOL + GetLastError(), NTSTATUS): platform/windows/WinError.h;
/// - zlib (Z_OK, Z_DATA_ERROR...): bricks/zlib/DeflateCodec.cpp.
///
/// Rule: clean-up code (deleting temporary files, closing handles after an error) never calls
/// SetError(), otherwise it would overwrite the message of the error that is being reported.
///
/// Terms:
/// - Error code: a number that says WHAT kind of error happened (not found, wrong key...).
/// - Default message: the text used when an error is reported without a custom message.
/// - Output parameter: a reference parameter the function writes its result into.
/// - thread_local: each thread has its own copy of the variable, so threads never mix messages.
#include <cstdint>
#include <string>

namespace mwr
{

/// @brief Error categories. The application maps them to process exit codes.
enum class ErrorCode : std::uint8_t
{
    kOk = 0,              ///< Success.
    kInvalidArgument,     ///< Bad input from the caller (key ID, option values, sizes).
    kNotFound,            ///< File, directory, key or algorithm does not exist.
    kInvalidData,         ///< Malformed .mwr file, PEM or key; unsupported input type.
    kAuthFailure,         ///< MAC mismatch or wrong private key: the file was modified or is not for this key.
    kCryptoFailure,       ///< Crypto library, random generator or hash failure.
    kCompressionFailure,  ///< Compression library failure.
    kIoFailure,           ///< Read, write, rename or directory failure (I/O = input/output).
    kInternalError,       ///< A rule of this program was broken (a bug); reported, never aborts.
};

/// @brief The built-in English message of an error code, e.g. kNotFound -> "Not found".
const char* DefaultErrorMessage(ErrorCode code) noexcept;

/// @brief Records an error with the default message of its code.
/// @return `code`, so a function can fail with `return SetError(code);`.
ErrorCode SetError(ErrorCode code);

/// @brief Records an error with a custom message (English, UTF-8) that gives details.
/// @param[in] message Description; empty = use the default message.
/// @return `code`, so a function can fail with `return SetError(code, "...");`.
ErrorCode SetError(ErrorCode code, std::string message);

/// @return Code of the last recorded error (kOk if none since ClearError()).
ErrorCode LastErrorCode() noexcept;

/// @return Message of the last recorded error: the custom message if one was given, otherwise
///         the default message of its code.
std::string LastErrorMessage();

/// @brief Forgets the last error (code becomes kOk).
void ClearError() noexcept;

}  // namespace mwr
