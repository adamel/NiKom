#include "PlatformTagItem.h"

#ifndef NIKOM_AMIGA

uintptr_t GetTagData(Tag tagValue, uintptr_t defaultVal,
                     const struct TagItem *tagList) {
  const struct TagItem *ti = tagList;

  while (ti != NULL) {
    switch (ti->ti_Tag) {
    case TAG_DONE:
      return defaultVal;
    case TAG_IGNORE:
      ti++;
      break;
    case TAG_MORE:
      ti = (const struct TagItem *)ti->ti_Data;
      break;
    case TAG_SKIP:
      ti += 1 + (size_t)ti->ti_Data;
      break;
    default:
      if (ti->ti_Tag == tagValue) {
        return ti->ti_Data;
      }
      ti++;
      break;
    }
  }
  return defaultVal;
}

#endif /* !NIKOM_AMIGA */
