#pragma once
/// @file WinHandles.h
/// @brief RAII owners for Windows / CNG handles.
///
/// Terms:
/// - Handle: an opaque number the OS gives you for a resource (open file, crypto key...).
///   It must be released exactly once (CloseHandle, BCryptDestroyKey...).
/// - RAII (Resource Acquisition Is Initialization): an object acquires the resource in its
///   constructor and releases it in its destructor, so the resource is freed automatically on
///   every return path (C++ Core Guidelines R.1).
/// - Move-only: the object can be moved (ownership transferred) but not copied, so two objects
///   never own the same handle (no double close).
///
/// Example:
/// @code
///   UniqueFile file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
///   if (!file.valid())
///   {
///       return SetWin32Error(ErrorCode::kNotFound, "Cannot open " + Quote(path), GetLastError());
///   }
///   // ... use file.get() ...
///   // CloseHandle runs automatically on every return path.
///
///   UniqueHash hash;
///   BCryptCreateHash(alg.get(), hash.Put(), nullptr, 0, nullptr, 0, 0);  // Put(): C out-parameter
///
///   UniqueFile owner = std::move(file);  // transfer: `file` is empty afterwards
/// @endcode
#include <utility>
#include <windows.h>
#include <bcrypt.h>

namespace mwr
{

/// @brief Owns one handle and releases it in the destructor.
/// @tparam Traits Describes the handle type: `Pointer` type, `Invalid()` value and `Close()` function.
template <typename Traits>
class UniqueHandle
{
public:
    using Pointer = typename Traits::Pointer;

    UniqueHandle() noexcept = default;
    /// @brief Takes ownership of `handle`.
    explicit UniqueHandle(Pointer handle) noexcept : handle_(handle) {}
    ~UniqueHandle()
    {
        Reset();
    }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;
    UniqueHandle(UniqueHandle&& other) noexcept : handle_(std::exchange(other.handle_, Traits::Invalid())) {}
    UniqueHandle& operator=(UniqueHandle&& other) noexcept
    {
        if (this != &other)
        {
            Reset(std::exchange(other.handle_, Traits::Invalid()));
        }
        return *this;
    }

    /// @return The raw handle, still owned by this object (do not close it yourself).
    Pointer get() const noexcept
    {
        return handle_;
    }
    /// @return true when a handle is held.
    bool valid() const noexcept
    {
        return handle_ != Traits::Invalid();
    }

    /// @brief Releases the current handle and returns the address that receives a new one.
    ///        Used with C APIs that return handles through an out-parameter:
    /// @code
    ///   UniqueKey key;
    ///   BCryptGenerateSymmetricKey(alg, key.Put(), ...);
    /// @endcode
    Pointer* Put() noexcept
    {
        Reset();
        return &handle_;
    }

    /// @brief Gives up ownership WITHOUT closing; the caller now owns the handle.
    Pointer Release() noexcept
    {
        return std::exchange(handle_, Traits::Invalid());
    }

    /// @brief Closes the current handle (if any) and takes ownership of `handle`.
    void Reset(Pointer handle = Traits::Invalid()) noexcept
    {
        if (handle_ != Traits::Invalid())
        {
            Traits::Close(handle_);
        }
        handle_ = handle;
    }

private:
    Pointer handle_ = Traits::Invalid();
};

/// File handle from CreateFileW.
struct FileHandleTraits
{
    using Pointer = HANDLE;
    static Pointer Invalid() noexcept
    {
        return INVALID_HANDLE_VALUE;
    }
    static void Close(Pointer handle) noexcept
    {
        CloseHandle(handle);
    }
};

/// Directory search handle from FindFirstFileExW.
struct FindHandleTraits
{
    using Pointer = HANDLE;
    static Pointer Invalid() noexcept
    {
        return INVALID_HANDLE_VALUE;
    }
    static void Close(Pointer handle) noexcept
    {
        FindClose(handle);
    }
};

/// CNG algorithm provider (AES, SHA-256, HMAC...) from BCryptOpenAlgorithmProvider.
struct AlgorithmHandleTraits
{
    using Pointer = BCRYPT_ALG_HANDLE;
    static Pointer Invalid() noexcept
    {
        return nullptr;
    }
    static void Close(Pointer handle) noexcept
    {
        BCryptCloseAlgorithmProvider(handle, 0);
    }
};

/// CNG key (AES key, RSA public key).
struct KeyHandleTraits
{
    using Pointer = BCRYPT_KEY_HANDLE;
    static Pointer Invalid() noexcept
    {
        return nullptr;
    }
    static void Close(Pointer handle) noexcept
    {
        BCryptDestroyKey(handle);
    }
};

/// CNG hash / HMAC computation in progress.
struct HashHandleTraits
{
    using Pointer = BCRYPT_HASH_HANDLE;
    static Pointer Invalid() noexcept
    {
        return nullptr;
    }
    static void Close(Pointer handle) noexcept
    {
        BCryptDestroyHash(handle);
    }
};

/// Memory allocated by Win32 APIs with an *_ALLOC_FLAG (CryptDecodeObjectEx, CryptEncodeObjectEx).
/// Holders of secrets must wipe the memory before it is released.
struct LocalMemoryTraits
{
    using Pointer = void*;
    static Pointer Invalid() noexcept
    {
        return nullptr;
    }
    static void Close(Pointer memory) noexcept
    {
        LocalFree(memory);
    }
};

using UniqueFile = UniqueHandle<FileHandleTraits>;
using UniqueFind = UniqueHandle<FindHandleTraits>;
using UniqueAlgorithm = UniqueHandle<AlgorithmHandleTraits>;
using UniqueKey = UniqueHandle<KeyHandleTraits>;
using UniqueHash = UniqueHandle<HashHandleTraits>;
using UniqueLocalMemory = UniqueHandle<LocalMemoryTraits>;

}  // namespace mwr
