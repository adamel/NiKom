#ifndef NIKOM_PLATFORM_DOS_H
#define NIKOM_PLATFORM_DOS_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <dos/dos.h>
#include <dos/dosextens.h>
#include <proto/dos.h>

#else /* !NIKOM_AMIGA */

#include <stddef.h>
#include <stdio.h>
#include <unistd.h>

typedef void *BPTR;

#define DOSFALSE 0
#define DOSTRUE  (-1)

#define MODE_OLDFILE   1005
#define MODE_NEWFILE   1006
#define MODE_READWRITE 1004

#define OFFSET_BEGINNING (-1)
#define OFFSET_CURRENT   0
#define OFFSET_END       1

#define SHARED_LOCK    (-2)
#define ACCESS_READ    (-2)
#define EXCLUSIVE_LOCK (-1)
#define ACCESS_WRITE   (-1)

#define TICKS_PER_SECOND 50

struct DateStamp {
  int32_t ds_Days;
  int32_t ds_Minute;
  int32_t ds_Tick;
};

struct FileInfoBlock {
  int32_t fib_DiskKey;
  int32_t fib_DirEntryType;
  char fib_FileName[108];
  int32_t fib_Protection;
  int32_t fib_EntryType;
  int32_t fib_Size;
  int32_t fib_NumBlocks;
  struct DateStamp fib_Date;
  char fib_Comment[80];
};

void NiKomSetRootDir(const char *dir);
void NiKomSetTmpDir(const char *dir);
int NiKomResolvePath(const char *amigaPath, char *outBuf, size_t outSize);
struct AnchorPath {
  void *ap_Base;
  void *ap_Last;
  int32_t ap_BreakBits;
  int32_t ap_FoundBreak;
  int8_t ap_Flags;
  int8_t ap_Reserved;
  int16_t ap_Strlen;
  struct FileInfoBlock ap_Info;
  uint8_t ap_Buf[1];
};

const char *NiKomGetRootDir(void);
const char *NiKomGetTmpDir(void);
FILE *NiKomFopen(const char *path, const char *mode);
int NiKomAccess(const char *path, int mode);
int NiKomMkdir(const char *path);
int NiKomRemove(const char *path);
int NiKomRename(const char *oldPath, const char *newPath);
#ifndef NIKOM_PLATFORM_DOS_IMPL
# define fopen(p, m) NiKomFopen((p), (m))
# define access(p, m) NiKomAccess((p), (m))
# define remove(p) NiKomRemove(p)
# define rename(o, n) NiKomRename((o), (n))
#endif

BPTR Open(const char *name, int32_t accessMode);
BPTR OpenFromLock(BPTR lock);
int32_t Close(BPTR fh);
int32_t Read(BPTR fh, void *buffer, int32_t length);
int32_t Write(BPTR fh, const void *buffer, int32_t length);
int32_t Seek(BPTR fh, int32_t position, int32_t mode);
char *FGets(BPTR fh, char *buf, uint32_t buflen);
int32_t FPuts(BPTR fh, const char *str);
int32_t FGetC(BPTR fh);
int32_t FPutC(BPTR fh, int32_t ch);
int32_t Flush(BPTR fh);

int32_t DeleteFile(const char *name);
int32_t Rename(const char *oldName, const char *newName);
BPTR CreateDir(const char *name);

BPTR Lock(const char *name, int32_t accessMode);
void UnLock(BPTR lock);
int32_t Examine(BPTR lock, struct FileInfoBlock *fib);
int32_t ExNext(BPTR lock, struct FileInfoBlock *fib);
int32_t AddPart(char *dirname, const char *filename, uint32_t size);
char *FilePart(const char *path);
int32_t MakeLink(const char *name, intptr_t dest, int32_t soft);
int32_t ParsePatternNoCase(const char *pat, char *buf, int32_t buflen);
int32_t MatchPatternNoCase(const char *pat, const char *str);
int32_t MatchFirst(const char *pat, struct AnchorPath *anchor);
void MatchEnd(struct AnchorPath *anchor);

#ifndef GVF_GLOBAL_ONLY
# define GVF_GLOBAL_ONLY 0x100
#endif
int32_t GetVar(const char *name, char *buffer, int32_t size, uint32_t flags);
int32_t SetVar(const char *name, const char *buffer, int32_t size, uint32_t flags);

#define FORMAT_DOS 0

struct DateTime {
  struct DateStamp dat_Stamp;
  uint8_t dat_Format;
  uint8_t dat_Flags;
  char *dat_StrDay;
  char *dat_StrDate;
  char *dat_StrTime;
};

struct DateStamp *DateStamp(struct DateStamp *ds);
int32_t DateToStr(struct DateTime *dt);
void Delay(int32_t ticks);
int32_t IoErr(void);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_DOS_H */
