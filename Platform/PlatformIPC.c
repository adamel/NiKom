#include "PlatformIPC.h"

#ifndef NIKOM_AMIGA

#include <pthread.h>
#include <stdlib.h>

struct PlatformIPCEntry {
  struct NiKMess *msg;
  int replied;
  pthread_cond_t doneCond;
  struct PlatformIPCEntry *next;
};

static pthread_mutex_t g_queueMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_queueCond = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t g_forbidMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_nodesMutex = PTHREAD_MUTEX_INITIALIZER;
static int *g_nodeStates[MAXNOD];

static struct PlatformIPCEntry *g_head = NULL;
static struct PlatformIPCEntry *g_tail = NULL;
static int g_shutdown = 0;

int PlatformIPCInit(void) {
  pthread_mutex_lock(&g_queueMutex);
  g_head = NULL;
  g_tail = NULL;
  g_shutdown = 0;
  pthread_mutex_unlock(&g_queueMutex);
  return 1;
}

void PlatformIPCShutdown(void) {
  struct PlatformIPCEntry *cur;

  pthread_mutex_lock(&g_queueMutex);
  g_shutdown = 1;
  cur = g_head;
  while (cur != NULL) {
    cur->replied = 1;
    pthread_cond_signal(&cur->doneCond);
    cur = cur->next;
  }
  g_head = NULL;
  g_tail = NULL;
  pthread_cond_broadcast(&g_queueCond);
  pthread_mutex_unlock(&g_queueMutex);
}

int PlatformIPCPostAndWait(struct NiKMess *msg) {
  struct PlatformIPCEntry entry;

  if (msg == NULL) {
    return 0;
  }
  entry.msg = msg;
  entry.replied = 0;
  entry.next = NULL;
  pthread_cond_init(&entry.doneCond, NULL);
  msg->stdmess.mn_ReplyPort = (struct MsgPort *)&entry;

  pthread_mutex_lock(&g_queueMutex);
  if (g_shutdown) {
    pthread_mutex_unlock(&g_queueMutex);
    pthread_cond_destroy(&entry.doneCond);
    return 0;
  }
  if (g_tail != NULL) {
    g_tail->next = &entry;
  } else {
    g_head = &entry;
  }
  g_tail = &entry;
  pthread_cond_signal(&g_queueCond);

  while (!entry.replied && !g_shutdown) {
    pthread_cond_wait(&entry.doneCond, &g_queueMutex);
  }
  pthread_mutex_unlock(&g_queueMutex);

  pthread_cond_destroy(&entry.doneCond);
  msg->stdmess.mn_ReplyPort = NULL;
  return entry.replied;
}

int PlatformIPCGetNext(struct NiKMess **outMsg) {
  struct PlatformIPCEntry *entry;

  if (outMsg == NULL) {
    return 0;
  }
  pthread_mutex_lock(&g_queueMutex);
  while (g_head == NULL && !g_shutdown) {
    pthread_cond_wait(&g_queueCond, &g_queueMutex);
  }
  if (g_head == NULL) {
    pthread_mutex_unlock(&g_queueMutex);
    *outMsg = NULL;
    return 0;
  }
  entry = g_head;
  g_head = entry->next;
  if (g_head == NULL) {
    g_tail = NULL;
  }
  entry->next = NULL;
  pthread_mutex_unlock(&g_queueMutex);

  *outMsg = entry->msg;
  return 1;
}

void PlatformIPCReply(struct NiKMess *msg) {
  struct PlatformIPCEntry *entry;

  if (msg == NULL) {
    return;
  }
  pthread_mutex_lock(&g_queueMutex);
  entry = (struct PlatformIPCEntry *)msg->stdmess.mn_ReplyPort;
  if (entry != NULL) {
    entry->replied = 1;
    pthread_cond_signal(&entry->doneCond);
  }
  pthread_mutex_unlock(&g_queueMutex);
}

void PlatformIPCRegisterNode(int nodeId, int *nodestatePtr) {
  if (nodeId < 0 || nodeId >= MAXNOD) {
    return;
  }
  pthread_mutex_lock(&g_nodesMutex);
  g_nodeStates[nodeId] = nodestatePtr;
  pthread_mutex_unlock(&g_nodesMutex);
}

void PlatformIPCUnregisterNode(int nodeId) {
  if (nodeId < 0 || nodeId >= MAXNOD) {
    return;
  }
  pthread_mutex_lock(&g_nodesMutex);
  g_nodeStates[nodeId] = NULL;
  pthread_mutex_unlock(&g_nodesMutex);
}

int PlatformIPCSetNodeState(int nodeId, int state) {
  int ok = 0;
  if (nodeId < 0 || nodeId >= MAXNOD) {
    return 0;
  }
  pthread_mutex_lock(&g_nodesMutex);
  if (g_nodeStates[nodeId] != NULL) {
    *g_nodeStates[nodeId] = state;
    ok = 1;
  }
  pthread_mutex_unlock(&g_nodesMutex);
  return ok;
}

void NiKForbid(void) {
  pthread_mutex_lock(&g_forbidMutex);
}

void NiKPermit(void) {
  pthread_mutex_unlock(&g_forbidMutex);
}

#endif /* !NIKOM_AMIGA */
