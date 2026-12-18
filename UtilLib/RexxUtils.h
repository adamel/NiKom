#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <rexx/storage.h>
#else
#include "PlatformRexx.h"
#endif

void SetRexxResultString(struct RexxMsg *mess, char *resultStr);
void SetRexxErrorResult(struct RexxMsg *mess, int errorCode);
