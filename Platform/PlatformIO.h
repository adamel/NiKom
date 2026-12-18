#ifndef NIKOM_PLATFORM_IO_H
#define NIKOM_PLATFORM_IO_H

#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

void PlatformIOSetClientFd(int fd, int isTelnet);
int PlatformIOGetClientFd(void);
void PlatformIOSetUseUtf8(int enabled);
int PlatformIOTryReadChar(char *outChar);

#endif /* !NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_IO_H */
