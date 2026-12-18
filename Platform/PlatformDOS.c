#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NIKOM_PLATFORM_DOS_IMPL
#include "PlatformDOS.h"

#ifndef NIKOM_AMIGA

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>

/* Seconds between 1970-01-01 (Unix epoch) and 1978-01-01 (Amiga epoch). */
#define AMIGA_EPOCH_OFFSET 252460800L

struct PlatformLock {
  char path[1024];
  DIR *dir;
};

static char g_rootDir[512] = "";
static char g_tmpDir[512] = "";
static int32_t g_lastIoErr = 0;

static int prefixCaseMatch(const char *str, const char *prefix) {
  while(*prefix) {
    if(tolower((unsigned char)*str) != tolower((unsigned char)*prefix)) {
      return 0;
    }
    str++;
    prefix++;
  }
  return 1;
}

static const char *getRootDir(void) {
  const char *env;
  if(g_rootDir[0] != '\0') {
    return g_rootDir;
  }
  env = getenv("NIKOM_ROOT");
  if(env != NULL && env[0] != '\0') {
    return env;
  }
  return ".";
}

static const char *getTmpDir(void) {
  const char *env;
  if(g_tmpDir[0] != '\0') {
    return g_tmpDir;
  }
  env = getenv("NIKOM_TMP");
  if(env != NULL && env[0] != '\0') {
    return env;
  }
  return "/tmp";
}

void NiKomSetRootDir(const char *dir) {
  if(dir == NULL) {
    g_rootDir[0] = '\0';
    return;
  }
  strncpy(g_rootDir, dir, sizeof(g_rootDir) - 1);
  g_rootDir[sizeof(g_rootDir) - 1] = '\0';
  if(g_rootDir[0] != '\0') {
    setenv("NIKOM_ROOT", g_rootDir, 1);
  }
}

void NiKomSetTmpDir(const char *dir) {
  if(dir == NULL) {
    g_tmpDir[0] = '\0';
    return;
  }
  strncpy(g_tmpDir, dir, sizeof(g_tmpDir) - 1);
  g_tmpDir[sizeof(g_tmpDir) - 1] = '\0';
}

static int joinPath(const char *base, const char *rel, char *outBuf, size_t outSize) {
  size_t baseLen = strlen(base);
  size_t relLen = strlen(rel);
  int needSlash = (baseLen > 0 && base[baseLen - 1] != '/' && relLen > 0 && rel[0] != '/');
  size_t total = baseLen + (size_t)needSlash + relLen + 1;

  if(total > outSize) {
    return 0;
  }
  memcpy(outBuf, base, baseLen);
  if(needSlash) {
    outBuf[baseLen] = '/';
    memcpy(outBuf + baseLen + 1, rel, relLen + 1);
  } else {
    memcpy(outBuf + baseLen, rel, relLen + 1);
  }
  return 1;
}

static int copyLatin1ToUtf8(const char *src, char *dst, size_t dstSize) {
  size_t out = 0;

  while(*src) {
    unsigned char c = (unsigned char)*src++;
    if(c < 0x80) {
      if(out + 1 >= dstSize) {
        return 0;
      }
      dst[out++] = (char)c;
    } else {
      if(out + 2 >= dstSize) {
        return 0;
      }
      dst[out++] = (char)(0xC0 | (c >> 6));
      dst[out++] = (char)(0x80 | (c & 0x3F));
    }
  }
  if(out >= dstSize) {
    return 0;
  }
  dst[out] = '\0';
  return 1;
}

static int hasParentTraversal(const char *path) {
  const char *p = path;
  while(*p) {
    if(p[0] == '.' && p[1] == '.' && (p[2] == '\0' || p[2] == '/')) {
      return 1;
    }
    while(*p && *p != '/') {
      p++;
    }
    while(*p == '/') {
      p++;
    }
  }
  return 0;
}

int NiKomResolvePath(const char *amigaPath, char *outBuf, size_t outSize) {
  size_t len;
  char utf8Rel[1024];

  if(amigaPath == NULL || outBuf == NULL || outSize == 0) {
    return 0;
  }
  if(prefixCaseMatch(amigaPath, "NiKom:")) {
    if(!copyLatin1ToUtf8(amigaPath + 6, utf8Rel, sizeof(utf8Rel)) ||
       hasParentTraversal(utf8Rel)) {
      return 0;
    }
    return joinPath(getRootDir(), utf8Rel, outBuf, outSize);
  }
  if(prefixCaseMatch(amigaPath, "T:")) {
    if(!copyLatin1ToUtf8(amigaPath + 2, utf8Rel, sizeof(utf8Rel)) ||
       hasParentTraversal(utf8Rel)) {
      return 0;
    }
    return joinPath(getTmpDir(), utf8Rel, outBuf, outSize);
  }
  if(prefixCaseMatch(amigaPath, "RAM:")) {
    if(!copyLatin1ToUtf8(amigaPath + 4, utf8Rel, sizeof(utf8Rel)) ||
       hasParentTraversal(utf8Rel)) {
      return 0;
    }
    return joinPath(getTmpDir(), utf8Rel, outBuf, outSize);
  }

  if(hasParentTraversal(amigaPath)) {
    return 0;
  }
  len = strlen(amigaPath);
  if(len + 1 > outSize) {
    return 0;
  }
  memcpy(outBuf, amigaPath, len + 1);
  return 1;
}

static void unixTimeToDateStamp(time_t t, struct DateStamp *ds) {
  long sec = (long)t - AMIGA_EPOCH_OFFSET;
  if(sec < 0) {
    sec = 0;
  }
  ds->ds_Days = (int32_t)(sec / 86400L);
  sec %= 86400L;
  ds->ds_Minute = (int32_t)(sec / 60L);
  ds->ds_Tick = (int32_t)((sec % 60L) * TICKS_PER_SECOND);
}

static void fillFibFromStat(const char *name, const struct stat *st, struct FileInfoBlock *fib) {
  const char *base;

  memset(fib, 0, sizeof(*fib));
  base = strrchr(name, '/');
  base = (base != NULL) ? base + 1 : name;
  strncpy(fib->fib_FileName, base, sizeof(fib->fib_FileName) - 1);
  fib->fib_DirEntryType = S_ISDIR(st->st_mode) ? 2 : -3;
  fib->fib_EntryType = fib->fib_DirEntryType;
  fib->fib_Size = S_ISDIR(st->st_mode) ? 0 : (int32_t)st->st_size;
  fib->fib_NumBlocks = (fib->fib_Size + 511) / 512;
  unixTimeToDateStamp(st->st_mtime, &fib->fib_Date);
}

FILE *NiKomFopen(const char *path, const char *mode) {
  char resolved[1024];
  if(!NiKomResolvePath(path, resolved, sizeof(resolved))) {
    errno = ENAMETOOLONG;
    return NULL;
  }
  return fopen(resolved, mode);
}

int NiKomAccess(const char *path, int mode) {
  char resolved[1024];
  if(!NiKomResolvePath(path, resolved, sizeof(resolved))) {
    errno = ENOENT;
    return -1;
  }
  return access(resolved, mode);
}

int NiKomMkdir(const char *path) {
  char resolved[1024];
  if(!NiKomResolvePath(path, resolved, sizeof(resolved))) {
    errno = ENAMETOOLONG;
    return -1;
  }
  return mkdir(resolved, 0775);
}

BPTR Open(const char *name, int32_t accessMode) {
  char resolved[1024];
  FILE *fp = NULL;

  if(!NiKomResolvePath(name, resolved, sizeof(resolved))) {
    g_lastIoErr = ENAMETOOLONG;
    return NULL;
  }

  if(accessMode == MODE_NEWFILE) {
    fp = fopen(resolved, "w+b");
  } else if(accessMode == MODE_READWRITE) {
    fp = fopen(resolved, "r+b");
    if(fp == NULL) {
      fp = fopen(resolved, "w+b");
    }
  } else {
    fp = fopen(resolved, "r+b");
    if(fp == NULL) {
      fp = fopen(resolved, "rb");
    }
  }

  g_lastIoErr = (fp == NULL) ? (int32_t)errno : 0;
  return (BPTR)fp;
}

int32_t Close(BPTR fh) {
  if(fh == NULL) {
    return DOSFALSE;
  }
  if(fclose((FILE *)fh) != 0) {
    g_lastIoErr = (int32_t)errno;
    return DOSFALSE;
  }
  g_lastIoErr = 0;
  return DOSTRUE;
}

int32_t Read(BPTR fh, void *buffer, int32_t length) {
  size_t n;
  if(fh == NULL || length < 0) {
    g_lastIoErr = EINVAL;
    return -1;
  }
  if(length == 0) {
    return 0;
  }
  n = fread(buffer, 1, (size_t)length, (FILE *)fh);
  if(n == 0 && ferror((FILE *)fh)) {
    g_lastIoErr = (int32_t)errno;
    return -1;
  }
  g_lastIoErr = 0;
  return (int32_t)n;
}

int32_t Write(BPTR fh, const void *buffer, int32_t length) {
  size_t n;
  if(fh == NULL || length < 0) {
    g_lastIoErr = EINVAL;
    return -1;
  }
  if(length == 0) {
    return 0;
  }
  n = fwrite(buffer, 1, (size_t)length, (FILE *)fh);
  if(n < (size_t)length && ferror((FILE *)fh)) {
    g_lastIoErr = (int32_t)errno;
    return -1;
  }
  g_lastIoErr = 0;
  return (int32_t)n;
}

int32_t Seek(BPTR fh, int32_t position, int32_t mode) {
  FILE *fp = (FILE *)fh;
  long oldPos;
  int whence;

  if(fp == NULL) {
    g_lastIoErr = EINVAL;
    return -1;
  }

  if(mode == OFFSET_BEGINNING) {
    whence = SEEK_SET;
  } else if(mode == OFFSET_CURRENT) {
    whence = SEEK_CUR;
  } else if(mode == OFFSET_END) {
    whence = SEEK_END;
  } else {
    g_lastIoErr = EINVAL;
    return -1;
  }

  oldPos = ftell(fp);
  if(oldPos < 0) {
    g_lastIoErr = (int32_t)errno;
    return -1;
  }
  if(fseek(fp, (long)position, whence) != 0) {
    g_lastIoErr = (int32_t)errno;
    return -1;
  }
  g_lastIoErr = 0;
  return (int32_t)oldPos;
}

char *FGets(BPTR fh, char *buf, uint32_t buflen) {
  char *res;
  if(fh == NULL || buf == NULL || buflen == 0) {
    g_lastIoErr = EINVAL;
    return NULL;
  }
  res = fgets(buf, (int)buflen, (FILE *)fh);
  g_lastIoErr = (res == NULL && ferror((FILE *)fh)) ? (int32_t)errno : 0;
  return res;
}

int32_t FPuts(BPTR fh, const char *str) {
  if(fh == NULL || str == NULL) {
    g_lastIoErr = EINVAL;
    return -1;
  }
  if(fputs(str, (FILE *)fh) == EOF) {
    g_lastIoErr = (int32_t)errno;
    return -1;
  }
  g_lastIoErr = 0;
  return 0;
}

int32_t Flush(BPTR fh) {
  if(fh == NULL) {
    return DOSFALSE;
  }
  if(fflush((FILE *)fh) != 0) {
    g_lastIoErr = (int32_t)errno;
    return DOSFALSE;
  }
  g_lastIoErr = 0;
  return DOSTRUE;
}

int32_t DeleteFile(const char *name) {
  char resolved[1024];
  if(!NiKomResolvePath(name, resolved, sizeof(resolved))) {
    g_lastIoErr = ENAMETOOLONG;
    return DOSFALSE;
  }
  if(remove(resolved) != 0) {
    g_lastIoErr = (int32_t)errno;
    return DOSFALSE;
  }
  g_lastIoErr = 0;
  return DOSTRUE;
}

int32_t Rename(const char *oldName, const char *newName) {
  char oldResolved[1024];
  char newResolved[1024];
  if(!NiKomResolvePath(oldName, oldResolved, sizeof(oldResolved)) ||
     !NiKomResolvePath(newName, newResolved, sizeof(newResolved))) {
    g_lastIoErr = ENAMETOOLONG;
    return DOSFALSE;
  }
  if(rename(oldResolved, newResolved) != 0) {
    g_lastIoErr = (int32_t)errno;
    return DOSFALSE;
  }
  g_lastIoErr = 0;
  return DOSTRUE;
}

BPTR CreateDir(const char *name) {
  char resolved[1024];
  if(!NiKomResolvePath(name, resolved, sizeof(resolved))) {
    g_lastIoErr = ENAMETOOLONG;
    return NULL;
  }
  if(mkdir(resolved, 0775) != 0) {
    g_lastIoErr = (int32_t)errno;
    return NULL;
  }
  return Lock(name, SHARED_LOCK);
}

BPTR Lock(const char *name, int32_t accessMode) {
  char resolved[1024];
  struct stat st;
  struct PlatformLock *lock;

  (void)accessMode;
  if(!NiKomResolvePath(name, resolved, sizeof(resolved))) {
    g_lastIoErr = ENAMETOOLONG;
    return NULL;
  }
  if(stat(resolved, &st) != 0) {
    g_lastIoErr = (int32_t)errno;
    return NULL;
  }
  lock = (struct PlatformLock *)calloc(1, sizeof(*lock));
  if(lock == NULL) {
    g_lastIoErr = ENOMEM;
    return NULL;
  }
  {
    size_t rlen = strlen(resolved);
    if(rlen >= sizeof(lock->path)) {
      rlen = sizeof(lock->path) - 1;
    }
    memcpy(lock->path, resolved, rlen);
    lock->path[rlen] = '\0';
  }
  g_lastIoErr = 0;
  return (BPTR)lock;
}

void UnLock(BPTR lock) {
  struct PlatformLock *pl = (struct PlatformLock *)lock;
  if(pl == NULL) {
    return;
  }
  if(pl->dir != NULL) {
    closedir(pl->dir);
  }
  free(pl);
}

int32_t Examine(BPTR lock, struct FileInfoBlock *fib) {
  struct PlatformLock *pl = (struct PlatformLock *)lock;
  struct stat st;

  if(pl == NULL || fib == NULL) {
    g_lastIoErr = EINVAL;
    return DOSFALSE;
  }
  if(pl->dir != NULL) {
    closedir(pl->dir);
    pl->dir = NULL;
  }
  if(stat(pl->path, &st) != 0) {
    g_lastIoErr = (int32_t)errno;
    return DOSFALSE;
  }
  fillFibFromStat(pl->path, &st, fib);
  g_lastIoErr = 0;
  return DOSTRUE;
}

int32_t ExNext(BPTR lock, struct FileInfoBlock *fib) {
  struct PlatformLock *pl = (struct PlatformLock *)lock;
  struct dirent *ent;
  char childPath[1024];
  struct stat st;

  if(pl == NULL || fib == NULL) {
    g_lastIoErr = EINVAL;
    return DOSFALSE;
  }
  if(pl->dir == NULL) {
    pl->dir = opendir(pl->path);
    if(pl->dir == NULL) {
      g_lastIoErr = (int32_t)errno;
      return DOSFALSE;
    }
  }
  while((ent = readdir(pl->dir)) != NULL) {
    if(strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
      continue;
    }
    if(!joinPath(pl->path, ent->d_name, childPath, sizeof(childPath))) {
      continue;
    }
    if(stat(childPath, &st) == 0) {
      fillFibFromStat(ent->d_name, &st, fib);
      g_lastIoErr = 0;
      return DOSTRUE;
    }
  }
  g_lastIoErr = 0;
  return DOSFALSE;
}

BPTR OpenFromLock(BPTR lock) {
  struct PlatformLock *pl = (struct PlatformLock *)lock;
  FILE *fp;

  if(pl == NULL) {
    g_lastIoErr = EINVAL;
    return NULL;
  }
  fp = fopen(pl->path, "r+b");
  if(fp == NULL) {
    fp = fopen(pl->path, "rb");
  }
  if(fp == NULL) {
    g_lastIoErr = (int32_t)errno;
    return NULL;
  }
  UnLock(lock);
  g_lastIoErr = 0;
  return (BPTR)fp;
}

int32_t FPutC(BPTR fh, int32_t ch) {
  int r;
  if(fh == NULL) {
    g_lastIoErr = EINVAL;
    return -1;
  }
  r = fputc((int)(ch & 0xFF), (FILE *)fh);
  if(r == EOF) {
    g_lastIoErr = (int32_t)errno;
    return -1;
  }
  g_lastIoErr = 0;
  return (int32_t)r;
}

int32_t AddPart(char *dirname, const char *filename, uint32_t size) {
  size_t dlen, flen, need;
  int needSep;

  if(dirname == NULL || filename == NULL || size == 0) {
    g_lastIoErr = EINVAL;
    return DOSFALSE;
  }
  dlen = strlen(dirname);
  flen = strlen(filename);
  needSep = (dlen > 0 && dirname[dlen - 1] != '/' && dirname[dlen - 1] != ':');
  need = dlen + (needSep ? 1U : 0U) + flen + 1U;
  if(need > (size_t)size) {
    g_lastIoErr = ENAMETOOLONG;
    return DOSFALSE;
  }
  if(needSep) {
    dirname[dlen++] = '/';
  }
  memcpy(dirname + dlen, filename, flen + 1U);
  g_lastIoErr = 0;
  return DOSTRUE;
}

int32_t MakeLink(const char *name, intptr_t dest, int32_t soft) {
  char resolvedName[1024];
  char resolvedDest[1024];

  if(!NiKomResolvePath(name, resolvedName, sizeof(resolvedName))) {
    g_lastIoErr = ENAMETOOLONG;
    return DOSFALSE;
  }
  if(soft) {
    if(!NiKomResolvePath((const char *)dest, resolvedDest, sizeof(resolvedDest))) {
      g_lastIoErr = ENAMETOOLONG;
      return DOSFALSE;
    }
    if(symlink(resolvedDest, resolvedName) != 0) {
      g_lastIoErr = (int32_t)errno;
      return DOSFALSE;
    }
  } else {
    struct PlatformLock *pl = (struct PlatformLock *)dest;
    if(pl == NULL || link(pl->path, resolvedName) != 0) {
      g_lastIoErr = (int32_t)errno;
      return DOSFALSE;
    }
  }
  g_lastIoErr = 0;
  return DOSTRUE;
}

int32_t ParsePatternNoCase(const char *pat, char *buf, int32_t buflen) {
  size_t len;
  int hasWild = 0;
  size_t i;

  if(pat == NULL || buf == NULL || buflen <= 0) {
    return -1;
  }
  len = strlen(pat);
  if(len + 1 > (size_t)buflen) {
    return -1;
  }
  for(i = 0; i < len; i++) {
    unsigned char c = (unsigned char)pat[i];
    buf[i] = (char)tolower(c);
    if(c == '#' || c == '?' || c == '*') {
      hasWild = 1;
    }
  }
  buf[len] = '\0';
  return hasWild ? 1 : 0;
}

static int matchAmigaWild(const char *pat, const char *str) {
  while(*pat) {
    if(pat[0] == '#' && pat[1] == '?') {
      pat += 2;
      if(*pat == '\0') {
        return 1;
      }
      while(*str) {
        if(matchAmigaWild(pat, str)) {
          return 1;
        }
        str++;
      }
      return matchAmigaWild(pat, str);
    } else if(*pat == '*') {
      pat++;
      if(*pat == '\0') {
        return 1;
      }
      while(*str) {
        if(matchAmigaWild(pat, str)) {
          return 1;
        }
        str++;
      }
      return matchAmigaWild(pat, str);
    } else if(*pat == '?') {
      if(*str == '\0') {
        return 0;
      }
      pat++;
      str++;
    } else {
      if(tolower((unsigned char)*pat) != tolower((unsigned char)*str)) {
        return 0;
      }
      pat++;
      str++;
    }
  }
  return *str == '\0';
}

int32_t MatchPatternNoCase(const char *pat, const char *str) {
  if(pat == NULL || str == NULL) {
    return DOSFALSE;
  }
  return matchAmigaWild(pat, str) ? DOSTRUE : DOSFALSE;
}

int32_t GetVar(const char *name, char *buffer, int32_t size, uint32_t flags) {
  const char *val;
  size_t len;
  (void)flags;
  if(name == NULL || buffer == NULL || size <= 0) {
    return -1;
  }
  val = getenv(name);
  if(val == NULL) {
    return -1;
  }
  len = strlen(val);
  if(len >= (size_t)size) {
    len = (size_t)size - 1;
  }
  memcpy(buffer, val, len);
  buffer[len] = '\0';
  return (int32_t)len;
}

int32_t SetVar(const char *name, const char *buffer, int32_t size, uint32_t flags) {
  (void)size;
  (void)flags;
  if(name == NULL || buffer == NULL) {
    return DOSFALSE;
  }
  return setenv(name, buffer, 1) == 0 ? DOSTRUE : DOSFALSE;
}

struct DateStamp *DateStamp(struct DateStamp *ds) {
  if(ds == NULL) {
    return NULL;
  }
  unixTimeToDateStamp(time(NULL), ds);
  return ds;
}

int32_t FGetC(BPTR fh) {
  int ch;
  if(fh == NULL) {
    g_lastIoErr = EINVAL;
    return -1;
  }
  ch = fgetc((FILE *)fh);
  if(ch == EOF) {
    g_lastIoErr = ferror((FILE *)fh) ? (int32_t)errno : 0;
    return -1;
  }
  g_lastIoErr = 0;
  return (int32_t)ch;
}

int32_t DateToStr(struct DateTime *dt) {
  static const char *months[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
  };
  static const char *days[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"
  };
  time_t t;
  struct tm *tm;

  if(dt == NULL) {
    return DOSFALSE;
  }
  t = (time_t)((long)dt->dat_Stamp.ds_Days * 86400L +
               (long)dt->dat_Stamp.ds_Minute * 60L +
               (long)(dt->dat_Stamp.ds_Tick / TICKS_PER_SECOND) +
               AMIGA_EPOCH_OFFSET);
  tm = localtime(&t);
  if(tm == NULL) {
    return DOSFALSE;
  }
  if(dt->dat_StrDay != NULL) {
    strcpy(dt->dat_StrDay, days[tm->tm_wday]);
  }
  if(dt->dat_StrDate != NULL) {
    sprintf(dt->dat_StrDate, "%02d-%s-%02d",
            tm->tm_mday, months[tm->tm_mon], tm->tm_year % 100);
  }
  if(dt->dat_StrTime != NULL) {
    sprintf(dt->dat_StrTime, "%02d:%02d:%02d",
            tm->tm_hour, tm->tm_min, tm->tm_sec);
  }
  return DOSTRUE;
}

void Delay(int32_t ticks) {
  struct timespec ts;
  if(ticks <= 0) {
    return;
  }
  ts.tv_sec = ticks / TICKS_PER_SECOND;
  ts.tv_nsec = (long)(ticks % TICKS_PER_SECOND) * 20000000L;
  nanosleep(&ts, NULL);
}

int32_t IoErr(void) {
  return g_lastIoErr;
}

char *FilePart(const char *path) {
  const char *p, *last;
  if(path == NULL) {
    return NULL;
  }
  last = path;
  for(p = path; *p != '\0'; p++) {
    if(*p == '/' || *p == ':') {
      last = p + 1;
    }
  }
  return (char *)last;
}

#endif /* !NIKOM_AMIGA */
