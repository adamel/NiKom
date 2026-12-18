#include "PlatformSync.h"

#ifndef NIKOM_AMIGA

#include <pthread.h>
#include <stdlib.h>

static pthread_mutex_t g_initMutex = PTHREAD_MUTEX_INITIALIZER;

static pthread_rwlock_t *ensureRwlock(struct SignalSemaphore *sigSem) {
  pthread_rwlock_t *rw;

  if (sigSem == NULL) {
    return NULL;
  }
  rw = (pthread_rwlock_t *)sigSem->rwlock;
  if (rw != NULL) {
    return rw;
  }
  pthread_mutex_lock(&g_initMutex);
  rw = (pthread_rwlock_t *)sigSem->rwlock;
  if (rw == NULL) {
    rw = (pthread_rwlock_t *)malloc(sizeof(*rw));
    if (rw != NULL) {
      if (pthread_rwlock_init(rw, NULL) == 0) {
        sigSem->rwlock = rw;
      } else {
        free(rw);
        rw = NULL;
      }
    }
  }
  pthread_mutex_unlock(&g_initMutex);
  return rw;
}

void InitSemaphore(struct SignalSemaphore *sigSem) {
  if (sigSem == NULL) {
    return;
  }
  sigSem->rwlock = NULL;
  (void)ensureRwlock(sigSem);
}

void ObtainSemaphore(struct SignalSemaphore *sigSem) {
  pthread_rwlock_t *rw = ensureRwlock(sigSem);
  if (rw != NULL) {
    pthread_rwlock_wrlock(rw);
  }
}

void ObtainSemaphoreShared(struct SignalSemaphore *sigSem) {
  pthread_rwlock_t *rw = ensureRwlock(sigSem);
  if (rw != NULL) {
    pthread_rwlock_rdlock(rw);
  }
}

void ReleaseSemaphore(struct SignalSemaphore *sigSem) {
  pthread_rwlock_t *rw;
  if (sigSem == NULL) {
    return;
  }
  rw = (pthread_rwlock_t *)sigSem->rwlock;
  if (rw != NULL) {
    pthread_rwlock_unlock(rw);
  }
}

#endif /* !NIKOM_AMIGA */
