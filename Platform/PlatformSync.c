#include "PlatformSync.h"

#ifndef NIKOM_AMIGA

#include <pthread.h>
#include <stdlib.h>

struct PlatformSemaphore {
  pthread_mutex_t mutex;
  pthread_cond_t cond;
  int hasOwner;
  pthread_t owner;
  unsigned int nestCount;
};

static pthread_mutex_t g_initMutex = PTHREAD_MUTEX_INITIALIZER;

static struct PlatformSemaphore *createPlatformSemaphore(void) {
  struct PlatformSemaphore *ps;

  ps = (struct PlatformSemaphore *)calloc(1, sizeof(*ps));
  if (ps == NULL) {
    return NULL;
  }
  if (pthread_mutex_init(&ps->mutex, NULL) != 0) {
    free(ps);
    return NULL;
  }
  if (pthread_cond_init(&ps->cond, NULL) != 0) {
    pthread_mutex_destroy(&ps->mutex);
    free(ps);
    return NULL;
  }
  return ps;
}

static struct PlatformSemaphore *ensureSemaphore(struct SignalSemaphore *sigSem) {
  struct PlatformSemaphore *ps;

  if (sigSem == NULL) {
    return NULL;
  }
#if defined(__GNUC__) || defined(__clang__)
  ps = (struct PlatformSemaphore *)__atomic_load_n(&sigSem->rwlock, __ATOMIC_ACQUIRE);
  if (ps != NULL) {
    return ps;
  }
#endif
  pthread_mutex_lock(&g_initMutex);
  ps = (struct PlatformSemaphore *)sigSem->rwlock;
  if (ps == NULL) {
    ps = createPlatformSemaphore();
    if (ps != NULL) {
#if defined(__GNUC__) || defined(__clang__)
      __atomic_store_n(&sigSem->rwlock, ps, __ATOMIC_RELEASE);
#else
      sigSem->rwlock = ps;
#endif
    }
  }
  pthread_mutex_unlock(&g_initMutex);
  return ps;
}

void InitSemaphore(struct SignalSemaphore *sigSem) {
  if (sigSem == NULL) {
    return;
  }
  sigSem->rwlock = NULL;
  (void)ensureSemaphore(sigSem);
}

void ObtainSemaphore(struct SignalSemaphore *sigSem) {
  struct PlatformSemaphore *ps = ensureSemaphore(sigSem);
  pthread_t self;

  if (ps == NULL) {
    return;
  }
  self = pthread_self();
  pthread_mutex_lock(&ps->mutex);
  if (ps->hasOwner && pthread_equal(ps->owner, self)) {
    ps->nestCount++;
    pthread_mutex_unlock(&ps->mutex);
    return;
  }
  while (ps->hasOwner) {
    pthread_cond_wait(&ps->cond, &ps->mutex);
  }
  ps->hasOwner = 1;
  ps->owner = self;
  ps->nestCount = 1;
  pthread_mutex_unlock(&ps->mutex);
}

void ReleaseSemaphore(struct SignalSemaphore *sigSem) {
  struct PlatformSemaphore *ps;
  pthread_t self;

  if (sigSem == NULL) {
    return;
  }
#if defined(__GNUC__) || defined(__clang__)
  ps = (struct PlatformSemaphore *)__atomic_load_n(&sigSem->rwlock, __ATOMIC_ACQUIRE);
#else
  ps = (struct PlatformSemaphore *)sigSem->rwlock;
#endif
  if (ps == NULL) {
    return;
  }

  self = pthread_self();
  pthread_mutex_lock(&ps->mutex);
  if (ps->hasOwner && pthread_equal(ps->owner, self)) {
    ps->nestCount--;
    if (ps->nestCount == 0) {
      ps->hasOwner = 0;
      pthread_cond_broadcast(&ps->cond);
    }
  }
  pthread_mutex_unlock(&ps->mutex);
}

void DestroySemaphore(struct SignalSemaphore *sigSem) {
  struct PlatformSemaphore *ps;

  if (sigSem == NULL) {
    return;
  }
  pthread_mutex_lock(&g_initMutex);
  ps = (struct PlatformSemaphore *)sigSem->rwlock;
  sigSem->rwlock = NULL;
  pthread_mutex_unlock(&g_initMutex);
  if (ps != NULL) {
    pthread_cond_destroy(&ps->cond);
    pthread_mutex_destroy(&ps->mutex);
    free(ps);
  }
}

#endif /* !NIKOM_AMIGA */
