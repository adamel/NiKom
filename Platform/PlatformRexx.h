#ifndef NIKOM_PLATFORM_REXX_H
#define NIKOM_PLATFORM_REXX_H

#if defined(NIKOM_AMIGA) || defined(__SASC) || defined(AMIGA) || defined(__AMIGA__)

#include <rexx/storage.h>
#include <proto/rexxsyslib.h>

#else /* !NIKOM_AMIGA */

#include <stddef.h>
#include <stdint.h>

#define RXCOMM      0x01000000L
#define RXFUNC      0x02000000L
#define RXFF_RESULT (1L << 17)

struct RexxMsg {
  intptr_t rm_Action;
  intptr_t rm_Result1;
  intptr_t rm_Result2;
  char *rm_Args[16];
};

char *CreateArgstring(const char *string, size_t length);
void DeleteArgstring(char *argstring);

int PlatformRexxInit(void);
void PlatformRexxThreadCleanup(void);
void PlatformRexxShutdown(void);
void PlatformRexxShutdown(void);
int PlatformRexxRunScript(const char *amigaPath, const char *argStr, int *outRc);
int PlatformRexxRunScriptCLI(const char *amigaPath, const char *argStr,
                             int *outRc, int ioFd);
int PlatformRexxTryRunDelete(const char *cmd, char **outBuf, size_t *outLen);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_REXX_H */
