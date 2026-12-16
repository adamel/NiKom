#include "PlatformString.h"

#ifndef NIKOM_AMIGA

#include <string.h>
#include <time.h>

uint32_t ToUpper(uint32_t c) {
  unsigned char uc = (unsigned char)c;
  if((uc >= 'a' && uc <= 'z') ||
     (uc >= 0xe0 && uc <= 0xf6) ||
     (uc >= 0xf8 && uc <= 0xfe)) {
    return (uint32_t)(uc - 0x20);
  }
  return (uint32_t)uc;
}

uint32_t ToLower(uint32_t c) {
  unsigned char uc = (unsigned char)c;
  if((uc >= 'A' && uc <= 'Z') ||
     (uc >= 0xc0 && uc <= 0xd6) ||
     (uc >= 0xd8 && uc <= 0xde)) {
    return (uint32_t)(uc + 0x20);
  }
  return (uint32_t)uc;
}

int stricmp(const char *s1, const char *s2) {
  unsigned char c1, c2;
  while(*s1 && *s2) {
    c1 = (unsigned char)ToUpper((unsigned char)*s1);
    c2 = (unsigned char)ToUpper((unsigned char)*s2);
    if(c1 != c2) {
      return (int)c1 - (int)c2;
    }
    s1++;
    s2++;
  }
  return (int)ToUpper((unsigned char)*s1) - (int)ToUpper((unsigned char)*s2);
}

int strnicmp(const char *s1, const char *s2, size_t n) {
  unsigned char c1, c2;
  while(n > 0 && *s1 && *s2) {
    c1 = (unsigned char)ToUpper((unsigned char)*s1);
    c2 = (unsigned char)ToUpper((unsigned char)*s2);
    if(c1 != c2) {
      return (int)c1 - (int)c2;
    }
    s1++;
    s2++;
    n--;
  }
  if(n == 0) {
    return 0;
  }
  return (int)ToUpper((unsigned char)*s1) - (int)ToUpper((unsigned char)*s2);
}

int stcgfn(char *node, const char *name) {
  const char *slash = strrchr(name, '/');
  const char *colon = strrchr(name, ':');
  const char *first;
  size_t len;

  if(colon != NULL && (slash == NULL || colon > slash)) {
    first = colon + 1;
  } else if(slash != NULL) {
    first = slash + 1;
  } else {
    first = name;
  }

  len = strlen(first);
  memcpy(node, first, len + 1);
  return (int)len;
}

static int getFib(struct FileInfoBlock *info, const char *name) {
  BPTR lock;
  int32_t ret = 0;

  lock = Lock(name, ACCESS_READ);
  if(lock != NULL) {
    ret = Examine(lock, info);
    UnLock(lock);
  }
  return ret != 0;
}

int dfind(struct FileInfoBlock *info, const char *name, int attr) {
  if(!getFib(info, name)) {
    return -1;
  }
  if(attr == 0 && info->fib_DirEntryType > 0) {
    return -1;
  }
  return 0;
}

long getft(const char *name) {
  struct FileInfoBlock fib;
  if(!getFib(&fib, name)) {
    return -1;
  }
  return (long)fib.fib_Date.ds_Days * 86400L +
         (long)fib.fib_Date.ds_Minute * 60L +
         (long)(fib.fib_Date.ds_Tick / TICKS_PER_SECOND) +
         252460800L;
}

struct tm *NiKomLocalTime(const time_t *timep) {
  static NIKOM_TLS struct tm tmBuf;
  if(timep == NULL || localtime_r(timep, &tmBuf) == NULL) {
    time_t zero = 0;
    localtime_r(&zero, &tmBuf);
  }
  return &tmBuf;
}

#endif /* !NIKOM_AMIGA */
