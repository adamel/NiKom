#ifndef NIKOM_PLATFORM_IPC_H
#define NIKOM_PLATFORM_IPC_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <exec/ports.h>
#include <proto/exec.h>

#else /* !NIKOM_AMIGA */

#include "NiKomStr.h"

int PlatformIPCInit(void);
void PlatformIPCShutdown(void);
int PlatformIPCPostAndWait(struct NiKMess *msg);
int PlatformIPCGetNext(struct NiKMess **outMsg);
void PlatformIPCReply(struct NiKMess *msg);

void PlatformIPCRegisterNode(int nodeId, int *nodestatePtr);
void PlatformIPCUnregisterNode(int nodeId);
int PlatformIPCSetNodeState(int nodeId, int state);
int PlatformIPCIsNodeActive(int nodeId);

void NiKForbid(void);
void NiKPermit(void);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_IPC_H */
