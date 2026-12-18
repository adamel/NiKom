#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <string.h>
#include "NiKomLib.h"
#include "NiKomBase.h"
#include "Funcs.h"
#include "ConferenceTexts.h"
#include "UnreadTexts.h"
#include "PlatformSync.h"
#include "PlatformNiKomLib.h"

struct NiKomBase g_NiKomBase;

void NiKomLibInitStatic(struct System *servermem) {
  int i;

  memset(&g_NiKomBase, 0, sizeof(g_NiKomBase));
  InitSemaphore(&g_NiKomBase.sem);
  g_NiKomBase.Servermem = servermem;
  for (i = 0; i < 256; i++) {
    g_NiKomBase.IbmToAmiga[i] = (UBYTE)i;
    g_NiKomBase.AmigaToIbm[i] = (UBYTE)i;
    g_NiKomBase.SF7ToAmiga[i] = (UBYTE)i;
    g_NiKomBase.AmigaToSF7[i] = (UBYTE)i;
    g_NiKomBase.MacToAmiga[i] = (UBYTE)i;
    g_NiKomBase.AmigaToMac[i] = (UBYTE)i;
    g_NiKomBase.CP850ToAmiga[i] = (UBYTE)i;
    g_NiKomBase.AmigaToCP850[i] = (UBYTE)i;
    g_NiKomBase.CP866ToAmiga[i] = (UBYTE)i;
    g_NiKomBase.AmigaToCP866[i] = (UBYTE)i;
  }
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

#endif /* !NIKOM_AMIGA */
