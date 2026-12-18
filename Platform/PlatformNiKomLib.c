#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "Logging.h"
#include "PlatformTagItem.h"
#include "NiKomLib.h"
#include "NiKomBase.h"
#include "Funcs.h"
#include "ConferenceTexts.h"
#include "UnreadTexts.h"
#include "PlatformSync.h"
#include "PlatformNiKomLib.h"
#include "CharTabs.h"

struct NiKomBase g_NiKomBase;

void NiKomLibInitStatic(struct System *servermem) {
  DestroySemaphore(&g_NiKomBase.sem);
  memset(&g_NiKomBase, 0, sizeof(g_NiKomBase));
  if (servermem == NULL) {
    return;
  }
  InitSemaphore(&g_NiKomBase.sem);
  g_NiKomBase.Servermem = servermem;
  memcpy(g_NiKomBase.IbmToAmiga, IbmToAmiga, 256);
  memcpy(g_NiKomBase.SF7ToAmiga, SF7ToAmiga, 256);
  memcpy(g_NiKomBase.MacToAmiga, MacToAmiga, 256);
  memcpy(g_NiKomBase.CP850ToAmiga, CP850ToAmiga, 256);
  memcpy(g_NiKomBase.CP866ToAmiga, CP866ToAmiga, 256);
  memcpy(g_NiKomBase.AmigaToIbm, AmigaToIbm, 256);
  memcpy(g_NiKomBase.AmigaToSF7, AmigaToSF7, 256);
  memcpy(g_NiKomBase.AmigaToMac, AmigaToMac, 256);
  memcpy(g_NiKomBase.AmigaToCP850, AmigaToCP850, 256);
  memcpy(g_NiKomBase.AmigaToCP866, AmigaToCP866, 256);
}

void InitServermem(struct System *servermem) {
  NiKomLibInitStatic(servermem);
}

void LockNiKomBase(void) {
  LIBLockNiKomBase(&g_NiKomBase);
}

void UnLockNiKomBase(void) {
  LIBUnLockNiKomBase(&g_NiKomBase);
}

struct NodeType *GetNodeType(long number) {
  return LIBGetNodeType(number, &g_NiKomBase);
}

struct Mote *GetConfPoint(int confId) {
  return LIBGetConfPoint(confId, &g_NiKomBase);
}

int MaySeeConf(int confId, int userId, struct User *user) {
  return LIBMaySeeConf(confId, userId, user, &g_NiKomBase);
}

int MayBeMemberConf(int confId, int userId, struct User *user) {
  return LIBMayBeMemberConf(confId, userId, user, &g_NiKomBase);
}

int MayReadConf(int confId, int userId, struct User *user) {
  return LIBMayReadConf(confId, userId, user, &g_NiKomBase);
}

int MayWriteConf(int confId, int userId, struct User *user) {
  return LIBMayWriteConf(confId, userId, user, &g_NiKomBase);
}

int MayReplyConf(int confId, int userId, struct User *user) {
  return LIBMayReplyConf(confId, userId, user, &g_NiKomBase);
}

int MayAdminConf(int confId, int userId, struct User *user) {
  return LIBMayAdminConf(confId, userId, user, &g_NiKomBase);
}

int IsMemberConf(int confId, int userId, struct User *user) {
  return LIBIsMemberConf(confId, userId, user, &g_NiKomBase);
}

void ConvChrsToAmiga(char *str, int len, int charset) {
  LIBConvChrsToAmiga(str, len, charset, &g_NiKomBase);
}

void ConvChrsFromAmiga(char *str, int len, int charset) {
  LIBConvChrsFromAmiga(str, len, charset, &g_NiKomBase);
}

int ConvMBChrsToAmiga(char *dst, char *src, int len, int charset) {
  return LIBConvMBChrsToAmiga(dst, src, len, charset, &g_NiKomBase);
}

int ConvMBChrsFromAmiga(char *dst, char *src, int len, int charset, int flags) {
  return LIBConvMBChrsFromAmiga(dst, src, len, charset, flags, &g_NiKomBase);
}

NiKHash *NewNiKHash(int size) {
  return LIBNewNiKHash(size);
}

void DeleteNiKHash(NiKHash *hash) {
  LIBDeleteNiKHash(hash);
}

int InsertNiKHash(NiKHash *hash, int id, void *data) {
  return LIBInsertNiKHash(hash, id, data);
}

void *GetNiKHashData(NiKHash *hash, int id) {
  return LIBGetNiKHashData(hash, id);
}

void *RemoveNiKHashData(NiKHash *hash, int id) {
  return LIBRemoveNiKHashData(hash, id);
}

void ChangeUnreadTextStatus(int textNumber, int markAsUnread,
                            struct UnreadTexts *unreadTexts) {
  LIBChangeUnreadTextStatus(textNumber, markAsUnread, unreadTexts, &g_NiKomBase);
}

int IsTextUnread(int textNumber, struct UnreadTexts *unreadTexts) {
  return LIBIsTextUnread(textNumber, unreadTexts, &g_NiKomBase);
}

void InitUnreadTexts(struct UnreadTexts *unreadTexts) {
  LIBInitUnreadTexts(unreadTexts, &g_NiKomBase);
}

int FindNextUnreadText(int searchStart, int conf,
                       struct UnreadTexts *unreadTexts) {
  return LIBFindNextUnreadText(searchStart, conf, unreadTexts, &g_NiKomBase);
}

int CountUnreadTexts(int conf, struct UnreadTexts *unreadTexts) {
  return LIBCountUnreadTexts(conf, unreadTexts, &g_NiKomBase);
}

void SetUnreadTexts(int conf, int amount, struct UnreadTexts *unreadTexts) {
  LIBSetUnreadTexts(conf, amount, unreadTexts, &g_NiKomBase);
}

int ReadUnreadTexts(struct UnreadTexts *unreadTexts, int userId) {
  return LIBReadUnreadTexts(unreadTexts, userId, &g_NiKomBase);
}

int WriteUnreadTexts(struct UnreadTexts *unreadTexts, int userId) {
  return LIBWriteUnreadTexts(unreadTexts, userId, &g_NiKomBase);
}

int CheckPassword(char *clearText, char *correctPassword) {
  return LIBCheckPassword(clearText, correctPassword, &g_NiKomBase);
}

char *CryptPassword(char *clearText, char *resultBuf) {
  return LIBCryptPassword(clearText, resultBuf, &g_NiKomBase);
}

int GetConferenceForText(int textNumber) {
  return LIBGetConferenceForText(textNumber, &g_NiKomBase);
}

void SetConferenceForText(int textNumber, int conf, int saveToDisk) {
  LIBSetConferenceForText(textNumber, conf, saveToDisk, &g_NiKomBase);
}

int FindNextTextInConference(int searchStart, int conf) {
  return LIBFindNextTextInConference(searchStart, conf, &g_NiKomBase);
}

int FindPrevTextInConference(int searchStart, int conf) {
  return LIBFindPrevTextInConference(searchStart, conf, &g_NiKomBase);
}

int WriteConferenceTexts(void) {
  return LIBWriteConferenceTexts(&g_NiKomBase);
}

int DeleteConferenceTexts(int numberOfTexts) {
  return LIBDeleteConferenceTexts(numberOfTexts, &g_NiKomBase);
}

static void collectTags(struct TagItem *out, int maxTags,
                        unsigned long tag1, va_list ap) {
  int i = 0;
  unsigned long tag = tag1;
  while(tag != TAG_DONE && i < maxTags - 1) {
    out[i].ti_Tag = (Tag)tag;
    if(tag == WFT_MailDir || tag == WFT_Domain || tag == WFT_Reply) {
      out[i].ti_Data = (uintptr_t)va_arg(ap, char *);
    } else {
      out[i].ti_Data = (uintptr_t)(unsigned int)va_arg(ap, int);
    }
    i++;
    tag = va_arg(ap, unsigned long);
  }
  out[i].ti_Tag = TAG_DONE;
  out[i].ti_Data = 0;
}

void Matrix2NiKom(void) {
  LIBMatrix2NiKom(&g_NiKomBase);
}

struct FidoText *ReadFidoText(char *filename, struct TagItem *tags) {
  return LIBReadFidoText(filename, tags, &g_NiKomBase);
}

struct FidoText *ReadFidoTextTags(char *filename, unsigned long tag1Type, ...) {
  struct TagItem tags[32];
  va_list ap;
  va_start(ap, tag1Type);
  collectTags(tags, 32, tag1Type, ap);
  va_end(ap);
  return LIBReadFidoText(filename, tags, &g_NiKomBase);
}

void FreeFidoText(struct FidoText *fidoText) {
  LIBFreeFidoText(fidoText);
}

int WriteFidoText(struct FidoText *fidoText, struct TagItem *tags) {
  return LIBWriteFidoText(fidoText, tags, &g_NiKomBase);
}

int WriteFidoTextTags(struct FidoText *fidoText, unsigned long tag1Type, ...) {
  struct TagItem tags[32];
  va_list ap;
  va_start(ap, tag1Type);
  collectTags(tags, 32, tag1Type, ap);
  va_end(ap);
  return LIBWriteFidoText(fidoText, tags, &g_NiKomBase);
}

void ReScanFidoConf(struct Mote *conf, int motnr) {
  LIBReScanFidoConf(conf, motnr, &g_NiKomBase);
}

void UpdateFidoConf(struct Mote *conf) {
  LIBUpdateFidoConf(conf, &g_NiKomBase);
}

void UpdateAllFidoConf(void) {
  LIBUpdateAllFidoConf(&g_NiKomBase);
}

void ReScanAllFidoConf(void) {
  LIBReScanAllFidoConf(&g_NiKomBase);
}

int FidoInitComments(int confId) {
  return LIBFidoInitComments(confId, &g_NiKomBase);
}

int ReNumberConf(struct Mote *conf, int confId, int newLowest) {
  return LIBReNumberConf(conf, confId, newLowest, &g_NiKomBase);
}

void LogEventWithServermem(struct System *sm, enum LogFiles logFile,
                           enum LogLevels logLevel, char *fmt, ...) {
  char buf[500];
  va_list ap;
  (void)sm;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  LogEvent(logFile, logLevel, "%s", buf);
}

#endif /* !NIKOM_AMIGA */
