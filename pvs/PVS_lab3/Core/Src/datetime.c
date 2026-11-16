#include "datetime.h"

#include <stddef.h>

static const char *const weekday_names[] =
{
    "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"
};

static bool is_digit(char ch)
{
    return ch >= '0' && ch <= '9';
}

static void put_two_digits(char *out, uint8_t value)
{
    out[0] = (char)('0' + (value / 10u) % 10u);
    out[1] = (char)('0' + value % 10u);
}

static void format_triplet(char *out, uint8_t a, uint8_t b, uint8_t c, char sep)
{
    put_two_digits(&out[0], a);
    out[2] = sep;
    put_two_digits(&out[3], b);
    out[5] = sep;
    put_two_digits(&out[6], c);
    out[8] = '\0';
}

static bool parse_triplet(const char *text, char sep, uint8_t values[3])
{
    if (text == NULL)
    {
        return false;
    }

    for (uint8_t i = 0u; i < 3u; i++)
    {
        const char *p = &text[i * 3u];

        if (!is_digit(p[0]) || !is_digit(p[1]))
        {
            return false;
        }

        if (p[2] != ((i < 2u) ? sep : '\0'))
        {
            return false;
        }

        values[i] = (uint8_t)((p[0] - '0') * 10 + (p[1] - '0'));
    }

    return true;
}

uint8_t datetime_days_in_month(uint8_t month, uint8_t year)
{
    static const uint8_t days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

    if (month < 1u || month > 12u)
    {
        return 0u;
    }

    if (month == 2u && (year % 4u) == 0u)
    {
        return 29u;
    }

    return days[month - 1u];
}

bool datetime_is_valid(const datetime_t *dt)
{
    return dt != NULL
        && dt->hour < 24u && dt->minute < 60u && dt->second < 60u
        && dt->year < 100u
        && dt->month >= 1u && dt->month <= 12u
        && dt->day >= 1u && dt->day <= datetime_days_in_month(dt->month, dt->year)
        && dt->weekday >= 1u && dt->weekday <= 7u;
}

bool datetime_equal(const datetime_t *a, const datetime_t *b)
{
    return a->hour == b->hour && a->minute == b->minute && a->second == b->second
        && a->day == b->day && a->month == b->month && a->year == b->year
        && a->weekday == b->weekday;
}

void datetime_format_time(const datetime_t *dt, char *out)
{
    format_triplet(out, dt->hour, dt->minute, dt->second, ':');
}

void datetime_format_date(const datetime_t *dt, char *out)
{
    format_triplet(out, dt->day, dt->month, dt->year, '/');
}

bool datetime_parse(const char *time_text, const char *date_text, const char *weekday_text, datetime_t *dt)
{
    uint8_t    t[3];
    uint8_t    d[3];
    datetime_t result;

    if (dt == NULL || weekday_text == NULL
        || !parse_triplet(time_text, ':', t)
        || !parse_triplet(date_text, '/', d)
        || !is_digit(weekday_text[0]) || weekday_text[1] != '\0')
    {
        return false;
    }

    result.hour    = t[0];
    result.minute  = t[1];
    result.second  = t[2];
    result.day     = d[0];
    result.month   = d[1];
    result.year    = d[2];
    result.weekday = (uint8_t)(weekday_text[0] - '0');

    if (!datetime_is_valid(&result))
    {
        return false;
    }

    *dt = result;
    return true;
}

const char *datetime_weekday_name(uint8_t weekday)
{
    return (weekday >= 1u && weekday <= 7u) ? weekday_names[weekday - 1u] : "---";
}
