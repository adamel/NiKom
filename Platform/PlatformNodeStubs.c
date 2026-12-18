#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <stdio.h>
#include "NiKomStr.h"
#include "Stack.h"
#include "Fifo.h"
#include "FidoMeet.h"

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

/* FidoMeet.c */
int HasUnreadInFidoConf(struct Mote *conf) { (void)conf; return 0; }
void NextTextInFidoConf(struct Mote *conf) { (void)conf; }
void NextReplyInFidoConf(struct Mote *conf) { (void)conf; }
int SkipSubjectInFidoConf(struct Mote *conf, char *args, int lastReadText) {
  (void)conf; (void)args; (void)lastReadText; return 0;
}
void fido_lasa(int tnr, struct Mote *motpek) { (void)tnr; (void)motpek; }
int countfidomote(struct Mote *motpek) { (void)motpek; return 0; }
void fido_visatext(int text, struct Mote *motpek, struct Stack *repliesStack) {
  (void)text; (void)motpek; (void)repliesStack;
}
void fido_endast(struct Mote *motpek, int n) { (void)motpek; (void)n; }
void makefidodate(char *buf) { if (buf) buf[0] = '\0'; }
void makefidousername(char *buf, int user) {
  (void)user;
  if (buf) buf[0] = '\0';
}
struct FidoDomain *getfidodomain(int nr, int x) {
  (void)nr; (void)x; return NULL;
}
int fido_skriv(int komm, int x) { (void)komm; (void)x; return 0; }
void fidolistaarende(struct Mote *motpek, int x) { (void)motpek; (void)x; }

/* NiKomLib Fido/version stubs (not yet in static libnikom.a) */
char *GetBuildTime(void) { return __DATE__ " " __TIME__; }
void ReScanFidoConf(struct Mote *m, int x) { (void)m; (void)x; }
struct FidoText *ReadFidoTextTags(char *name, unsigned long tag1, ...) {
  (void)name; (void)tag1; return NULL;
}
void FreeFidoText(struct FidoText *ft) { (void)ft; }
int WriteFidoTextTags(struct FidoText *ft, unsigned long tag1, ...) {
  (void)ft; (void)tag1; return 0;
}

#endif /* !NIKOM_AMIGA */
