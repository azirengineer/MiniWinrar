#include "core/Time.h"

#include <chrono>
#include <cstdio>

namespace mwr
{

/// @brief Calendar fields of a time (proleptic Gregorian calendar, UTC).
struct CalendarTime
{
    int year = 0;
    unsigned month = 0;
    unsigned day = 0;
    long long hour = 0;
    long long minute = 0;
    long long second = 0;
    long long millisecond = 0;
};

/// @brief Splits a Unix time in milliseconds into calendar fields.
///
/// The date uses the "days from civil" algorithm by Howard Hinnant (public domain): it counts in
/// 400-year "eras" (146097 days each) whose years start on March 1st, so the leap day is the last
/// day of a year and needs no special case.
static CalendarTime ToCalendar(std::int64_t unix_ms)
{
    const std::int64_t kMsPerDay = 86400000;
    std::int64_t days = unix_ms / kMsPerDay;
    std::int64_t ms_of_day = unix_ms % kMsPerDay;
    if (ms_of_day < 0)  // round toward minus infinity for times before 1970
    {
        ms_of_day += kMsPerDay;
        --days;
    }

    const std::int64_t z = days + 719468;  // days since 0000-03-01
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const std::int64_t day_of_era = z - era * 146097;  // [0, 146096]
    const std::int64_t year_of_era =
        (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;  // [0, 399]
    const std::int64_t day_of_year =
        day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);  // [0, 365]
    const std::int64_t month_index = (5 * day_of_year + 2) / 153;                // [0, 11], 0 = March
    const std::int64_t day = day_of_year - (153 * month_index + 2) / 5 + 1;
    const std::int64_t month = month_index < 10 ? month_index + 3 : month_index - 9;

    CalendarTime out;
    out.year = static_cast<int>(year_of_era + era * 400 + (month <= 2 ? 1 : 0));
    out.month = static_cast<unsigned>(month);
    out.day = static_cast<unsigned>(day);
    out.hour = ms_of_day / 3600000;
    out.minute = ms_of_day / 60000 % 60;
    out.second = ms_of_day / 1000 % 60;
    out.millisecond = ms_of_day % 1000;
    return out;
}

std::string FormatIsoUtc(std::int64_t unix_ms)
{
    if (unix_ms <= 0 || unix_ms > kMaxUnixMs)
    {
        return "-";
    }
    const CalendarTime t = ToCalendar(unix_ms);
    char text[32] = {};
    std::snprintf(text, sizeof(text), "%04d-%02u-%02uT%02lld:%02lld:%02lld.%03lldZ", t.year, t.month, t.day, t.hour,
                  t.minute, t.second, t.millisecond);
    return text;
}

std::string NowUtcText()
{
    // system_clock counts from 1970-01-01 UTC on every supported platform (guaranteed from C++20).
    const auto now =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch());
    const CalendarTime t = ToCalendar(now.count());
    char text[32] = {};
    std::snprintf(text, sizeof(text), "%04d-%02u-%02u %02lld:%02lld:%02lldZ", t.year, t.month, t.day, t.hour, t.minute,
                  t.second);
    return text;
}

}  // namespace mwr
