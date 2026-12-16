#include "PlatformExec.h"

#ifndef NIKOM_AMIGA

#include <stdlib.h>

void *AllocMem(uint32_t byteSize, uint32_t requirements) {
  if(byteSize == 0) {
    return NULL;
  }
  if(requirements & MEMF_CLEAR) {
    return calloc(1, (size_t)byteSize);
  }
  return malloc((size_t)byteSize);
}

void FreeMem(void *memoryBlock, uint32_t byteSize) {
  (void)byteSize;
  free(memoryBlock);
}

#endif /* !NIKOM_AMIGA */
