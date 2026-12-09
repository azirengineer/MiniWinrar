#include "platform/windows/WinError.h"

#include <cstdio>
#include <windows.h>

#include "core/Utf8.h"

namespace mwr
{

ErrorCode SetWin32Error(ErrorCode code, const std::string& context, unsigned long error)
{
    wchar_t* text = nullptr;
    const DWORD length =
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                       nullptr, error, 0, reinterpret_cast<wchar_t*>(&text), 0, nullptr);
    std::string detail;
    if (length > 0 && text != nullptr)
    {
        std::wstring view(text, length);
        while (!view.empty() && (view.back() == L'\r' || view.back() == L'\n' || view.back() == L' '))
        {
            view.pop_back();
        }
        detail = ToUtf8(view);
    }
    if (text != nullptr)
    {
        LocalFree(text);
    }

    std::string message(context);
    message += " (Win32 error " + std::to_string(error);
    if (!detail.empty())
    {
        message += ": " + detail;
    }
    message += ")";
    return SetError(code, std::move(message));
}

ErrorCode SetNtStatusError(const std::string& context, long nt_status)
{
    char code[16] = {};
    std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(nt_status));
    return SetError(ErrorCode::kCryptoFailure, std::string(context) + " (NTSTATUS " + code + ")");
}

}  // namespace mwr
