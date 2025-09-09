#define _XOPEN_SOURCE

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

const int kMonthLookupTable[256] = {
    [207] = 0, [199] = 1, [211] = 2, [226] = 3, [218] = 4,  [227] = 5,
    [225] = 6, [220] = 7, [213] = 8, [215] = 9, [229] = 10, [200] = 11};

int digits_to_num(uint8_t a, uint8_t b) { return (a - 0x30) * 10 + (b - 0x30); }

time_t strtime(const uint8_t *str, size_t len) {
  if (len < 22) {
    return 0;
  }

  struct tm tm = {0};

  tm.tm_mday = digits_to_num(str[0], str[1]);
  uint8_t month_key = str[4] + str[5];
  tm.tm_mon = kMonthLookupTable[month_key];
  const char *endptr = NULL;
  long year = strtol((const char *)&str[7], (char **)&endptr, 10);

  if (!*endptr || len - (size_t)((const char *)&str[7] - endptr) < 21 ||
      year < LONG_MIN + 1900) {
    return 0;
  }

  tm.tm_year = (int)(year - 1900);
  const uint8_t *year_end = (const uint8_t *)endptr;
  tm.tm_hour = digits_to_num(year_end[1], year_end[2]);
  tm.tm_min = digits_to_num(year_end[4], year_end[5]);
  tm.tm_sec = digits_to_num(year_end[7], year_end[8]);
  int tz_hours = digits_to_num(year_end[11], year_end[12]);
  int tz_mins = digits_to_num(year_end[13], year_end[14]);

  long date_tz = (long)(year_end[10] == '+' ? 1 : -1) *
                 ((long)tz_hours * 60 * 60 + (long)tz_mins * 60);

  return mktime(&tm) - date_tz - timezone;
}
