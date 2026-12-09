#pragma once
/// @file KeyId.h
/// @brief Key IDs: the short fingerprint that names a key pair in the key store and in every
///        .mwr header, plus the hex text form used on the command line.
///
/// Terms:
/// - Fingerprint: a short value computed from a key that identifies it (here 16 bytes). Which
///   hash computes it is decided by the key brick (RSA: first 16 bytes of SHA-256 over the DER
///   SubjectPublicKeyInfo).
/// - Hex (hexadecimal): each byte written as two characters 0-9a-f, e.g. 0xAB -> "ab".
///
/// Example:
/// @code
///   KeyId id = public_key.key_id();
///   std::string hex = ToHex(ByteView(id));  // "a1b2...": 32 characters
///
///   // Text typed by the user: trim, lowercase, validate.
///   std::string clean;
///   ErrorCode rc = NormalizeKeyIdHex("  A1B2C3D4E5F60718293A4B5C6D7E8F90 ", clean);
///   bool ok = IsValidKeyIdHex(clean);  // true
/// @endcode
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "core/Bytes.h"
#include "core/Error.h"

namespace mwr
{

constexpr std::size_t kKeyIdSize = 16;  ///< Key ID length in bytes (stored in the header).

/// Identifier of a key pair (16 bytes).
using KeyId = std::array<std::uint8_t, kKeyIdSize>;

/// @brief Lowercase hexadecimal text of `bytes` (2 characters per byte), e.g. {0xAB} -> "ab".
std::string ToHex(ByteView bytes);

/// @return true when `text` is exactly 32 lowercase hex characters (a key ID).
bool IsValidKeyIdHex(const std::string& text) noexcept;

/// @brief Normalizes a key ID typed by the user (trims spaces, lowercases A-F).
/// @param[out] out 32 lowercase hex characters.
/// @return kOk, or kInvalidArgument.
ErrorCode NormalizeKeyIdHex(const std::string& text, std::string& out);

}  // namespace mwr
