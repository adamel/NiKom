#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <stdio.h>
#include "NiKomStr.h"
#include "Stack.h"
#include "Fifo.h"

/*
 * Minimal stubs for non-Amiga node builds.
 */

/* Legacy UUCP modem callout (Amiga-only) */
void douucico(void) {}

/* NiKomLib version stub */
char *GetBuildTime(void) { return __DATE__ " " __TIME__; }

#endif /* !NIKOM_AMIGA */
