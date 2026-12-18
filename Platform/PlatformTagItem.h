#ifndef NIKOM_PLATFORM_TAGITEM_H
#define NIKOM_PLATFORM_TAGITEM_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <utility/tagitem.h>
#include <proto/utility.h>

#else /* !NIKOM_AMIGA */

#include <stddef.h>

typedef uint32_t Tag;

struct TagItem {
  Tag ti_Tag;
  uintptr_t ti_Data;
};

#ifndef TAG_DONE
# define TAG_DONE   0UL
#endif
#ifndef TAG_IGNORE
# define TAG_IGNORE 1UL
#endif
#ifndef TAG_MORE
# define TAG_MORE   2UL
#endif
#ifndef TAG_SKIP
# define TAG_SKIP   3UL
#endif
#ifndef TAG_USER
# define TAG_USER   0x80000000UL
#endif

uintptr_t GetTagData(Tag tagValue, uintptr_t defaultVal,
                     const struct TagItem *tagList);

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_TAGITEM_H */
