#include "PlatformLocale.h"

#ifndef NIKOM_AMIGA

struct Catalog *OpenCatalog(struct Locale *locale, const char *name,
                            uint32_t tag1, ...) {
  (void)locale;
  (void)name;
  (void)tag1;
  return NULL;
}

void CloseCatalog(struct Catalog *catalog) {
  (void)catalog;
}

const char *GetCatalogStr(struct Catalog *catalog, int32_t stringNum,
                          const char *defaultString) {
  (void)catalog;
  (void)stringNum;
  return defaultString;
}

#endif /* !NIKOM_AMIGA */
