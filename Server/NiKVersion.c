#include <stdlib.h>
#include "NiKomStr.h"
#include "VersionStrings.h"

extern struct System *Servermem;

#ifdef NIKOM_AMIGA
char dosversion[]="\0$VER: NiKServer " NIKRELEASE " " __AMIGADATE__;
#else
char dosversion[]="\0$VER: NiKServer " NIKRELEASE " " __DATE__;
#endif

void GetServerversion(void) {
  Servermem->serverBuildTime = __DATE__ " " __TIME__;
}
