#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#include "PlatformRexx.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef NIKOM_HAVE_REGINA
#define INCL_RXSUBCOM
#define INCL_RXFUNC
#define INCL_RXSHV
#define INCL_RXSYSEXIT
#include <rexxsaa.h>
#endif

extern int NiKomResolvePath(const char *amigaPath, char *outBuf, size_t outSize);
extern const char *NiKomGetRootDir(void);
extern const char *NiKomGetTmpDir(void);
extern void NiKForbid(void);
extern void NiKPermit(void);
extern int PlatformIPCIsNodeActive(int nodeId);
extern void Matrix2NiKom(void);
extern int32_t ParsePatternNoCase(const char *pat, char *buf, int32_t buflen);
extern int32_t MatchPatternNoCase(const char *pat, const char *str);
extern void handleRexxCommand(char *cmdName, struct RexxMsg *mess);
extern void handlerexx(struct RexxMsg *mess);

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define REXX_TLS _Thread_local
#else
#define REXX_TLS __thread
#endif

char *CreateArgstring(const char *string, size_t length) {
  char *buf;
  buf = (char *)malloc(length + 1);
  if (buf == NULL) {
    return NULL;
  }
  if (length > 0 && string != NULL) {
    memcpy(buf, string, length);
  }
  buf[length] = '\0';
  return buf;
}

void DeleteArgstring(char *argstring) {
  free(argstring);
}

#ifndef NIKOM_HAVE_REGINA

int PlatformRexxInit(void) {
  return 0;
}

void PlatformRexxThreadCleanup(void) {
}

void PlatformRexxShutdown(void) {
}

int PlatformRexxRunScript(const char *amigaPath, const char *argStr, int *outRc) {
  (void)amigaPath;
  (void)argStr;
  if (outRc != NULL) {
    *outRc = 20;
  }
  return -1;
}

int PlatformRexxRunScriptCLI(const char *amigaPath, const char *argStr,
                             int *outRc, int ioFd) {
  (void)amigaPath;
  (void)argStr;
  (void)ioFd;
  if (outRc != NULL) *outRc = 20;
  return -1;
}

int PlatformRexxTryRunDelete(const char *cmd, char **outBuf, size_t *outLen) {
  (void)cmd;
  if (outBuf != NULL) *outBuf = NULL;
  if (outLen != NULL) *outLen = 0;
  return 0;
}

#else /* NIKOM_HAVE_REGINA */

#define MAX_REXX_FILES 64
#define MAX_CMD_ARGS   64

struct RexxFileSlot {
  int inUse;
  int depth;
  int eofFlag;
  char logicalName[64];
  FILE *fp;
};

static REXX_TLS struct RexxFileSlot g_rexxFiles[MAX_REXX_FILES];
static REXX_TLS int g_rexxDepth = 0;
static REXX_TLS int g_rexxCliMode = 0;
static REXX_TLS int g_rexxCliFd = -1;

static pthread_mutex_t g_hostRexxMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_rexxInitMutex = PTHREAD_MUTEX_INITIALIZER;
static int g_haveSavedSigs = 0;
static struct sigaction g_savedSigInt;
static struct sigaction g_savedSigTerm;
static struct sigaction g_savedSigHup;
static struct sigaction g_savedSigPipe;
static REXX_TLS int g_rexxInitialized = 0;

static void restoreHostSignalsLocked(void) {
  if (!g_haveSavedSigs) {
    return;
  }
  sigaction(SIGINT, &g_savedSigInt, NULL);
  sigaction(SIGTERM, &g_savedSigTerm, NULL);
  sigaction(SIGHUP, &g_savedSigHup, NULL);
  sigaction(SIGPIPE, &g_savedSigPipe, NULL);
}

static const char *g_serverRexxFuncs[] = {
  "USERINFO",
  "MEETINFO",
  "CHGMEET",
  "SYSINFO",
  "NIKPARSE",
  "LASTLOGIN",
  "COMMANDINFO",
  "FILEINFO",
  "AREAINFO",
  "CHGUSER",
  "CREATEFILE",
  "READCONFIG",
  "NODEINFO",
  "NEXTFILE",
  "DELETEFILE",
  "DELNIKFILE",
  "CREATETEXT",
  "TEXTINFO",
  "NEXTUNREAD",
  "CREATELETTER",
  "MEETRIGHT",
  "MEETMEMBER",
  "CHGMEETRIGHT",
  "CHGFILE",
  "KEYINFO",
  "GETDIR",
  "DELOLDTEXTS",
  "STATUSINFO",
  "AREARIGHT",
  "SYSSETTINGS",
  "MOVEFILE",
  "MARKTEXTREAD",
  "MARKTEXTUNREAD",
  "NEXTPATTERNFILE",
  "CHECKUSERPASSWORD",
  "SENDUSERMESSAGE",
  NULL
};

static void setRxString(PRXSTRING target, const char *data, size_t len) {
  if (len == 0) {
    target->strlength = 0;
    return;
  }
  if (len <= (size_t)RXAUTOBUFLEN && target->strptr != NULL) {
    memcpy(target->strptr, data, len);
    target->strlength = (ULONG)len;
  } else {
    char *mem = (char *)RexxAllocateMemory((ULONG)len);
    if (mem != NULL) {
      memcpy(mem, data, len);
      target->strptr = mem;
      target->strlength = (ULONG)len;
    } else {
      target->strlength = 0;
    }
  }
}

static void setRxCStr(PRXSTRING target, const char *str) {
  if (str == NULL) {
    target->strlength = 0;
  } else {
    setRxString(target, str, strlen(str));
  }
}

static char *dupRxString(const RXSTRING *rx) {
  char *buf;
  if (rx == NULL || rx->strptr == NULL) {
    return NULL;
  }
  buf = (char *)malloc((size_t)rx->strlength + 1);
  if (buf == NULL) {
    return NULL;
  }
  if (rx->strlength > 0) {
    memcpy(buf, rx->strptr, (size_t)rx->strlength);
  }
  buf[rx->strlength] = '\0';
  return buf;
}

static struct RexxFileSlot *findRexxFile(const char *name) {
  int i;
  struct RexxFileSlot *best = NULL;

  for (i = 0; i < MAX_REXX_FILES; i++) {
    if (g_rexxFiles[i].inUse && strcmp(g_rexxFiles[i].logicalName, name) == 0) {
      if (best == NULL || g_rexxFiles[i].depth > best->depth) {
        best = &g_rexxFiles[i];
      }
    }
  }
  return best;
}

static void closeRexxFilesAtDepth(int depth) {
  int i;
  for (i = 0; i < MAX_REXX_FILES; i++) {
    if (g_rexxFiles[i].inUse && g_rexxFiles[i].depth == depth) {
      if (g_rexxFiles[i].fp != NULL) {
        fclose(g_rexxFiles[i].fp);
      }
      g_rexxFiles[i].fp = NULL;
      g_rexxFiles[i].inUse = 0;
      g_rexxFiles[i].depth = 0;
      g_rexxFiles[i].eofFlag = 0;
      g_rexxFiles[i].logicalName[0] = '\0';
    }
  }
}

static int hasParentTraversal(const char *path) {
  const char *p = path;
  while (*p != '\0') {
    if (p[0] == '.' && p[1] == '.' &&
        (p == path || p[-1] == '/') &&
        (p[2] == '/' || p[2] == '\0')) {
      return 1;
    }
    p++;
  }
  return 0;
}

static int hasPrefixDir(const char *path, const char *base) {
  size_t blen;
  if (base == NULL || base[0] == '\0') {
    return 0;
  }
  blen = strlen(base);
  while (blen > 1 && base[blen - 1] == '/') {
    blen--;
  }
  if (blen == 1 && base[0] == '/') {
    return path[0] == '/';
  }
  if (strncmp(path, base, blen) != 0) {
    return 0;
  }
  return path[blen] == '\0' || path[blen] == '/';
}

static int isPathWithinSandbox(const char *resolvedPath) {
  char rootReal[1024], tmpReal[1024], targetReal[1024], parentBuf[1024];
  const char *rootDir = NiKomGetRootDir();
  const char *tmpDir = NiKomGetTmpDir();
  const char *rBase = rootDir;
  const char *tBase = tmpDir;
  size_t curLen;

  if (resolvedPath == NULL || resolvedPath[0] == '\0' ||
      hasParentTraversal(resolvedPath)) {
    return 0;
  }
  if (rootDir != NULL && realpath(rootDir, rootReal) != NULL) {
    rBase = rootReal;
  }
  if (tmpDir != NULL && realpath(tmpDir, tmpReal) != NULL) {
    tBase = tmpReal;
  }
  if (realpath(resolvedPath, targetReal) != NULL) {
    return hasPrefixDir(targetReal, rBase) || hasPrefixDir(targetReal, tBase);
  }
  curLen = strlen(resolvedPath);
  if (curLen < sizeof(parentBuf)) {
    memcpy(parentBuf, resolvedPath, curLen + 1);
    for (;;) {
      char *slash = strrchr(parentBuf, '/');
      if (slash == NULL) {
        break;
      }
      if (slash == parentBuf) {
        parentBuf[1] = '\0';
      } else {
        *slash = '\0';
      }
      if (realpath(parentBuf, targetReal) != NULL) {
        return hasPrefixDir(targetReal, rBase) || hasPrefixDir(targetReal, tBase);
      }
      if (slash == parentBuf) {
        break;
      }
    }
  }
  return hasPrefixDir(resolvedPath, rBase) || hasPrefixDir(resolvedPath, tBase);
}

static int resolveRexxSandboxPath(const char *amigaPath, char *outBuf,
                                  size_t outSize) {
  if (!NiKomResolvePath(amigaPath, outBuf, outSize)) {
    return 0;
  }
  return isPathWithinSandbox(outBuf);
}

static APIRET APIENTRY rexxBifOpen(PCSZ name, ULONG argc, PRXSTRING argv,
                                   PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  char *path;
  char *modeStr;
  char resolved[1024];
  const char *cMode = "rb";
  int appendMode = 0;
  int i, freeSlot = -1;
  FILE *fp;

  (void)name;
  (void)queuename;
  if (argc < 2 || argc > 3) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  path = dupRxString(&argv[1]);
  modeStr = (argc >= 3 && argv[2].strptr != NULL) ? dupRxString(&argv[2]) : NULL;
  if (logical == NULL || path == NULL) {
    free(logical);
    free(path);
    free(modeStr);
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }

  for (i = 0; i < MAX_REXX_FILES; i++) {
    if (g_rexxFiles[i].inUse) {
      if (g_rexxFiles[i].depth == g_rexxDepth &&
          strcmp(g_rexxFiles[i].logicalName, logical) == 0) {
        free(logical);
        free(path);
        free(modeStr);
        setRxCStr(retstr, "0");
        return RXFUNC_OK;
      }
    } else if (freeSlot < 0) {
      freeSlot = i;
    }
  }

  if (freeSlot < 0) {
    free(logical);
    free(path);
    free(modeStr);
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }

  if (modeStr != NULL && modeStr[0] != '\0') {
    int ch = toupper((unsigned char)modeStr[0]);
    if (ch == 'W') {
      cMode = "wb";
    } else if (ch == 'A') {
      cMode = "ab+";
      appendMode = 1;
    } else if (ch == 'R') {
      cMode = "rb";
    } else {
      free(logical);
      free(path);
      free(modeStr);
      setRxCStr(retstr, "0");
      return RXFUNC_OK;
    }
  }

  if (!resolveRexxSandboxPath(path, resolved, sizeof(resolved))) {
    free(logical);
    free(path);
    free(modeStr);
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }

  fp = fopen(resolved, cMode);
  if (fp == NULL) {
    free(logical);
    free(path);
    free(modeStr);
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  if (appendMode) {
    fseek(fp, 0L, SEEK_END);
  }

  g_rexxFiles[freeSlot].inUse = 1;
  g_rexxFiles[freeSlot].depth = g_rexxDepth;
  g_rexxFiles[freeSlot].eofFlag = 0;
  strncpy(g_rexxFiles[freeSlot].logicalName, logical,
          sizeof(g_rexxFiles[freeSlot].logicalName) - 1);
  g_rexxFiles[freeSlot].logicalName[sizeof(g_rexxFiles[freeSlot].logicalName) - 1] = '\0';
  g_rexxFiles[freeSlot].fp = fp;

  free(logical);
  free(path);
  free(modeStr);
  setRxCStr(retstr, "1");
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifClose(PCSZ name, ULONG argc, PRXSTRING argv,
                                    PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  struct RexxFileSlot *slot;

  (void)name;
  (void)queuename;
  if (argc != 1) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  if (logical == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  free(logical);
  if (slot == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  if (slot->fp != NULL) {
    fclose(slot->fp);
  }
  slot->fp = NULL;
  slot->inUse = 0;
  slot->depth = 0;
  slot->eofFlag = 0;
  slot->logicalName[0] = '\0';
  setRxCStr(retstr, "1");
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifReadLn(PCSZ name, ULONG argc, PRXSTRING argv,
                                     PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  struct RexxFileSlot *slot;
  size_t cap = 256, len = 0;
  char *buf;
  int ch;

  (void)name;
  (void)queuename;
  if (argc != 1) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  if (logical == NULL) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  free(logical);
  if (slot == NULL || slot->fp == NULL) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }

  buf = (char *)malloc(cap);
  if (buf == NULL) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }

  for (;;) {
    ch = fgetc(slot->fp);
    if (ch == EOF) {
      slot->eofFlag = 1;
      break;
    }
    if (ch == '\n') {
      break;
    }
    if (len + 1 >= cap) {
      char *nbuf;
      cap *= 2;
      nbuf = (char *)realloc(buf, cap);
      if (nbuf == NULL) {
        break;
      }
      buf = nbuf;
    }
    buf[len++] = (char)ch;
  }
  if (len > 0 && buf[len - 1] == '\r') {
    len--;
  }
  setRxString(retstr, buf, len);
  free(buf);
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifWriteLn(PCSZ name, ULONG argc, PRXSTRING argv,
                                      PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  struct RexxFileSlot *slot;
  size_t written = 0;
  char numBuf[32];

  (void)name;
  (void)queuename;
  if (argc < 1 || argc > 2) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  if (logical == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  free(logical);
  if (slot == NULL || slot->fp == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  if (argc >= 2 && argv[1].strptr != NULL && argv[1].strlength > 0) {
    written = fwrite(argv[1].strptr, 1, (size_t)argv[1].strlength, slot->fp);
  }
  if (fputc('\n', slot->fp) != EOF) {
    written++;
  }
  fflush(slot->fp);
  sprintf(numBuf, "%lu", (unsigned long)written);
  setRxCStr(retstr, numBuf);
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifReadCh(PCSZ name, ULONG argc, PRXSTRING argv,
                                     PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  struct RexxFileSlot *slot;
  long count = 1;
  char *buf;
  size_t nread;

  (void)name;
  (void)queuename;
  if (argc < 1 || argc > 2) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  if (logical == NULL) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  free(logical);
  if (slot == NULL || slot->fp == NULL) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }
  if (argc >= 2 && argv[1].strptr != NULL) {
    char *cntStr = dupRxString(&argv[1]);
    if (cntStr != NULL) {
      count = atol(cntStr);
      free(cntStr);
    }
  }
  if (count <= 0) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }
  if (count > 65535L) {
    count = 65535L;
  }
  buf = (char *)malloc((size_t)count);
  if (buf == NULL) {
    setRxString(retstr, "", 0);
    return RXFUNC_OK;
  }
  nread = fread(buf, 1, (size_t)count, slot->fp);
  if ((long)nread < count && feof(slot->fp)) {
    slot->eofFlag = 1;
  }
  setRxString(retstr, buf, nread);
  free(buf);
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifWriteCh(PCSZ name, ULONG argc, PRXSTRING argv,
                                      PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  struct RexxFileSlot *slot;
  size_t written = 0;
  char numBuf[32];

  (void)name;
  (void)queuename;
  if (argc != 2) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  if (logical == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  free(logical);
  if (slot == NULL || slot->fp == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  if (argv[1].strptr != NULL && argv[1].strlength > 0) {
    written = fwrite(argv[1].strptr, 1, (size_t)argv[1].strlength, slot->fp);
  }
  fflush(slot->fp);
  sprintf(numBuf, "%lu", (unsigned long)written);
  setRxCStr(retstr, numBuf);
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifEof(PCSZ name, ULONG argc, PRXSTRING argv,
                                  PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  struct RexxFileSlot *slot;

  (void)name;
  (void)queuename;
  if (argc != 1) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  if (logical == NULL) {
    setRxCStr(retstr, "1");
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  free(logical);
  if (slot == NULL || slot->fp == NULL || slot->eofFlag) {
    setRxCStr(retstr, "1");
  } else {
    setRxCStr(retstr, "0");
  }
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifSeek(PCSZ name, ULONG argc, PRXSTRING argv,
                                   PCSZ queuename, PRXSTRING retstr) {
  char *logical;
  char *offStr;
  char *anchorStr;
  struct RexxFileSlot *slot;
  long offset;
  int whence = SEEK_CUR;
  long pos;
  char numBuf[32];

  (void)name;
  (void)queuename;
  if (argc < 2 || argc > 3) {
    return 40;
  }
  logical = dupRxString(&argv[0]);
  offStr = dupRxString(&argv[1]);
  anchorStr = (argc >= 3 && argv[2].strptr != NULL) ? dupRxString(&argv[2]) : NULL;
  if (logical == NULL || offStr == NULL) {
    free(logical);
    free(offStr);
    free(anchorStr);
    setRxCStr(retstr, "-1");
    return RXFUNC_OK;
  }
  slot = findRexxFile(logical);
  offset = atol(offStr);
  if (anchorStr != NULL && anchorStr[0] != '\0') {
    int ch = toupper((unsigned char)anchorStr[0]);
    if (ch == 'B') {
      whence = SEEK_SET;
    } else if (ch == 'E') {
      whence = SEEK_END;
    } else {
      whence = SEEK_CUR;
    }
  }
  free(logical);
  free(offStr);
  free(anchorStr);

  if (slot == NULL || slot->fp == NULL) {
    setRxCStr(retstr, "-1");
    return RXFUNC_OK;
  }
  clearerr(slot->fp);
  slot->eofFlag = 0;
  if (fseek(slot->fp, offset, whence) != 0) {
    setRxCStr(retstr, "-1");
    return RXFUNC_OK;
  }
  pos = ftell(slot->fp);
  sprintf(numBuf, "%ld", pos);
  setRxCStr(retstr, numBuf);
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifExists(PCSZ name, ULONG argc, PRXSTRING argv,
                                     PCSZ queuename, PRXSTRING retstr) {
  char *path;
  char resolved[1024];
  struct stat st;

  (void)name;
  (void)queuename;
  if (argc != 1) {
    return 40;
  }
  path = dupRxString(&argv[0]);
  if (path == NULL) {
    setRxCStr(retstr, "0");
    return RXFUNC_OK;
  }
  if (resolveRexxSandboxPath(path, resolved, sizeof(resolved)) &&
      stat(resolved, &st) == 0) {
    setRxCStr(retstr, "1");
  } else {
    setRxCStr(retstr, "0");
  }
  free(path);
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifDelete(PCSZ name, ULONG argc, PRXSTRING argv,
                                     PCSZ queuename, PRXSTRING retstr) {
  char *path;
  char resolved[1024];
  int ok = 0;

  (void)name;
  (void)queuename;
  if (argc != 1) {
    return 40;
  }
  path = dupRxString(&argv[0]);
  if (path != NULL && resolveRexxSandboxPath(path, resolved, sizeof(resolved))) {
    if (unlink(resolved) == 0 || rmdir(resolved) == 0) {
      ok = 1;
    }
  }
  free(path);
  setRxCStr(retstr, ok ? "1" : "0");
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifRename(PCSZ name, ULONG argc, PRXSTRING argv,
                                     PCSZ queuename, PRXSTRING retstr) {
  char *oldPath;
  char *newPath;
  char oldRes[1024];
  char newRes[1024];
  int ok = 0;

  (void)name;
  (void)queuename;
  if (argc != 2) {
    return 40;
  }
  oldPath = dupRxString(&argv[0]);
  newPath = dupRxString(&argv[1]);
  if (oldPath != NULL && newPath != NULL &&
      resolveRexxSandboxPath(oldPath, oldRes, sizeof(oldRes)) &&
      resolveRexxSandboxPath(newPath, newRes, sizeof(newRes))) {
    if (rename(oldRes, newRes) == 0) {
      ok = 1;
    }
  }
  free(oldPath);
  free(newPath);
  setRxCStr(retstr, ok ? "1" : "0");
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifMakeDir(PCSZ name, ULONG argc, PRXSTRING argv,
                                      PCSZ queuename, PRXSTRING retstr) {
  char *path;
  char resolved[1024];
  int ok = 0;

  (void)name;
  (void)queuename;
  if (argc != 1) {
    return 40;
  }
  path = dupRxString(&argv[0]);
  if (path != NULL && resolveRexxSandboxPath(path, resolved, sizeof(resolved))) {
    if (mkdir(resolved, 0755) == 0) {
      ok = 1;
    }
  }
  free(path);
  setRxCStr(retstr, ok ? "1" : "0");
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifAddLib(PCSZ name, ULONG argc, PRXSTRING argv,
                                     PCSZ queuename, PRXSTRING retstr) {
  (void)name;
  (void)argv;
  (void)queuename;
  if (argc < 2 || argc > 4) {
    return 40;
  }
  setRxCStr(retstr, "1");
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxBifShow(PCSZ name, ULONG argc, PRXSTRING argv,
                                   PCSZ queuename, PRXSTRING retstr) {
  const char *items[96];
  char nodePorts[32][24];
  int count = 0, i, opt, caseInsensitive = 0;

  (void)name;
  (void)queuename;
  if (argc < 1 || argc > 3 || argv[0].strptr == NULL || argv[0].strlength == 0) {
    return 40;
  }
  opt = toupper((unsigned char)argv[0].strptr[0]);
  if (opt == 'L') {
    items[count++] = "rexxsupport.library";
    items[count++] = "nikom.library";
    caseInsensitive = 1;
  } else if (opt == 'P') {
    items[count++] = "REXX";
    items[count++] = "NIKOMREXXHOST";
    items[count++] = "NiKomPort";
    items[count++] = "NiKomPermit";
    for (i = 0; i < 32; i++) {
      if (PlatformIPCIsNodeActive(i)) {
        snprintf(nodePorts[i], sizeof(nodePorts[i]), "NiKomRexx%d", i);
        items[count++] = nodePorts[i];
      }
    }
  } else if (opt == 'F') {
    for (i = 0; i < MAX_REXX_FILES && count < 96; i++) {
      if (g_rexxFiles[i].inUse) {
        items[count++] = g_rexxFiles[i].logicalName;
      }
    }
  } else if (opt == 'C') {
    count = 0;
  } else {
    return 40;
  }

  if (argc >= 2 && argv[1].strptr != NULL) {
    char *target = dupRxString(&argv[1]);
    int found = 0;
    if (target != NULL) {
      for (i = 0; i < count; i++) {
        int match = caseInsensitive ? (strcasecmp(items[i], target) == 0)
                                    : (strcmp(items[i], target) == 0);
        if (match) {
          found = 1;
          break;
        }
      }
      free(target);
    }
    setRxCStr(retstr, found ? "1" : "0");
    return RXFUNC_OK;
  }

  {
    char sep = ' ';
    size_t total = 0, pos = 0;
    char *buf;

    if (argc >= 3 && argv[2].strptr != NULL && argv[2].strlength > 0) {
      sep = argv[2].strptr[0];
    }
    for (i = 0; i < count; i++) {
      total += strlen(items[i]) + (i > 0 ? 1 : 0);
    }
    if (total == 0) {
      setRxString(retstr, "", 0);
      return RXFUNC_OK;
    }
    buf = (char *)malloc(total);
    if (buf == NULL) {
      setRxString(retstr, "", 0);
      return RXFUNC_OK;
    }
    for (i = 0; i < count; i++) {
      size_t slen = strlen(items[i]);
      if (i > 0) {
        buf[pos++] = sep;
      }
      memcpy(buf + pos, items[i], slen);
      pos += slen;
    }
    setRxString(retstr, buf, pos);
    free(buf);
  }
  return RXFUNC_OK;
}

static APIRET APIENTRY rexxMatrix2NiKom(PCSZ name, ULONG argc, PRXSTRING argv,
                                        PCSZ queuename, PRXSTRING retstr) {
  (void)name;
  (void)argv;
  (void)queuename;
  if (argc != 0) {
    return 40;
  }
  NiKForbid();
  pthread_mutex_lock(&g_hostRexxMutex);
  Matrix2NiKom();
  pthread_mutex_unlock(&g_hostRexxMutex);
  NiKPermit();
  setRxCStr(retstr, "0");
  return RXFUNC_OK;
}

static APIRET APIENTRY nikomServerFunc(PCSZ name, ULONG argc, PRXSTRING argv,
                                       PCSZ queuename, PRXSTRING retstr) {
  struct RexxMsg mess;
  char arg0[64];
  char *argCopies[15];
  ULONG i, nArgs;
  size_t j;

  (void)queuename;
  memset(&mess, 0, sizeof(mess));
  memset(argCopies, 0, sizeof(argCopies));

  for (j = 0; j < sizeof(arg0) - 1 && name[j] != '\0'; j++) {
    arg0[j] = (char)toupper((unsigned char)name[j]);
  }
  arg0[j] = '\0';

  mess.rm_Action = RXFUNC | RXFF_RESULT;
  mess.rm_Args[0] = arg0;

  nArgs = (argc > 15) ? 15 : argc;
  for (i = 0; i < nArgs; i++) {
    if (argv[i].strptr != NULL) {
      argCopies[i] = dupRxString(&argv[i]);
      mess.rm_Args[i + 1] = argCopies[i];
    }
  }

  NiKForbid();
  pthread_mutex_lock(&g_hostRexxMutex);
  handlerexx(&mess);
  pthread_mutex_unlock(&g_hostRexxMutex);
  NiKPermit();

  for (i = 0; i < nArgs; i++) {
    free(argCopies[i]);
  }

  if (mess.rm_Result1 != 0) {
    return 40;
  }
  if (mess.rm_Result2 != 0) {
    const char *res = (const char *)mess.rm_Result2;
    setRxString(retstr, res, strlen(res));
    DeleteArgstring((char *)mess.rm_Result2);
  } else {
    setRxString(retstr, "", 0);
  }
  return RXFUNC_OK;
}

static void setRexxResultVar(const char *value) {
  SHVBLOCK shv;
  static char varName[] = "RESULT";

  memset(&shv, 0, sizeof(shv));
  shv.shvname.strptr = varName;
  shv.shvname.strlength = 6;
  shv.shvnamelen = 6;

  if (value != NULL) {
    shv.shvcode = RXSHV_SYSET;
    shv.shvvalue.strptr = (char *)value;
    shv.shvvalue.strlength = (ULONG)strlen(value);
    shv.shvvaluelen = shv.shvvalue.strlength;
  } else {
    shv.shvcode = RXSHV_SYDRO;
  }
  RexxVariablePool(&shv);
}

static void writeAllCli(int fd, const char *data, size_t len) {
  size_t off = 0;
  while (off < len) {
    ssize_t n = write(fd, data + off, len - off);
    if (n <= 0) {
      if (n < 0 && errno == EINTR) continue;
      break;
    }
    off += (size_t)n;
  }
}

static ssize_t readLineCli(int fd, char *buf, size_t bufSize) {
  size_t len = 0;
  while (len + 1 < bufSize) {
    char c;
    ssize_t n = read(fd, &c, 1);
    if (n < 0) {
      if (errno == EINTR) continue;
      break;
    }
    if (n == 0) {
      break;
    }
    if (c == '\n') {
      break;
    }
    if (c != '\r') {
      buf[len++] = c;
    }
  }
  buf[len] = '\0';
  return (ssize_t)len;
}

static LONG APIENTRY rexxSioExit(LONG exitNum, LONG subfunc, PEXIT parmBlock) {
  if (exitNum == RXSIO && g_rexxCliMode && g_rexxCliFd >= 0) {
    if (subfunc == RXSIOSAY) {
      RXSIOSAY_PARM *p = (RXSIOSAY_PARM *)parmBlock;
      writeAllCli(g_rexxCliFd, "O:", 2);
      if (p != NULL && p->rxsio_string.strptr != NULL && p->rxsio_string.strlength > 0) {
        writeAllCli(g_rexxCliFd, p->rxsio_string.strptr, (size_t)p->rxsio_string.strlength);
      }
      writeAllCli(g_rexxCliFd, "\n", 1);
      return RXEXIT_HANDLED;
    }
    if (subfunc == RXSIOTRD) {
      RXSIOTRD_PARM *p = (RXSIOTRD_PARM *)parmBlock;
      char inBuf[1024];
      ssize_t n;
      writeAllCli(g_rexxCliFd, "I:\n", 3);
      n = readLineCli(g_rexxCliFd, inBuf, sizeof(inBuf));
      if (p != NULL) {
        if (n < 0) n = 0;
        setRxString(&p->rxsiotrd_retc, inBuf, (size_t)n);
      }
      return RXEXIT_HANDLED;
    }
  }
  return RXEXIT_NOT_HANDLED;
}

static APIRET APIENTRY nikomNodeSubcom(PRXSTRING command, PUSHORT flags,
                                       PRXSTRING retstr) {
  char *cmdBuf;
  struct RexxMsg mess;
  char rcBuf[32];

  if (g_rexxCliMode) {
    *flags = RXSUBCOM_ERROR;
    setRxCStr(retstr, "10");
    return RXSUBCOM_OK;
  }

  cmdBuf = dupRxString(command);
  if (cmdBuf == NULL) {
    *flags = RXSUBCOM_FAILURE;
    setRxCStr(retstr, "20");
    return RXSUBCOM_OK;
  }

  memset(&mess, 0, sizeof(mess));
  mess.rm_Action = RXCOMM | RXFF_RESULT;
  mess.rm_Args[0] = cmdBuf;

  handleRexxCommand(cmdBuf, &mess);
  free(cmdBuf);

  if (mess.rm_Result2 != 0) {
    char *resStr = (char *)mess.rm_Result2;
    setRexxResultVar(resStr);
    DeleteArgstring(resStr);
  } else {
    setRexxResultVar(NULL);
  }

  sprintf(rcBuf, "%ld", (long)mess.rm_Result1);
  setRxCStr(retstr, rcBuf);
  *flags = (mess.rm_Result1 != 0) ? RXSUBCOM_ERROR : RXSUBCOM_OK;
  return RXSUBCOM_OK;
}

static int removePathRecursive(const char *path) {
  struct stat st;
  if (path == NULL || path[0] == '\0' || strcmp(path, "/") == 0) {
    return -1;
  }
  if (lstat(path, &st) != 0) {
    return -1;
  }
  if (S_ISDIR(st.st_mode)) {
    DIR *dir = opendir(path);
    struct dirent *ent;
    if (dir == NULL) {
      return -1;
    }
    while ((ent = readdir(dir)) != NULL) {
      char child[1024];
      if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
        continue;
      }
      if (snprintf(child, sizeof(child), "%s/%s", path, ent->d_name) < (int)sizeof(child)) {
        removePathRecursive(child);
      }
    }
    closedir(dir);
    return rmdir(path);
  }
  return unlink(path);
}

static int copyFilePath(const char *src, const char *dst) {
  struct stat st;
  char dstPath[1024];
  const char *target = dst;
  FILE *in, *out;
  char buf[4096];
  size_t n;

  if (stat(dst, &st) == 0 && S_ISDIR(st.st_mode)) {
    const char *base = strrchr(src, '/');
    base = (base != NULL) ? base + 1 : src;
    if (snprintf(dstPath, sizeof(dstPath), "%s/%s", dst, base) >= (int)sizeof(dstPath)) {
      return -1;
    }
    target = dstPath;
  }
  in = fopen(src, "rb");
  if (in == NULL) {
    return -1;
  }
  out = fopen(target, "wb");
  if (out == NULL) {
    fclose(in);
    return -1;
  }
  while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
    if (fwrite(buf, 1, n, out) != n) {
      fclose(in);
      fclose(out);
      unlink(target);
      return -1;
    }
  }
  fclose(in);
  if (fclose(out) != 0) {
    unlink(target);
    return -1;
  }
  return 0;
}

static int moveFilePath(const char *src, const char *dst) {
  struct stat st;
  char dstPath[1024];
  const char *target = dst;

  if (stat(dst, &st) == 0 && S_ISDIR(st.st_mode)) {
    const char *base = strrchr(src, '/');
    base = (base != NULL) ? base + 1 : src;
    if (snprintf(dstPath, sizeof(dstPath), "%s/%s", dst, base) >= (int)sizeof(dstPath)) {
      return -1;
    }
    target = dstPath;
  }
  if (rename(src, target) == 0) {
    return 0;
  }
  if (errno == EXDEV) {
    FILE *in = fopen(src, "rb");
    FILE *out;
    char buf[4096];
    size_t n;
    if (in == NULL) {
      return -1;
    }
    out = fopen(target, "wb");
    if (out == NULL) {
      fclose(in);
      return -1;
    }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
      if (fwrite(buf, 1, n, out) != n) {
        fclose(in);
        fclose(out);
        unlink(target);
        return -1;
      }
    }
    fclose(in);
    if (fclose(out) != 0) {
      unlink(target);
      return -1;
    }
    return unlink(src);
  }
  return -1;
}

static int tokenizeCommand(char *line, char **tokens, int maxTokens) {
  int count = 0;
  char *p = line;

  while (*p != '\0' && count < maxTokens) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
      p++;
    }
    if (*p == '\0') {
      break;
    }
    if (*p == '"' || *p == '\'') {
      char q = *p++;
      tokens[count++] = p;
      while (*p != '\0' && *p != q) {
        p++;
      }
      if (*p == q) {
        *p++ = '\0';
      }
    } else {
      tokens[count++] = p;
      while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        p++;
      }
      if (*p != '\0') {
        *p++ = '\0';
      }
    }
  }
  return count;
}

static FILE *openRedirectOut(const char *redirectPath) {
  char redRes[1024];
  if (redirectPath == NULL || strcasecmp(redirectPath, "nil:") == 0) {
    return NULL;
  }
  if (!resolveRexxSandboxPath(redirectPath, redRes, sizeof(redRes))) {
    return NULL;
  }
  return fopen(redRes, "w");
}

static void formatDiskSize(unsigned long long bytes, char *buf, size_t bufSize) {
  static const char *units[] = { "B", "K", "M", "G", "T" };
  unsigned int u = 0;
  unsigned long long val = bytes;
  while (val >= 1024ULL * 10ULL && u < 4) {
    val /= 1024ULL;
    u++;
  }
  snprintf(buf, bufSize, "%llu%s", val, units[u]);
}

static void writeDiskInfoRow(FILE *out, const char *unit, const char *amigaPath,
                             const char *volName) {
  char resolved[1024];
  struct statvfs sv;
  unsigned long long bsize, total, avail, used;
  unsigned int pct = 0;
  char sTotal[32], sUsed[32], sFree[32];
  const char *status;

  if (!NiKomResolvePath(amigaPath, resolved, sizeof(resolved)) ||
      statvfs(resolved, &sv) != 0) {
    return;
  }
  bsize = (sv.f_frsize > 0) ? (unsigned long long)sv.f_frsize
                            : (unsigned long long)sv.f_bsize;
  total = (unsigned long long)sv.f_blocks * bsize;
  avail = (unsigned long long)sv.f_bavail * bsize;
  used = (total >= avail) ? (total - avail) : 0ULL;
  if (total > 0) {
    pct = (unsigned int)((used * 100ULL) / total);
  }
  formatDiskSize(total, sTotal, sizeof(sTotal));
  formatDiskSize(used, sUsed, sizeof(sUsed));
  formatDiskSize(avail, sFree, sizeof(sFree));
  status = (sv.f_flag & ST_RDONLY) ? "Read Only" : "Read/Write";
  fprintf(out, "%-8s %6s %7s %7s %3u%% %4u  %-10s %s\n",
          unit, sTotal, sUsed, sFree, pct, 0U, status, volName);
}

static int readHostMemory(unsigned long long *outTotal, unsigned long long *outAvail) {
  FILE *fp;
  char line[256];
  unsigned long long memTotal = 0, memAvail = 0, memFree = 0;
  int haveTotal = 0, haveAvail = 0, haveFree = 0;

  fp = fopen("/proc/meminfo", "r");
  if (fp != NULL) {
    while (fgets(line, sizeof(line), fp) != NULL) {
      unsigned long long kb = 0;
      if (sscanf(line, "MemTotal: %llu kB", &kb) == 1) {
        memTotal = kb * 1024ULL;
        haveTotal = 1;
      } else if (sscanf(line, "MemAvailable: %llu kB", &kb) == 1) {
        memAvail = kb * 1024ULL;
        haveAvail = 1;
      } else if (sscanf(line, "MemFree: %llu kB", &kb) == 1) {
        memFree = kb * 1024ULL;
        haveFree = 1;
      }
    }
    fclose(fp);
  }
  if (!haveTotal) {
#ifdef _SC_PHYS_PAGES
    long pages = sysconf(_SC_PHYS_PAGES);
    long psize = sysconf(_SC_PAGESIZE);
    if (pages > 0 && psize > 0) {
      memTotal = (unsigned long long)pages * (unsigned long long)psize;
      haveTotal = 1;
    }
#endif
  }
  if (!haveAvail) {
    if (haveFree) {
      memAvail = memFree;
      haveAvail = 1;
    }
#ifdef _SC_AVPHYS_PAGES
    else {
      long apages = sysconf(_SC_AVPHYS_PAGES);
      long psize = sysconf(_SC_PAGESIZE);
      if (apages > 0 && psize > 0) {
        memAvail = (unsigned long long)apages * (unsigned long long)psize;
        haveAvail = 1;
      }
    }
#endif
  }
  *outTotal = memTotal;
  *outAvail = haveAvail ? memAvail : 0ULL;
  return haveTotal;
}

static void appendDynStr(char **buf, size_t *len, size_t *cap, const char *s) {
  size_t slen;
  if (buf == NULL || s == NULL) {
    return;
  }
  slen = strlen(s);
  if (*len + slen + 1 > *cap) {
    size_t ncap = *cap ? *cap * 2 : 512;
    char *nbuf;
    while (ncap < *len + slen + 1) {
      ncap *= 2;
    }
    nbuf = (char *)realloc(*buf, ncap);
    if (nbuf == NULL) {
      return;
    }
    *buf = nbuf;
    *cap = ncap;
  }
  memcpy(*buf + *len, s, slen);
  *len += slen;
  (*buf)[*len] = '\0';
}

static int runAmigaDelete(char **args, int argCount, FILE *outFile,
                          char **outBuf, size_t *outLen) {
  int i, recursive = 0, quiet = 0, rc = 0;
  size_t outCap = 0;

  for (i = 1; i < argCount; i++) {
    if (strcasecmp(args[i], "ALL") == 0) {
      recursive = 1;
    } else if (strcasecmp(args[i], "QUIET") == 0 ||
               strcasecmp(args[i], "FORCE") == 0) {
      quiet = 1;
    }
  }
  for (i = 1; i < argCount; i++) {
    const char *slash;
    const char *colon;
    const char *sep;
    const char *leaf;
    char patBuf[512];
    int hasWild;

    if (strcasecmp(args[i], "ALL") == 0 ||
        strcasecmp(args[i], "QUIET") == 0 ||
        strcasecmp(args[i], "FORCE") == 0) {
      continue;
    }
    slash = strrchr(args[i], '/');
    colon = strrchr(args[i], ':');
    sep = (slash != NULL && (colon == NULL || slash > colon)) ? slash : colon;
    leaf = (sep != NULL) ? sep + 1 : args[i];
    hasWild = (ParsePatternNoCase(leaf, patBuf, (int32_t)sizeof(patBuf)) == 1);

    if (hasWild) {
      char dirAmiga[1024], dirRes[1024];
      size_t dlen = (sep != NULL) ? (size_t)(sep - args[i] + 1) : 0;
      DIR *dir;
      struct dirent *ent;
      int matched = 0;

      if (dlen >= sizeof(dirAmiga)) {
        if (!quiet) rc = 5;
        continue;
      }
      if (dlen > 0) {
        memcpy(dirAmiga, args[i], dlen);
        dirAmiga[dlen] = '\0';
      } else {
        strcpy(dirAmiga, ".");
      }
      if (!resolveRexxSandboxPath(dirAmiga, dirRes, sizeof(dirRes)) ||
          (dir = opendir(dirRes)) == NULL) {
        if (!quiet) rc = 5;
        continue;
      }
      while ((ent = readdir(dir)) != NULL) {
        char child[1280], msg[1400];
        int ok;
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
          continue;
        }
        if (!MatchPatternNoCase(patBuf, ent->d_name)) {
          continue;
        }
        matched = 1;
        if (snprintf(child, sizeof(child), "%s/%s", dirRes, ent->d_name) >= (int)sizeof(child)) {
          continue;
        }
        ok = recursive ? (removePathRecursive(child) == 0)
                       : (unlink(child) == 0 || rmdir(child) == 0);
        if (ok) {
          if (!quiet) {
            snprintf(msg, sizeof(msg), "   %s  Deleted\n", ent->d_name);
            if (outFile != NULL) fputs(msg, outFile);
            appendDynStr(outBuf, outLen, &outCap, msg);
          }
        } else if (!quiet) {
          rc = 5;
          snprintf(msg, sizeof(msg), "   %s  Not Deleted\n", ent->d_name);
          if (outFile != NULL) fputs(msg, outFile);
          appendDynStr(outBuf, outLen, &outCap, msg);
        }
      }
      closedir(dir);
      if (!matched && !quiet) {
        rc = 5;
      }
    } else {
      char resolved[1024], msg[1400];
      int ok;
      if (!resolveRexxSandboxPath(args[i], resolved, sizeof(resolved))) {
        if (!quiet) rc = 5;
        continue;
      }
      ok = recursive ? (removePathRecursive(resolved) == 0)
                     : (unlink(resolved) == 0 || rmdir(resolved) == 0);
      if (ok) {
        if (!quiet) {
          snprintf(msg, sizeof(msg), "   %s  Deleted\n", leaf);
          if (outFile != NULL) fputs(msg, outFile);
          appendDynStr(outBuf, outLen, &outCap, msg);
        }
      } else if (!quiet) {
        rc = 5;
      }
    }
  }
  return rc;
}

int PlatformRexxTryRunDelete(const char *cmd, char **outBuf, size_t *outLen) {
  char *cmdBuf;
  char *rawTokens[MAX_CMD_ARGS];
  char *args[MAX_CMD_ARGS];
  int rawCount, argCount = 0, i;
  const char *redirectPath = NULL;
  FILE *outFile = NULL;
  size_t len = 0;

  if (outBuf != NULL) *outBuf = NULL;
  if (outLen != NULL) *outLen = 0;
  if (cmd == NULL) {
    return 0;
  }
  cmdBuf = (char *)malloc(strlen(cmd) + 1);
  if (cmdBuf == NULL) {
    return 0;
  }
  strcpy(cmdBuf, cmd);
  rawCount = tokenizeCommand(cmdBuf, rawTokens, MAX_CMD_ARGS);
  for (i = 0; i < rawCount; i++) {
    if (rawTokens[i][0] == '>') {
      if (rawTokens[i][1] != '\0') {
        redirectPath = &rawTokens[i][1];
      } else if (i + 1 < rawCount) {
        redirectPath = rawTokens[++i];
      }
    } else {
      args[argCount++] = rawTokens[i];
    }
  }
  if (argCount == 0 || strcasecmp(args[0], "delete") != 0) {
    free(cmdBuf);
    return 0;
  }
  if (redirectPath != NULL) {
    outFile = openRedirectOut(redirectPath);
    if (strcasecmp(redirectPath, "nil:") == 0 || outFile != NULL) {
      (void)runAmigaDelete(args, argCount, outFile, NULL, NULL);
    }
    if (outFile != NULL) fclose(outFile);
  } else {
    (void)runAmigaDelete(args, argCount, NULL, outBuf, &len);
    if (outLen != NULL) *outLen = len;
  }
  free(cmdBuf);
  return 1;
}

static int runSafeExternalTool(const char *prog, char **args, int argCount,
                               const char *redirectPath) {
  char *argv[MAX_CMD_ARGS + 1];
  char resolvedArgs[MAX_CMD_ARGS][1024];
  char redRes[1024];
  int i, isLha, expectPath = 0, hasRedir = 0, status = 0;
  pid_t pid;

  if (argCount < 2 || argCount > MAX_CMD_ARGS) {
    return 20;
  }
  isLha = (strcasecmp(prog, "lha") == 0);
  argv[0] = (char *)prog;
  for (i = 1; i < argCount; i++) {
    int isOption = 0;
    if (!expectPath && args[i][0] == '-') {
      if (isLha && (args[i][1] == 'w' || args[i][1] == 'W')) {
        const char *wp = (args[i][2] == '=') ? &args[i][3] : &args[i][2];
        char wRes[1000];
        if (wp[0] == '\0' ||
            !resolveRexxSandboxPath(wp, wRes, sizeof(wRes)) ||
            snprintf(resolvedArgs[i], sizeof(resolvedArgs[i]), "-w=%s", wRes) >=
                (int)sizeof(resolvedArgs[i])) {
          return 20;
        }
        argv[i] = resolvedArgs[i];
        continue;
      }
      if (!isLha && strcmp(args[i], "-d") == 0) {
        expectPath = 1;
      }
      isOption = 1;
    } else if (isLha && i == 1 && strchr(args[i], '/') == NULL &&
               strchr(args[i], ':') == NULL) {
      isOption = 1;
    }
    if (isOption) {
      argv[i] = args[i];
    } else {
      expectPath = 0;
      if (!resolveRexxSandboxPath(args[i], resolvedArgs[i],
                                  sizeof(resolvedArgs[i]))) {
        return 20;
      }
      argv[i] = resolvedArgs[i];
    }
  }
  if (expectPath) {
    return 20;
  }
  argv[argCount] = NULL;

  if (redirectPath != NULL && strcasecmp(redirectPath, "nil:") != 0) {
    if (!resolveRexxSandboxPath(redirectPath, redRes, sizeof(redRes))) {
      return 20;
    }
    hasRedir = 1;
  }

  pid = fork();
  if (pid < 0) {
    return 20;
  }
  if (pid == 0) {
    int fd, inFd, outFd;
    long maxFd = sysconf(_SC_OPEN_MAX);
    if (maxFd < 256 || maxFd > 4096) {
      maxFd = 1024;
    }
    inFd = open("/dev/null", O_RDONLY);
    if (inFd >= 0) {
      (void)dup2(inFd, STDIN_FILENO);
      if (inFd > STDERR_FILENO) close(inFd);
    }
    outFd = hasRedir ? open(redRes, O_WRONLY | O_CREAT | O_TRUNC, 0644)
                     : open("/dev/null", O_WRONLY);
    if (outFd < 0) {
      _exit(126);
    }
    (void)dup2(outFd, STDOUT_FILENO);
    (void)dup2(outFd, STDERR_FILENO);
    if (outFd > STDERR_FILENO) close(outFd);
    for (fd = 3; fd < (int)maxFd; fd++) {
      close(fd);
    }
    {
      sigset_t empty;
      sigemptyset(&empty);
      sigprocmask(SIG_SETMASK, &empty, NULL);
    }
    signal(SIGINT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    signal(SIGHUP, SIG_DFL);
    signal(SIGPIPE, SIG_DFL);
    execvp(prog, argv);
    _exit(127);
  }
  if (waitpid(pid, &status, 0) < 0) {
    return 20;
  }
  if (WIFEXITED(status)) {
    int code = WEXITSTATUS(status);
    return (code == 0) ? 0 : (code == 127 ? 20 : 10);
  }
  return 20;
}

static APIRET APIENTRY nikomCommandSubcom(PRXSTRING command, PUSHORT flags,
                                          PRXSTRING retstr) {
  char *cmdBuf;
  char *rawTokens[MAX_CMD_ARGS];
  char *args[MAX_CMD_ARGS];
  int rawCount, argCount = 0;
  int i;
  const char *redirectPath = NULL;
  int rc = 0;
  char rcBuf[32];

  cmdBuf = dupRxString(command);
  if (cmdBuf == NULL) {
    *flags = RXSUBCOM_FAILURE;
    setRxCStr(retstr, "20");
    return RXSUBCOM_OK;
  }

  rawCount = tokenizeCommand(cmdBuf, rawTokens, MAX_CMD_ARGS);
  for (i = 0; i < rawCount; i++) {
    if (rawTokens[i][0] == '>') {
      if (rawTokens[i][1] != '\0') {
        redirectPath = &rawTokens[i][1];
      } else if (i + 1 < rawCount) {
        redirectPath = rawTokens[++i];
      }
    } else {
      args[argCount++] = rawTokens[i];
    }
  }

  if (argCount == 0) {
    free(cmdBuf);
    *flags = RXSUBCOM_OK;
    setRxCStr(retstr, "0");
    return RXSUBCOM_OK;
  }

  if (strcasecmp(args[0], "delete") == 0) {
    FILE *out = openRedirectOut(redirectPath);
    if (redirectPath != NULL && strcasecmp(redirectPath, "nil:") != 0 &&
        out == NULL) {
      rc = 10;
    } else {
      rc = runAmigaDelete(args, argCount, out, NULL, NULL);
    }
    if (out != NULL) {
      fclose(out);
    }
  } else if (strcasecmp(args[0], "makedir") == 0) {
    for (i = 1; i < argCount; i++) {
      char resolved[1024];
      if (!resolveRexxSandboxPath(args[i], resolved, sizeof(resolved)) ||
          (mkdir(resolved, 0755) != 0 && errno != EEXIST)) {
        rc = 10;
      }
    }
  } else if (strcasecmp(args[0], "copy") == 0) {
    char srcRes[1024], dstRes[1024];
    if (argCount < 3 ||
        !resolveRexxSandboxPath(args[1], srcRes, sizeof(srcRes)) ||
        !resolveRexxSandboxPath(args[2], dstRes, sizeof(dstRes)) ||
        copyFilePath(srcRes, dstRes) != 0) {
      rc = 10;
    }
  } else if (strcasecmp(args[0], "rename") == 0 ||
             strcasecmp(args[0], "move") == 0) {
    char srcRes[1024], dstRes[1024];
    if (argCount < 3 ||
        !resolveRexxSandboxPath(args[1], srcRes, sizeof(srcRes)) ||
        !resolveRexxSandboxPath(args[2], dstRes, sizeof(dstRes)) ||
        moveFilePath(srcRes, dstRes) != 0) {
      rc = 10;
    }
  } else if (strcasecmp(args[0], "list") == 0) {
    const char *dirArg = NULL;
    char dirRes[1024];
    DIR *dir;
    FILE *out = NULL;
    for (i = 1; i < argCount; i++) {
      if (strcasecmp(args[i], "NOHEAD") == 0 ||
          strcasecmp(args[i], "QUICK") == 0 ||
          strcasecmp(args[i], "FILES") == 0) {
        continue;
      }
      if (dirArg == NULL) {
        dirArg = args[i];
      }
    }
    if (redirectPath != NULL && strcasecmp(redirectPath, "nil:") != 0) {
      out = openRedirectOut(redirectPath);
      if (out == NULL) {
        rc = 10;
      }
    }
    if (rc == 0 && dirArg != NULL &&
        resolveRexxSandboxPath(dirArg, dirRes, sizeof(dirRes)) &&
        (dir = opendir(dirRes)) != NULL) {
      struct dirent *ent;
      while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
          continue;
        }
        if (out != NULL) {
          struct stat st;
          char full[1024];
          long sz = 0;
          if (snprintf(full, sizeof(full), "%s/%s", dirRes, ent->d_name) < (int)sizeof(full) &&
              stat(full, &st) == 0) {
            sz = (long)st.st_size;
          }
          fprintf(out, "%-24s %8ld\n", ent->d_name, sz);
        }
      }
      closedir(dir);
    } else {
      rc = 10;
    }
    if (out != NULL) {
      fclose(out);
    }
  } else if (strcasecmp(args[0], "info") == 0) {
    FILE *out = openRedirectOut(redirectPath);
    if (redirectPath != NULL && strcasecmp(redirectPath, "nil:") != 0 &&
        out == NULL) {
      rc = 10;
    } else if (out != NULL) {
      fprintf(out, "Mounted disks:\n");
      fprintf(out, "%-8s %6s %7s %7s %4s %4s  %-10s %s\n",
              "Unit", "Size", "Used", "Free", "Full", "Errs", "Status", "Name");
      writeDiskInfoRow(out, "NIKOM:", "NiKom:", "NiKom");
      writeDiskInfoRow(out, "T:", "T:", "T");
      fclose(out);
    }
  } else if (strcasecmp(args[0], "avail") == 0) {
    FILE *out = openRedirectOut(redirectPath);
    if (redirectPath != NULL && strcasecmp(redirectPath, "nil:") != 0 &&
        out == NULL) {
      rc = 10;
    } else if (out != NULL) {
      unsigned long long total = 0, avail = 0, used = 0;
      if (readHostMemory(&total, &avail) && total >= avail) {
        used = total - avail;
      }
      fprintf(out, "Type      Available       In-Use      Maximum      Largest\n");
      fprintf(out, "chip   %12llu %12llu %12llu %12llu\n", 0ULL, 0ULL, 0ULL, 0ULL);
      fprintf(out, "fast   %12llu %12llu %12llu %12llu\n", avail, used, total, avail);
      fprintf(out, "total  %12llu %12llu %12llu %12llu\n", avail, used, total, avail);
      fclose(out);
    }
  } else if (strcasecmp(args[0], "lha") == 0) {
    rc = runSafeExternalTool("lha", args, argCount, redirectPath);
  } else if (strcasecmp(args[0], "unzip") == 0) {
    rc = runSafeExternalTool("unzip", args, argCount, redirectPath);
  } else {
    rc = 20;
  }

  free(cmdBuf);
  sprintf(rcBuf, "%d", rc);
  setRxCStr(retstr, rcBuf);
  *flags = (rc >= 20) ? RXSUBCOM_FAILURE :
           (rc != 0)  ? RXSUBCOM_ERROR : RXSUBCOM_OK;
  return RXSUBCOM_OK;
}

static int isRexxIdentChar(int ch) {
  return isalnum((unsigned char)ch) || ch == '_' || ch == '.' ||
         ch == '!' || ch == '?' || ch == '@' || ch == '#' || ch == '$';
}

/*
 * Prepend Regina ARexx compatibility options and rewrite Amiga ARexx
 * "CALL Func(a, b)" syntax to standard REXX "CALL Func a, b " outside
 * string literals and nested comments.
 */
static char *preprocessArexxSource(const char *src, size_t srcLen, size_t *outLen) {
  static const char prefix[] = "/* NiKom */ options arexx_bifs arexx_semantics;\n";
  size_t prefixLen = sizeof(prefix) - 1;
  char *out;
  size_t i, len;
  int commentDepth = 0;
  char quote = 0;

  len = prefixLen + srcLen;
  out = (char *)malloc(len + 1);
  if (out == NULL) {
    return NULL;
  }
  memcpy(out, prefix, prefixLen);
  memcpy(out + prefixLen, src, srcLen);
  out[len] = '\0';

  for (i = prefixLen; i < len; i++) {
    char c = out[i];
    if (commentDepth > 0) {
      if (c == '/' && i + 1 < len && out[i + 1] == '*') {
        commentDepth++;
        i++;
      } else if (c == '*' && i + 1 < len && out[i + 1] == '/') {
        commentDepth--;
        i++;
      }
      continue;
    }
    if (quote != 0) {
      if (c == quote) {
        if (i + 1 < len && out[i + 1] == quote) {
          i++;
        } else {
          quote = 0;
        }
      }
      continue;
    }
    if (c == '/' && i + 1 < len && out[i + 1] == '*') {
      commentDepth = 1;
      i++;
      continue;
    }
    if (c == '\'' || c == '"') {
      quote = c;
      continue;
    }
    if ((c == 'a' || c == 'A') && i + 7 < len &&
        (i == prefixLen || !isRexxIdentChar((unsigned char)out[i - 1])) &&
        strncasecmp(&out[i], "address", 7) == 0 &&
        (out[i + 7] == ' ' || out[i + 7] == '\t')) {
      size_t p = i + 7;
      while (p < len && (out[p] == ' ' || out[p] == '\t')) {
        p++;
      }
      if (p < len && (out[p] == '\'' || out[p] == '"')) {
        char q = out[p];
        if (p + 8 < len && strncasecmp(&out[p + 1], "command", 7) == 0 &&
            out[p + 8] == q) {
          memcpy(&out[p + 1], "NIK_CMD", 7);
        }
      } else if (p + 7 <= len && strncasecmp(&out[p], "command", 7) == 0 &&
                 (p + 7 == len || !isRexxIdentChar((unsigned char)out[p + 7]))) {
        memcpy(&out[p], "NIK_CMD", 7);
      }
    }
    if ((c == 'c' || c == 'C') && i + 4 < len &&
        (i == prefixLen || !isRexxIdentChar((unsigned char)out[i - 1])) &&
        strncasecmp(&out[i], "call", 4) == 0 &&
        (out[i + 4] == ' ' || out[i + 4] == '\t')) {
      size_t p = i + 4;
      size_t identStart;
      while (p < len && (out[p] == ' ' || out[p] == '\t')) {
        p++;
      }
      identStart = p;
      while (p < len && isRexxIdentChar((unsigned char)out[p])) {
        p++;
      }
      if (p > identStart && p < len && out[p] == '(') {
        size_t openPos = p;
        int parenDepth = 1;
        int innerComment = 0;
        char innerQuote = 0;
        size_t q;
        for (q = openPos + 1; q < len && parenDepth > 0; q++) {
          char ch = out[q];
          if (innerComment > 0) {
            if (ch == '/' && q + 1 < len && out[q + 1] == '*') {
              innerComment++;
              q++;
            } else if (ch == '*' && q + 1 < len && out[q + 1] == '/') {
              innerComment--;
              q++;
            }
            continue;
          }
          if (innerQuote != 0) {
            if (ch == innerQuote) {
              if (q + 1 < len && out[q + 1] == innerQuote) {
                q++;
              } else {
                innerQuote = 0;
              }
            }
            continue;
          }
          if (ch == '/' && q + 1 < len && out[q + 1] == '*') {
            innerComment = 1;
            q++;
          } else if (ch == '\'' || ch == '"') {
            innerQuote = ch;
          } else if (ch == '(') {
            parenDepth++;
          } else if (ch == ')') {
            parenDepth--;
            if (parenDepth == 0) {
              out[openPos] = ' ';
              out[q] = ' ';
            }
          }
        }
      }
    }
  }

  *outLen = len;
  return out;
}

static int g_anyRexxStarted = 0;

int PlatformRexxInit(void) {
  int i;

  if (g_rexxInitialized) {
    return 1;
  }

  pthread_mutex_lock(&g_rexxInitMutex);
  if (!g_haveSavedSigs) {
    sigaction(SIGINT, NULL, &g_savedSigInt);
    sigaction(SIGTERM, NULL, &g_savedSigTerm);
    sigaction(SIGHUP, NULL, &g_savedSigHup);
    sigaction(SIGPIPE, NULL, &g_savedSigPipe);
    g_haveSavedSigs = 1;
  }

  RexxRegisterSubcomExe("NIKOMNODE", nikomNodeSubcom, NULL);
  RexxRegisterSubcomExe("NIK_CMD", nikomCommandSubcom, NULL);
  RexxRegisterExitExe("NIKOMSIO", rexxSioExit, NULL);

  RexxRegisterFunctionExe("OPEN", rexxBifOpen);
  RexxRegisterFunctionExe("CLOSE", rexxBifClose);
  RexxRegisterFunctionExe("READLN", rexxBifReadLn);
  RexxRegisterFunctionExe("WRITELN", rexxBifWriteLn);
  RexxRegisterFunctionExe("READCH", rexxBifReadCh);
  RexxRegisterFunctionExe("WRITECH", rexxBifWriteCh);
  RexxRegisterFunctionExe("EOF", rexxBifEof);
  RexxRegisterFunctionExe("SEEK", rexxBifSeek);
  RexxRegisterFunctionExe("EXISTS", rexxBifExists);
  RexxRegisterFunctionExe("DELETE", rexxBifDelete);
  RexxRegisterFunctionExe("RENAME", rexxBifRename);
  RexxRegisterFunctionExe("MAKEDIR", rexxBifMakeDir);
  RexxRegisterFunctionExe("ADDLIB", rexxBifAddLib);
  RexxRegisterFunctionExe("SHOW", rexxBifShow);
  RexxRegisterFunctionExe("MATRIX2NIKOM", rexxMatrix2NiKom);

  for (i = 0; g_serverRexxFuncs[i] != NULL; i++) {
    RexxRegisterFunctionExe(g_serverRexxFuncs[i], nikomServerFunc);
  }

  /* Regina installs its own SIGINT/SIGTERM/SIGHUP handlers per-thread;
     restore the daemon's signal handlers so shutdown still works. */
  restoreHostSignalsLocked();
  pthread_mutex_unlock(&g_rexxInitMutex);

  g_anyRexxStarted = 1;
  g_rexxInitialized = 1;
  return 1;
}


void PlatformRexxThreadCleanup(void) {
  if (g_rexxInitialized) {
    closeRexxFilesAtDepth(g_rexxDepth);
    g_rexxInitialized = 0;
  }
}

void PlatformRexxShutdown(void) {
  if (g_anyRexxStarted) {
    ReginaCleanup();
    g_anyRexxStarted = 0;
  }
}

static FILE *tryOpenRexxPath(const char *path, char *resolvedOut, size_t resolvedSize) {
  FILE *fp = fopen(path, "rb");
  if (fp != NULL) {
    size_t n = strlen(path);
    if (n >= resolvedSize) n = resolvedSize - 1;
    memcpy(resolvedOut, path, n);
    resolvedOut[n] = '\0';
  }
  return fp;
}

static FILE *openRexxScriptFile(const char *amigaPath, int cliMode,
                                char *resolvedOut, size_t resolvedSize) {
  char base[1024];
  char cand[1100];
  FILE *fp;

  if (!NiKomResolvePath(amigaPath, base, sizeof(base)) ||
      (!cliMode && !isPathWithinSandbox(base))) {
    return NULL;
  }
  if ((fp = tryOpenRexxPath(base, resolvedOut, resolvedSize)) != NULL) {
    return fp;
  }
  if (snprintf(cand, sizeof(cand), "%s%s", base, cliMode ? ".rexx" : ".nik") < (int)sizeof(cand) &&
      (fp = tryOpenRexxPath(cand, resolvedOut, resolvedSize)) != NULL) {
    return fp;
  }
  if (snprintf(cand, sizeof(cand), "%s%s", base, cliMode ? ".nik" : ".rexx") < (int)sizeof(cand) &&
      (fp = tryOpenRexxPath(cand, resolvedOut, resolvedSize)) != NULL) {
    return fp;
  }
  if (cliMode && strchr(amigaPath, '/') == NULL && strchr(amigaPath, ':') == NULL) {
    char toolPath[1024];
    if (snprintf(toolPath, sizeof(toolPath), "NiKom:RexxTools/%s", amigaPath) < (int)sizeof(toolPath) &&
        NiKomResolvePath(toolPath, base, sizeof(base))) {
      if ((fp = tryOpenRexxPath(base, resolvedOut, resolvedSize)) != NULL) {
        return fp;
      }
      if (snprintf(cand, sizeof(cand), "%s.rexx", base) < (int)sizeof(cand) &&
          (fp = tryOpenRexxPath(cand, resolvedOut, resolvedSize)) != NULL) {
        return fp;
      }
    }
  }
  return NULL;
}

static int runRexxScriptInternal(const char *amigaPath, const char *argStr,
                                 int *outRc, int cliMode, int cliFd) {
  char scriptPath[1024];
  FILE *fp;
  long fsize;
  char *rawBuf;
  char *prepBuf;
  size_t rawLen, prepLen;
  RXSTRING instore[2];
  RXSTRING arg;
  RXSTRING retVal;
  RXSYSEXIT exits[2];
  PRXSYSEXIT exitList = NULL;
  SHORT rc = 0;
  LONG startRes;
  int prevCliMode, prevCliFd;

  if (!g_rexxInitialized) {
    PlatformRexxInit();
  }
  fp = openRexxScriptFile(amigaPath, cliMode, scriptPath, sizeof(scriptPath));
  if (fp == NULL) {
    if (outRc != NULL) *outRc = 20;
    return -1;
  }

  if (fseek(fp, 0L, SEEK_END) != 0 || (fsize = ftell(fp)) < 0 ||
      fseek(fp, 0L, SEEK_SET) != 0) {
    fclose(fp);
    if (outRc != NULL) *outRc = 20;
    return -1;
  }

  rawBuf = (char *)malloc((size_t)fsize + 1);
  if (rawBuf == NULL) {
    fclose(fp);
    if (outRc != NULL) *outRc = 20;
    return -1;
  }
  rawLen = fread(rawBuf, 1, (size_t)fsize, fp);
  fclose(fp);
  rawBuf[rawLen] = '\0';

  prepBuf = preprocessArexxSource(rawBuf, rawLen, &prepLen);
  free(rawBuf);
  if (prepBuf == NULL) {
    if (outRc != NULL) *outRc = 20;
    return -1;
  }

  MAKERXSTRING(instore[0], prepBuf, (ULONG)prepLen);
  MAKERXSTRING(instore[1], NULL, 0);

  if (argStr != NULL) {
    MAKERXSTRING(arg, (char *)argStr, (ULONG)strlen(argStr));
  } else {
    MAKERXSTRING(arg, "", 0);
  }
  MAKERXSTRING(retVal, NULL, 0);

  prevCliMode = g_rexxCliMode;
  prevCliFd = g_rexxCliFd;
  g_rexxCliMode = cliMode;
  g_rexxCliFd = cliFd;
  if (cliMode) {
    exits[0].sysexit_name = "NIKOMSIO";
    exits[0].sysexit_code = RXSIO;
    exits[1].sysexit_name = NULL;
    exits[1].sysexit_code = RXENDLST;
    exitList = exits;
  }

  g_rexxDepth++;
  startRes = RexxStart(1, &arg, scriptPath, instore,
                       cliMode ? "NIK_CMD" : "NIKOMNODE",
                       RXCOMMAND, exitList, &rc, &retVal);
  closeRexxFilesAtDepth(g_rexxDepth);
  g_rexxDepth--;

  g_rexxCliMode = prevCliMode;
  g_rexxCliFd = prevCliFd;

  pthread_mutex_lock(&g_rexxInitMutex);
  restoreHostSignalsLocked();
  pthread_mutex_unlock(&g_rexxInitMutex);

  free(prepBuf);
  if (instore[1].strptr != NULL) {
    RexxFreeMemory(instore[1].strptr);
  }
  if (retVal.strptr != NULL) {
    RexxFreeMemory(retVal.strptr);
  }

  if (outRc != NULL) {
    *outRc = (int)rc;
  }
  return (int)startRes;
}

int PlatformRexxRunScript(const char *amigaPath, const char *argStr, int *outRc) {
  return runRexxScriptInternal(amigaPath, argStr, outRc, 0, -1);
}

int PlatformRexxRunScriptCLI(const char *amigaPath, const char *argStr,
                             int *outRc, int ioFd) {
  return runRexxScriptInternal(amigaPath, argStr, outRc, 1, ioFd);
}

#endif /* NIKOM_HAVE_REGINA */
