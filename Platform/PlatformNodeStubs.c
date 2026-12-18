#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <stdio.h>
#include "NiKomStr.h"
#include "Stack.h"
#include "Fifo.h"

/*
 * Stubs for deferred Phase 5 (ARexx) and Phase 6 (XPR, FIFO, offline
 * grab, FidoNet) node functions on non-Amiga builds.
 */

/* NiKRexx.c (Phase 5) */
void sendrexx(int komnr) { (void)komnr; }
void sendautorexx(int komnr) { (void)komnr; }

/* Fifo.c (Phase 6) */
void ExecFifo(char *command, int cooked) {
  (void)command;
  (void)cooked;
}

/* NiKTransfer.c (Phase 6) */
int download(void) { return 0; }
int upload(void) { return 0; }
int recbinfile(char *dir) { (void)dir; return 0; }
int sendbinfile(void) { return 0; }

/* NiKOffline.c (Phase 6) */
int grabtext(int text, FILE *fpgrab) { (void)text; (void)fpgrab; return 0; }
int grabfidotext(int text, struct Mote *m, FILE *fp) {
  (void)text; (void)m; (void)fp; return 0;
}
int grabbrev(int text, FILE *fpgrab) { (void)text; (void)fpgrab; return 0; }
int grabkom(FILE *fp) { (void)fp; return 0; }
void grab(void) {}

/* NiKUUCico.c */
void douucico(void) {}

/* NiKomLib version stub (not yet in static libnikom.a) */
char *GetBuildTime(void) { return __DATE__ " " __TIME__; }

#endif /* !NIKOM_AMIGA */
