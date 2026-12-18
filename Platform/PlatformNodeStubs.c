#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include "NiKomLib.h"

/*
 * Minimal stubs for non-Amiga node builds.
 */

/* NiKomLib version stub */
char *GetBuildTime(void) { return __DATE__ " " __TIME__; }

#endif /* !NIKOM_AMIGA */
