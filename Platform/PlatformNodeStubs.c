#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <stdio.h>
#include "NiKomStr.h"
#include "Stack.h"
#include "Fifo.h"

/*
 * Minimal stubs for non-Amiga node builds.
 */

/* NiKomLib version stub */
char *GetBuildTime(void) { return __DATE__ " " __TIME__; }

#endif /* !NIKOM_AMIGA */
