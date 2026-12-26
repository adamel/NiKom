#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <proto/locale.h>
#else
#include "PlatformLocale.h"
#endif
#include "NiKomStr.h"
#ifndef NiKom_NUMBERS
#define NiKom_NUMBERS
#endif
#ifndef NiKom_STRINGS
#define NiKom_STRINGS
#endif
#include "CatalogDefaults.h"

#define CATSTR(foo) GetCatalogStr(g_Catalog, foo, foo ## _STR)

extern NIKOM_TLS struct Catalog *g_Catalog;
extern NIKOM_TLS char *g_FlagNames[];

void LoadCatalogForUser(struct User *user);
void AskUserForLanguage(struct User *user);
