#ifndef NIKOM_PLATFORM_CLI_H
#define NIKOM_PLATFORM_CLI_H

#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <stddef.h>
#include "NiKomStr.h"

typedef int (*PlatformCLICommandHandler)(const char *cmd, char *respBuf,
                                         size_t respSize);
typedef int (*PlatformCLIStreamHandler)(const char *cmd, int clientFd);
void PlatformCLISetFidoHandler(PlatformCLICommandHandler handler);
void PlatformCLISetRexxHandler(PlatformCLIStreamHandler handler);
void PlatformCLIDefaultSocketPath(char *buf, size_t bufSize);
int PlatformCLIOpenListener(const char *sockPath);
void PlatformCLICloseListener(int fd, const char *sockPath);
void PlatformCLIHandleClient(int listenFd, struct System *servermem,
                             int *outShutdown);
int PlatformCLISendCommand(const char *sockPath, const char *cmd,
                           char *respBuf, size_t respSize);

#endif /* !NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_CLI_H */
