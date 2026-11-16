#ifndef DATETIME_H
#define DATETIME_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint8_t day;
    uint8_t month;
    uint8_t year;
    uint8_t weekday;
} datetime_t;

#define DATETIME_TIME_LEN 8u
#define DATETIME_DATE_LEN 8u

uint8_t datetime_days_in_month(uint8_t month, uint8_t year);
bool    datetime_is_valid(const datetime_t *dt);
bool    datetime_equal(const datetime_t *a, const datetime_t *b);

void datetime_format_time(const datetime_t *dt, char *out);
void datetime_format_date(const datetime_t *dt, char *out);

bool datetime_parse(const char *time_text, const char *date_text, const char *weekday_text, datetime_t *dt);

const char *datetime_weekday_name(uint8_t weekday);

#endif
