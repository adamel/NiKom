#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <dos/dos.h>
#include <dos/datetime.h>
#include <proto/exec.h>
#include <proto/dos.h>
#else
#include <time.h>
#include "PlatformDOS.h"
#include "PlatformSync.h"
#endif
#include <stdio.h>
#include <stdarg.h>
#include "Logging.h"
#include "NiKomStr.h"

#ifndef NIKOM_AMIGA
static int g_logStderr = 1;

void LogSetStderr(int enable) {
  g_logStderr = enable ? 1 : 0;
}

static void writeUtf8Stderr(const char *s) {
  while(*s) {
    unsigned char c = (unsigned char)*s++;
    if(c < 0x80) {
      fputc(c, stderr);
    } else {
      fputc(0xC0 | (c >> 6), stderr);
      fputc(0x80 | (c & 0x3F), stderr);
    }
  }
}
#endif


#ifdef NIKOMLIB
void LogEvent(struct System *Servermem, enum LogFiles logFile, enum LogLevels logLevel, char *fmt, ...) {
#else
extern struct System *Servermem;

void LogEvent(enum LogFiles logFile, enum LogLevels logLevel, char *fmt, ...) {
#endif

  // For some mysterious reason these two string arrays need to be declared
  // inside the function (and not as static). If not you get NULL pointers
  // when referencing elements inside nikom.library. (Normal code works fine.)
  char *logFileNames[] = {
    "NiKom:Log/Usage.log",
    "NiKom:Log/System.log",
    "NiKom:Log/Fido.log"
  };

  char *logLevelNames[] = {
    "DEBUG",
    "INFO",
    "VERBOSE",
    "WARN",
    "ERROR",
    "CRITICAL"
  };

  BPTR fh;
#ifdef NIKOM_AMIGA
  struct DateTime dt;
#else
  time_t now;
  struct tm *tm;
#endif
  char datebuf[14],timebuf[10],logbuf[500];
  va_list arglist;

  va_start(arglist, fmt);

  ObtainSemaphore(&Servermem->semaphores[NIKSEM_LOGFILES]);
  if(!(fh = Open(logFileNames[logFile], MODE_OLDFILE))) {
    if(!(fh = Open(logFileNames[logFile], MODE_NEWFILE))) {
      sprintf(logbuf, "%d - '%s'", logFile, logFileNames[logFile]);
#ifndef NIKOMLIB
      printf("LOG ERROR! Can't open log file %s\n", logFileNames[logFile]);
#endif
      ReleaseSemaphore(&Servermem->semaphores[NIKSEM_LOGFILES]);
      va_end(arglist);
      return;
    }
  }

#ifdef NIKOM_AMIGA
  DateStamp(&dt.dat_Stamp);
  dt.dat_Format = FORMAT_INT;
  dt.dat_Flags = 0;
  dt.dat_StrDay = NULL;
  dt.dat_StrDate = datebuf;
  dt.dat_StrTime = timebuf;
  DateToStr(&dt);
#else
  now = time(NULL);
  tm = localtime(&now);
  strftime(datebuf, sizeof(datebuf), "%y-%m-%d", tm);
  strftime(timebuf, sizeof(timebuf), "%H:%M:%S", tm);
#endif

  Seek(fh,0,OFFSET_END);
  sprintf(logbuf, "%s %s %-8s - ", datebuf, timebuf, logLevelNames[logLevel]);
  FPuts(fh,logbuf);  
  vsprintf(logbuf, fmt, arglist);
  FPuts(fh,logbuf);  
  FPutC(fh, '\n');

  Close(fh);
#ifndef NIKOM_AMIGA
  if(g_logStderr) {
    const char *logTags[] = { "Usage", "System", "Fido" };
    fprintf(stderr, "[%s] %s %s %-8s - ",
            (logFile >= USAGE_LOG && logFile <= FIDO_LOG) ? logTags[logFile] : "Log",
            datebuf, timebuf, logLevelNames[logLevel]);
    writeUtf8Stderr(logbuf);
    fputc('\n', stderr);
    fflush(stderr);
  }
#endif
  ReleaseSemaphore(&Servermem->semaphores[NIKSEM_LOGFILES]);
  va_end(arglist);
}
