#include "PlatformLocale.h"

#ifndef NIKOM_AMIGA

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "NiKomEndian.h"
#include "PlatformDOS.h"

struct CatalogEntry {
  uint32_t id;
  char *str;
};

static int parseStrsChunk(const uint8_t *data, uint32_t size,
                          struct Catalog *cat) {
  uint32_t pos = 0;
  size_t count = 0, idx = 0;

  while (pos + 8 <= size) {
    uint32_t strLen = NiKomGetBE32(data + pos + 4);
    uint32_t padded = (strLen + 3U) & ~3U;
    pos += 8;
    if (strLen > size - pos || padded > size - pos) {
      /* Allow last entry without trailing padding if truncated at chunk end. */
      if (strLen <= size - pos) {
        count++;
      }
      break;
    }
    count++;
    pos += padded;
  }

  if (count == 0) {
    return 1;
  }
  cat->entries = (struct CatalogEntry *)calloc(count, sizeof(struct CatalogEntry));
  if (cat->entries == NULL) {
    return 0;
  }

  pos = 0;
  while (pos + 8 <= size && idx < count) {
    uint32_t id = NiKomGetBE32(data + pos);
    uint32_t strLen = NiKomGetBE32(data + pos + 4);
    uint32_t padded = (strLen + 3U) & ~3U;
    char *copy;
    pos += 8;
    if (strLen > size - pos) {
      break;
    }
    copy = (char *)malloc(strLen + 1);
    if (copy == NULL) {
      break;
    }
    memcpy(copy, data + pos, strLen);
    copy[strLen] = '\0';
    cat->entries[idx].id = id;
    cat->entries[idx].str = copy;
    idx++;
    if (padded > size - pos) {
      break;
    }
    pos += padded;
  }
  cat->count = idx;
  return 1;
}

struct Catalog *OpenCatalog(struct Locale *locale, const char *name,
                            unsigned long tag1, ...) {
  va_list ap;
  unsigned long tag = tag1;
  const char *lang = NULL;
  char amigaPath[256];
  char resolved[1024];
  FILE *fp;
  long fsize;
  uint8_t *buf;
  uint32_t off;
  struct Catalog *cat = NULL;

  (void)locale;
  va_start(ap, tag1);
  while (tag != TAG_DONE) {
    if (tag == OC_Language) {
      lang = va_arg(ap, const char *);
    } else {
      (void)va_arg(ap, uintptr_t);
    }
    tag = va_arg(ap, unsigned long);
  }
  va_end(ap);

  if (name == NULL || lang == NULL || lang[0] == '\0') {
    return NULL;
  }
  snprintf(amigaPath, sizeof(amigaPath), "NiKom:Catalogs/%s/%s", lang, name);
  if (!NiKomResolvePath(amigaPath, resolved, sizeof(resolved))) {
    return NULL;
  }
  fp = fopen(resolved, "rb");
  if (fp == NULL) {
    return NULL;
  }
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return NULL;
  }
  fsize = ftell(fp);
  if (fsize < 12) {
    fclose(fp);
    return NULL;
  }
  rewind(fp);
  buf = (uint8_t *)malloc((size_t)fsize);
  if (buf == NULL) {
    fclose(fp);
    return NULL;
  }
  if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {
    free(buf);
    fclose(fp);
    return NULL;
  }
  fclose(fp);

  if (memcmp(buf, "FORM", 4) != 0 || memcmp(buf + 8, "CTLG", 4) != 0) {
    free(buf);
    return NULL;
  }

  cat = (struct Catalog *)calloc(1, sizeof(struct Catalog));
  if (cat == NULL) {
    free(buf);
    return NULL;
  }

  off = 12;
  while (off + 8 <= (uint32_t)fsize) {
    uint32_t chunkSize = NiKomGetBE32(buf + off + 4);
    uint32_t nextOff;
    if (chunkSize > (uint32_t)fsize - (off + 8)) {
      break;
    }
    if (memcmp(buf + off, "STRS", 4) == 0) {
      if (!parseStrsChunk(buf + off + 8, chunkSize, cat)) {
        CloseCatalog(cat);
        cat = NULL;
      }
      break;
    }
    nextOff = off + 8 + chunkSize + (chunkSize & 1U);
    if (nextOff <= off) {
      break;
    }
    off = nextOff;
  }

  free(buf);
  return cat;
}

void CloseCatalog(struct Catalog *catalog) {
  size_t i;

  if (catalog == NULL) {
    return;
  }
  if (catalog->entries != NULL) {
    for (i = 0; i < catalog->count; i++) {
      free(catalog->entries[i].str);
    }
    free(catalog->entries);
  }
  free(catalog);
}

const char *GetCatalogStr(struct Catalog *catalog, int32_t stringNum,
                          const char *defaultString) {
  size_t i;
  uint32_t target = (uint32_t)stringNum;

  if (catalog == NULL || catalog->entries == NULL) {
    return defaultString;
  }
  for (i = 0; i < catalog->count; i++) {
    if (catalog->entries[i].id == target) {
      return catalog->entries[i].str;
    }
  }
  return defaultString;
}

#endif /* !NIKOM_AMIGA */
