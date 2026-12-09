#pragma once
/// @file Time.h
/// @brief Time stamps as text, computed with plain integer arithmetic (no operating system calls).
///
/// Terms:
/// - Unix timestamp: milliseconds since 1970-01-01 00:00:00 UTC, stored as int64.
/// - UTC (Coordinated Universal Time): the time zone-free reference time; "Z" marks it in text.
/// - ISO 8601: the international date format "YYYY-MM-DDTHH:MM:SS.mmmZ".
///
/// Example:
/// @code
///   FormatIsoUtc(0);              // "-" (unknown)
///   FormatIsoUtc(1796545800000);  // "2026-12-06T08:30:00.000Z"
///   NowUtcText();                 // "2026-12-06 08:30:00Z"
/// @endcode
#include <cstdint>
#include <string>

namespace mwr
{

/// Latest time stamp shown or restored: 9999-12-31 23:59:59.999 UTC.
constexpr std::int64_t kMaxUnixMs = 253402300799999LL;

/// @brief Formats a Unix timestamp as ISO 8601 UTC, e.g. "2026-12-05T08:30:00.000Z".
/// @return The text, or "-" for an unknown time (<= 0 or after year 9999).
std::string FormatIsoUtc(std::int64_t unix_ms);

/// @brief Current time as "YYYY-MM-DD HH:MM:SSZ" (used in key.info files).
std::string NowUtcText();

}  // namespace mwr
