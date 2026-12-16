#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <dos/dos.h>
#include <proto/dos.h>
#else
#include <sys/statvfs.h>
#include "PlatformDOS.h"
#endif

#include "DiskUtils.h"
#include "Logging.h"

int HasPartitionEnoughFreeSpace(char *path, int neededBytes) {
#ifdef NIKOM_AMIGA
  struct InfoData __aligned id;
  BPTR lock;
  int neededBlocks, freeBlocks;

  if(!(lock = Lock(path, ACCESS_READ))) {
    LogEvent(SYSTEM_LOG, ERROR, "Can't get a file system lock for %s", path);
    return 0;
  }
  if(!Info(lock, &id)) {
    LogEvent(SYSTEM_LOG, ERROR, "Error calling dos/Info() for %s", path);
    UnLock(lock);
    return 0;
  }
  UnLock(lock);

  neededBlocks = neededBytes / id.id_BytesPerBlock + 1;
  freeBlocks = id.id_NumBlocks - id.id_NumBlocksUsed;

  return freeBlocks >= neededBlocks;
#else
  char resolved[1024];
  struct statvfs st;
  unsigned long blockSize;
  unsigned long neededBlocks;

  if(!NiKomResolvePath(path, resolved, sizeof(resolved))) {
    LogEvent(SYSTEM_LOG, ERROR, "Can't resolve path %s", path);
    return 0;
  }
  if(statvfs(resolved, &st) != 0) {
    LogEvent(SYSTEM_LOG, ERROR, "Error calling statvfs() for %s", resolved);
    return 0;
  }

  blockSize = st.f_frsize ? (unsigned long)st.f_frsize : (unsigned long)st.f_bsize;
  if(blockSize == 0) {
    return 0;
  }
  neededBlocks = (unsigned long)neededBytes / blockSize + 1;
  return (unsigned long)st.f_bavail >= neededBlocks;
#endif
}
