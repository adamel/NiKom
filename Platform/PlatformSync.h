#ifndef NIKOM_PLATFORM_SYNC_H
#define NIKOM_PLATFORM_SYNC_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <exec/semaphores.h>
#include <proto/exec.h>

#else /* !NIKOM_AMIGA */

#include "NiKomStr.h"

void InitSemaphore(struct SignalSemaphore *sigSem);
void ObtainSemaphore(struct SignalSemaphore *sigSem);
void ObtainSemaphoreShared(struct SignalSemaphore *sigSem);
void ReleaseSemaphore(struct SignalSemaphore *sigSem);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_SYNC_H */
