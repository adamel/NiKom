#include "NiKomStr.h"

#include "NiKomCompat.h"
extern NIKOM_TLS struct Stack *g_unreadRepliesStack;
extern NIKOM_TLS struct IntList *g_readRepliesList;

void KomLoop(void);
int FindNextUnreadConf(int currentConfId);
void ExecuteCommand(struct Kommando *cmd);
void ExecuteCommandById(int cmdId);
void GoConf(int confId);
