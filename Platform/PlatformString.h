#ifndef NIKOM_PLATFORM_STRING_H
#define NIKOM_PLATFORM_STRING_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <string.h>
#include <proto/utility.h>

#else /* !NIKOM_AMIGA */

#include <stddef.h>
#include "PlatformDOS.h"

uint32_t ToUpper(uint32_t c);
uint32_t ToLower(uint32_t c);
int stricmp(const char *s1, const char *s2);
int strnicmp(const char *s1, const char *s2, size_t n);
int stcgfn(char *node, const char *name);
int dfind(struct FileInfoBlock *info, const char *name, int attr);
long getft(const char *name);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_STRING_H */
