#ifndef NIKOM_PLATFORM_LOCALE_H
#define NIKOM_PLATFORM_LOCALE_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <libraries/locale.h>
#include <proto/locale.h>

#else /* !NIKOM_AMIGA */

#include <stddef.h>

struct Locale;
struct CatalogEntry;
struct Catalog {
  struct CatalogEntry *entries;
  size_t count;
};

#ifndef TAG_DONE
# define TAG_DONE 0UL
#endif
#ifndef OC_Language
# define OC_Language 0x80090002UL
#endif

struct Catalog *OpenCatalog(struct Locale *locale, const char *name,
                            unsigned long tag1, ...);
void CloseCatalog(struct Catalog *catalog);
const char *GetCatalogStr(struct Catalog *catalog, int32_t stringNum,
                          const char *defaultString);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_LOCALE_H */
