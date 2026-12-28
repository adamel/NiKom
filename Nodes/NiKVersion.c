#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <dos/dos.h>
#include <exec/types.h>
#else
#include "PlatformExec.h"
#include "PlatformSync.h"
#include "PlatformDOS.h"
#include "NiKomList.h"
#include "PlatformString.h"
#endif
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "NiKomFuncs.h"
#include "NiKomLib.h"
#include "NiKomStr.h"
#include "VersionStrings.h"
#include "Terminal.h"
#include "NiKVersion.h"

extern NIKOM_TLS char outbuffer[];
extern struct System *Servermem;

#ifdef NIKOM_AMIGA
char dosversion[]="\0$VER: NiKomCon/Ser " NIKRELEASE " " __AMIGADATE__;
#elif !defined(NIKOM_DAEMON_EMBEDDED)
char dosversion[]="\0$VER: NiKomCon/Ser " NIKRELEASE " " __DATE__;
#endif

#if defined(NIKOM_AMIGA)
#define NIKOM_PLATFORM_SUFFIX ""
#elif defined(__linux__)
#define NIKOM_PLATFORM_SUFFIX " (Linux)"
#elif defined(__APPLE__)
#define NIKOM_PLATFORM_SUFFIX " (macOS)"
#else
#define NIKOM_PLATFORM_SUFFIX " (POSIX)"
#endif

void DisplayVersionInfo(void) {
#ifdef NIKOM_GIT_HASH
  const char *gitSuffix = (NIKOM_GIT_HASH[0] != '\0' && strstr(NIKRELEASE, "dev") != NULL)
    ? "+" NIKOM_GIT_HASH
    : "";
#else
  const char *gitSuffix = "";
#endif
  SendString("\n\n\rNiKom " NIKRELEASE "%s" NIKOM_PLATFORM_SUFFIX
             " © Niklas Lindholm & contributors 1990-2026\r\n", gitSuffix);
  SendString("  KOM node      built " __DATE__ " " __TIME__ "\r\n");
  SendString("  Server        built %s\r\n",Servermem->serverBuildTime);
  SendString("  nikom.library built %s\r\n", GetBuildTime());
}
