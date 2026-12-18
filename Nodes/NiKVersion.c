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

void DisplayVersionInfo(void) {
  SendString("\n\n\rNiKom " NIKRELEASE
             " © Niklas Lindholm & contributors 1990-2023\r\n");
  SendString("  KOM node      built " __DATE__ " " __TIME__ "\r\n");
  SendString("  Server        built %s\r\n",Servermem->serverBuildTime);
  SendString("  nikom.library built %s\r\n", GetBuildTime());
}
