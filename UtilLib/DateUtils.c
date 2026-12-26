#include "NiKomCompat.h"
#include <stdio.h>
#include <time.h>

#include "DateUtils.h"

#define MINUTE 60
#define HOUR (60*60)
#define DAY (24*60*60)
#define YEAR (365*24*60*60)

const char *FormatDuration(long seconds, char *buf) {
  if(seconds < HOUR) {
    sprintf(buf, "%ldm", seconds / MINUTE);
  } else if(seconds < DAY) {
    sprintf(buf, "%ldh%ldm", seconds / HOUR, (seconds % HOUR) / MINUTE);
  } else if(seconds < YEAR) {
    sprintf(buf, "%ldd%ldh", seconds / DAY, (seconds % DAY) / HOUR);
  } else {
    sprintf(buf, "%ldy%ldd", seconds / YEAR, (seconds % YEAR) / DAY);
  }
  return buf;
}

const char *FormatADate(long timestamp) {
  struct tm *ts;
  static NIKOM_TLS char str[16];

  ts = localtime(&timestamp);
  sprintf(str, "%4d%02d%02d", ts->tm_year + 1900, ts->tm_mon + 1, ts->tm_mday);
  return str;
}
