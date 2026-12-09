#pragma once
/// @file Bytes.h
/// @brief Byte views, little-endian serialization and a self-wiping secret buffer.
///
/// Terms:
/// - View: a non-owning (pointer, length) pair over memory owned by someone else
///   (std::vector, std::array, C array). Copying a view never copies the data.
///   (C++20 has std::span for this; this project targets C++14, so it has its own small view.)
/// - Serialization: turning values (numbers, strings) into bytes with an exact layout;
///   deserialization (parsing) is the reverse.
/// - Little-endian: least significant byte first; 434 (0x01B2) is written as B2 01.
///   Values are written byte by byte (no struct memcpy), so the result does not depend on compiler
///   padding, CPU byte order or the target architecture (x86 / x64).
///
/// Example:
/// @code
///   // Views: pass a vector, array or string without copying it.
///   std::vector<std::uint8_t> data = {1, 2, 3, 4};
///   ByteView all(data);
///   ByteView tail = all.subspan(2);              // {3, 4}
///   ByteView text = AsBytes(std::string("hi"));  // {'h', 'i'}
///
///   // Write little-endian fields, then read them back.
///   ByteWriter writer;
///   writer.U16(434);  // bytes B2 01
///   writer.U32(7);
///   writer.Bytes(all);
///   std::vector<std::uint8_t> blob = writer.Take();
///
///   ByteReader reader{ByteView(blob)};
///   std::uint16_t a = reader.U16();
///   std::uint32_t b = reader.U32();
///   ByteView rest = reader.Bytes(4);
///   if (!reader.ok())
///   {
///       return SetError(ErrorCode::kInvalidData, "Truncated record");  // one check for all reads
///   }
///
///   // Secrets are wiped automatically when they go out of scope.
///   SecretBytes key(32);
///   SecureZero(key.mutable_view());  // or wipe explicitly
///
///   // Compare MACs in constant time, never with memcmp / operator==.
///   bool same = ConstantTimeEquals(expected_tag, actual_tag);
/// @endcode
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace mwr
{

/// @brief A view of `size()` bytes starting at `data()`; it does not own them.
/// @tparam T `const std::uint8_t` (read-only view) or `std::uint8_t` (writable view).
template <typename T>
class BasicByteView
{
public:
    /// @brief An empty view.
    BasicByteView() noexcept = default;

    /// @brief Views `size` bytes starting at `data`.
    BasicByteView(T* data, std::size_t size) noexcept : data_(data), size_(size) {}

    /// @brief Views a C array, e.g. `std::uint8_t buffer[16];`.
    template <std::size_t N>
    BasicByteView(T (&array)[N]) noexcept : data_(array), size_(N)  // NOLINT(google-explicit-constructor)
    {}

    /// @brief Views a container with data() and size() (std::vector, std::array).
    template <typename Container, typename = typename std::enable_if<std::is_convertible<
                                      decltype(std::declval<Container&>().data()), T*>::value>::type>
    BasicByteView(Container& container) noexcept  // NOLINT(google-explicit-constructor)
        : data_(container.data()), size_(container.size())
    {}

    /// @brief A writable view can be used where a read-only view is expected.
    template <typename U, typename = typename std::enable_if<std::is_convertible<U*, T*>::value>::type>
    BasicByteView(const BasicByteView<U>& other) noexcept  // NOLINT(google-explicit-constructor)
        : data_(other.data()), size_(other.size())
    {}

    /// @return Pointer to the first byte.
    T* data() const noexcept
    {
        return data_;
    }
    /// @return Number of bytes.
    std::size_t size() const noexcept
    {
        return size_;
    }
    /// @return true when the view has no bytes.
    bool empty() const noexcept
    {
        return size_ == 0;
    }
    /// @brief Iterators (plain pointers), so range-for and std algorithms work.
    T* begin() const noexcept
    {
        return data_;
    }
    T* end() const noexcept
    {
        return data_ + size_;
    }
    /// @brief Byte at `index`. @pre index < size()
    T& operator[](std::size_t index) const noexcept
    {
        return data_[index];
    }

    /// @brief The part starting at `offset`, at most `count` bytes (default: up to the end).
    ///        Out-of-range values are clamped, so the result is always inside this view.
    BasicByteView subspan(std::size_t offset, std::size_t count = static_cast<std::size_t>(-1)) const noexcept
    {
        if (offset > size_)
        {
            offset = size_;
        }
        const std::size_t rest = size_ - offset;
        return BasicByteView(data_ + offset, count < rest ? count : rest);
    }

private:
    T* data_ = nullptr;
    std::size_t size_ = 0;
};

/// Read-only bytes (input buffers).
using ByteView = BasicByteView<const std::uint8_t>;
/// Writable bytes (output buffers).
using MutableByteView = BasicByteView<std::uint8_t>;

/// @brief Views the characters of a string as bytes (UTF-8 text is stored this way).
inline ByteView AsBytes(const std::string& text) noexcept
{
    return ByteView(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
}

/// @brief Overwrites memory with zeros in a way the compiler cannot optimize away
///        (writes through a volatile pointer). Used to wipe keys after use.
void SecureZero(MutableByteView bytes) noexcept;

/// @brief Compares two byte ranges in constant time (the duration does not depend on WHERE they
///        differ), so an attacker cannot guess a MAC byte by byte from timing ("timing attack").
bool ConstantTimeEquals(ByteView a, ByteView b) noexcept;

/// @brief Byte vector for secrets (keys, PEM of private keys): wiped with SecureZero when destroyed.
///
/// Move-only so that a secret never exists in two unmanaged copies.
class SecretBytes
{
public:
    SecretBytes() = default;
    /// @brief Creates `size` zero bytes.
    explicit SecretBytes(std::size_t size) : bytes_(size) {}
    ~SecretBytes()
    {
        SecureZero(MutableByteView(bytes_));
    }

    SecretBytes(SecretBytes&& other) noexcept : bytes_(std::move(other.bytes_)) {}
    SecretBytes& operator=(SecretBytes&& other) noexcept
    {
        if (this != &other)
        {
            SecureZero(MutableByteView(bytes_));
            bytes_ = std::move(other.bytes_);
        }
        return *this;
    }
    SecretBytes(const SecretBytes&) = delete;
    SecretBytes& operator=(const SecretBytes&) = delete;

    /// @brief Raw access to the secret bytes (they stay owned and wiped by this object).
    std::uint8_t* data() noexcept
    {
        return bytes_.data();
    }
    const std::uint8_t* data() const noexcept
    {
        return bytes_.data();
    }
    std::size_t size() const noexcept
    {
        return bytes_.size();
    }
    /// @brief Drops the bytes after the first `size` (they are wiped first).
    /// @pre size <= this->size()
    void Truncate(std::size_t size) noexcept
    {
        if (size >= bytes_.size())
        {
            return;
        }
        SecureZero(MutableByteView(bytes_).subspan(size));
        bytes_.resize(size);
    }
    ByteView view() const noexcept
    {
        return ByteView(bytes_);
    }
    MutableByteView mutable_view() noexcept
    {
        return MutableByteView(bytes_);
    }

private:
    std::vector<std::uint8_t> bytes_;
};

/// @brief Append-only byte buffer with little-endian number writers.
class ByteWriter
{
public:
    /// @brief Writes 1 byte.
    void U8(std::uint8_t value)
    {
        buffer_.push_back(value);
    }
    /// @brief Writes 2 bytes, little-endian.
    void U16(std::uint16_t value)
    {
        Put(value, 2);
    }
    /// @brief Writes 4 bytes, little-endian.
    void U32(std::uint32_t value)
    {
        Put(value, 4);
    }
    /// @brief Writes 8 bytes, little-endian.
    void U64(std::uint64_t value)
    {
        Put(value, 8);
    }
    /// @brief Writes a signed 8-byte number (two's complement), little-endian.
    void I64(std::int64_t value)
    {
        Put(static_cast<std::uint64_t>(value), 8);
    }
    /// @brief Appends raw bytes unchanged.
    void Bytes(ByteView bytes)
    {
        buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
    }

    /// @brief Bytes written so far.
    const std::vector<std::uint8_t>& data() const noexcept
    {
        return buffer_;
    }
    std::size_t size() const noexcept
    {
        return buffer_.size();
    }
    /// @brief Moves the bytes out (the writer is empty afterwards).
    std::vector<std::uint8_t> Take() noexcept
    {
        return std::move(buffer_);
    }

private:
    /// @brief Writes the lowest `count` bytes of `value`, least significant first.
    void Put(std::uint64_t value, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            buffer_.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
        }
    }

    std::vector<std::uint8_t> buffer_;
};

/// @brief Reads little-endian numbers from a byte view, front to back.
///
/// Bounds-checked: reading past the end does not crash; it sets a sticky failure flag and returns 0,
/// so a parser can read every field and check ok() once at the end.
class ByteReader
{
public:
    explicit ByteReader(ByteView data) noexcept : data_(data) {}

    /// @brief Reads a little-endian number of 1, 2, 4 or 8 bytes; returns 0 after a failure.
    std::uint8_t U8() noexcept
    {
        return static_cast<std::uint8_t>(Get(1));
    }
    std::uint16_t U16() noexcept
    {
        return static_cast<std::uint16_t>(Get(2));
    }
    std::uint32_t U32() noexcept
    {
        return static_cast<std::uint32_t>(Get(4));
    }
    std::uint64_t U64() noexcept
    {
        return Get(8);
    }
    std::int64_t I64() noexcept
    {
        return static_cast<std::int64_t>(Get(8));
    }
    /// @brief Returns the next `count` bytes (an empty view after a failure).
    ByteView Bytes(std::size_t count) noexcept
    {
        if (!Has(count))
        {
            return {};
        }
        ByteView out = data_.subspan(offset_, count);
        offset_ += count;
        return out;
    }

    /// @return false once any read went past the end.
    bool ok() const noexcept
    {
        return ok_;
    }
    /// @return Bytes not read yet.
    std::size_t remaining() const noexcept
    {
        return data_.size() - offset_;
    }

private:
    /// @brief true if `count` more bytes can be read; otherwise sets the sticky failure flag.
    bool Has(std::size_t count) noexcept
    {
        if (!ok_ || count > data_.size() - offset_)
        {
            ok_ = false;
        }
        return ok_;
    }
    /// @brief Reads `count` bytes as a little-endian number (least significant byte first).
    std::uint64_t Get(int count) noexcept
    {
        if (!Has(static_cast<std::size_t>(count)))
        {
            return 0;
        }
        std::uint64_t value = 0;
        for (int i = 0; i < count; ++i)
        {
            value |= static_cast<std::uint64_t>(data_[offset_ + i]) << (8 * i);
        }
        offset_ += static_cast<std::size_t>(count);
        return value;
    }

    ByteView data_;
    std::size_t offset_ = 0;
    bool ok_ = true;
};

}  // namespace mwr
