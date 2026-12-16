#ifndef NIKOM_PLATFORM_EXEC_H
#define NIKOM_PLATFORM_EXEC_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <exec/memory.h>
#include <proto/exec.h>

#else /* !NIKOM_AMIGA */

#define MEMF_ANY    0x00000000UL
#define MEMF_PUBLIC 0x00000001UL
#define MEMF_CHIP   0x00000002UL
#define MEMF_FAST   0x00000004UL
#define MEMF_CLEAR  0x00010000UL

void *AllocMem(uint32_t byteSize, uint32_t requirements);
void FreeMem(void *memoryBlock, uint32_t byteSize);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_EXEC_H */
