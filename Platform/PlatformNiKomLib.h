#ifndef NIKOM_PLATFORM_NIKOMLIB_H
#define NIKOM_PLATFORM_NIKOMLIB_H

#ifndef NIKOM_AMIGA

#include "NiKomStr.h"
#include "NiKomBase.h"

extern struct NiKomBase g_NiKomBase;

void NiKomLibInitStatic(struct System *servermem);
void InitServermem(struct System *servermem);

/* Lock.c */
void LockNiKomBase(void);
void UnLockNiKomBase(void);

/* NodeTypes.c */
struct NodeType *GetNodeType(long number);

/* Conf.c */
struct Mote *GetConfPoint(int confId);
int MaySeeConf(int confId, int userId, struct User *user);
int MayBeMemberConf(int confId, int userId, struct User *user);
int MayReadConf(int confId, int userId, struct User *user);
int MayWriteConf(int confId, int userId, struct User *user);
int MayReplyConf(int confId, int userId, struct User *user);
int MayAdminConf(int confId, int userId, struct User *user);
int IsMemberConf(int confId, int userId, struct User *user);

/* Terminal.c */
void ConvChrsToAmiga(char *str, int len, int charset);
void ConvChrsFromAmiga(char *str, int len, int charset);
int ConvMBChrsToAmiga(char *dst, char *src, int len, int charset);
int ConvMBChrsFromAmiga(char *dst, char *src, int len, int charset, int flags);

/* Hash.c */
NiKHash *NewNiKHash(int size);
void DeleteNiKHash(NiKHash *hash);
int InsertNiKHash(NiKHash *hash, int id, void *data);
void *GetNiKHashData(NiKHash *hash, int id);
void *RemoveNiKHashData(NiKHash *hash, int id);

/* UnreadTexts.c */
void ChangeUnreadTextStatus(int textNumber, int markAsUnread,
                            struct UnreadTexts *unreadTexts);
int IsTextUnread(int textNumber, struct UnreadTexts *unreadTexts);
void InitUnreadTexts(struct UnreadTexts *unreadTexts);
int FindNextUnreadText(int searchStart, int conf,
                       struct UnreadTexts *unreadTexts);
int CountUnreadTexts(int conf, struct UnreadTexts *unreadTexts);
void SetUnreadTexts(int conf, int amount, struct UnreadTexts *unreadTexts);
int ReadUnreadTexts(struct UnreadTexts *unreadTexts, int userId);
int WriteUnreadTexts(struct UnreadTexts *unreadTexts, int userId);

/* Crypt.c */
int CheckPassword(char *clearText, char *correctPassword);
char *CryptPassword(char *clearText, char *resultBuf);

/* ConferenceTexts.c */
int GetConferenceForText(int textNumber);
void SetConferenceForText(int textNumber, int conf, int saveToDisk);
int FindNextTextInConference(int searchStart, int conf);
int FindPrevTextInConference(int searchStart, int conf);
int WriteConferenceTexts(void);
int DeleteConferenceTexts(int numberOfTexts);

/* Fido and version entry points. */
struct FidoText;
struct TagItem;
void Matrix2NiKom(void);
struct FidoText *ReadFidoText(char *filename, struct TagItem *tags);
struct FidoText *ReadFidoTextTags(char *filename, unsigned long tag1Type, ...);
void FreeFidoText(struct FidoText *fidoText);
int WriteFidoText(struct FidoText *fidoText, struct TagItem *tags);
int WriteFidoTextTags(struct FidoText *fidoText, unsigned long tag1Type, ...);
void ReScanFidoConf(struct Mote *conf, int verbose);
void UpdateFidoConf(struct Mote *conf);
void UpdateAllFidoConf(void);
void ReScanAllFidoConf(void);
int FidoInitComments(int confId);
int ReNumberConf(struct Mote *conf, int confId, int newLowest);
char *GetBuildTime(void);

#endif /* !NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_NIKOMLIB_H */
