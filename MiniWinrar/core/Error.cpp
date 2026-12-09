#include "core/Error.h"

#include <utility>

namespace mwr
{

/// @brief The last error of this thread.
struct LastError
{
    ErrorCode code = ErrorCode::kOk;
    std::string message;  ///< Custom message; empty = use the default message.
};

static LastError& Current() noexcept
{
    thread_local LastError last;
    return last;
}

const char* DefaultErrorMessage(ErrorCode code) noexcept
{
    switch (code)
    {
        case ErrorCode::kOk:
            return "Success";
        case ErrorCode::kInvalidArgument:
            return "Invalid argument";
        case ErrorCode::kNotFound:
            return "Not found";
        case ErrorCode::kInvalidData:
            return "Invalid or damaged data";
        case ErrorCode::kAuthFailure:
            return "Authentication failed: wrong key, or the file was modified";
        case ErrorCode::kCryptoFailure:
            return "Cryptographic operation failed";
        case ErrorCode::kCompressionFailure:
            return "Compression failed";
        case ErrorCode::kIoFailure:
            return "Input/output error";
        case ErrorCode::kInternalError:
            return "Internal error (a bug in MiniWinrar)";
    }
    return "Unknown error";
}

ErrorCode SetError(ErrorCode code)
{
    return SetError(code, std::string());
}

ErrorCode SetError(ErrorCode code, std::string message)
{
    LastError& last = Current();
    last.code = code;
    last.message = std::move(message);
    return code;
}

ErrorCode LastErrorCode() noexcept
{
    return Current().code;
}

std::string LastErrorMessage()
{
    const LastError& last = Current();
    if (!last.message.empty())
    {
        return last.message;
    }
    return std::string(DefaultErrorMessage(last.code));
}

void ClearError() noexcept
{
    LastError& last = Current();
    last.code = ErrorCode::kOk;
    last.message.clear();
}

}  // namespace mwr
