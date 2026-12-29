#include "PlatformCLI.h"

#ifndef NIKOM_AMIGA

#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "PlatformIPC.h"

static PlatformCLICommandHandler g_fidoHandler = NULL;
static PlatformCLIStreamHandler g_rexxHandler = NULL;

void PlatformCLISetFidoHandler(PlatformCLICommandHandler handler) {
  g_fidoHandler = handler;
}

void PlatformCLISetRexxHandler(PlatformCLIStreamHandler handler) {
  g_rexxHandler = handler;
}

void PlatformCLIDefaultSocketPath(char *buf, size_t bufSize) {
  const char *env = getenv("NIKOM_SOCKET");
  if (env != NULL && env[0] != '\0') {
    strncpy(buf, env, bufSize - 1);
    buf[bufSize - 1] = '\0';
    return;
  }
  env = getenv("NIKOM_TMP");
  if (env == NULL || env[0] == '\0') {
    env = "/tmp";
  }
  snprintf(buf, bufSize, "%s/nikomd.sock", env);
}

int PlatformCLIOpenListener(const char *sockPath) {
  int fd;
  struct sockaddr_un addr;

  if (sockPath == NULL || sockPath[0] == '\0') {
    return -1;
  }
  fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) {
    return -1;
  }
  (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  if (strlen(sockPath) >= sizeof(addr.sun_path)) {
    close(fd);
    return -1;
  }
  strcpy(addr.sun_path, sockPath);
  unlink(sockPath);
  if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    close(fd);
    return -1;
  }
  (void)chmod(sockPath, 0660);
  if (listen(fd, 8) < 0) {
    close(fd);
    unlink(sockPath);
    return -1;
  }
  return fd;
}

void PlatformCLICloseListener(int fd, const char *sockPath) {
  if (fd >= 0) {
    close(fd);
  }
  if (sockPath != NULL && sockPath[0] != '\0') {
    unlink(sockPath);
  }
}

void PlatformCLIHandleClientFd(int cfd, struct System *servermem,
                               int *outShutdown) {
  char line[1024];
  char resp[256];
  ssize_t n;
  size_t len = 0;

  if (cfd < 0) {
    return;
  }
  (void)fcntl(cfd, F_SETFD, FD_CLOEXEC);
  while (len + 1 < sizeof(line)) {
    n = read(cfd, line + len, 1);
    if (n <= 0) {
      break;
    }
    if (line[len] == '\n') {
      break;
    }
    if (line[len] != '\r') {
      len++;
    }
  }
  line[len] = '\0';

  if (strcmp(line, "STATUS") == 0) {
    int nodes = 0, i;
    if (servermem != NULL) {
      for (i = 0; i < MAXNOD; i++) {
        if (servermem->nodeInfo[i].nodeType != 0) {
          nodes++;
        }
      }
      snprintf(resp, sizeof(resp), "OK nodes=%d lowtext=%ld hightext=%ld\n",
               nodes, servermem->info.lowtext, servermem->info.hightext);
    } else {
      strcpy(resp, "ERR no servermem\n");
    }
  } else if (strncmp(line, "SETNODESTATE ", 13) == 0) {
    int node = -1, state = 0;
    struct NiKMess mess;
    if (sscanf(line + 13, "%d %d", &node, &state) == 2) {
      memset(&mess, 0, sizeof(mess));
      mess.kommando = NIKMESS_SETNODESTATE;
      mess.nod = (char)-1;
      mess.data = (intptr_t)node;
      mess.extdata1 = (long)state;
      if (PlatformIPCPostAndWait(&mess)) {
        snprintf(resp, sizeof(resp), "OK %ld\n", (long)mess.data);
      } else {
        strcpy(resp, "ERR ipc failed\n");
      }
    } else {
      strcpy(resp, "ERR usage: SETNODESTATE <node> <state>\n");
    }
  } else if (strcmp(line, "SHUTDOWN") == 0) {
    if (outShutdown != NULL) {
      *outShutdown = 1;
    }
    strcpy(resp, "OK\n");
  } else if (g_rexxHandler != NULL && strncmp(line, "RUNREXX ", 8) == 0 &&
             g_rexxHandler(line, cfd)) {
    return;
  } else if (g_fidoHandler != NULL && g_fidoHandler(line, resp, sizeof(resp))) {
    /* Handled by registered Fido CLI callback. */
  } else {
    strcpy(resp, "ERR unknown command\n");
  }

  (void)write(cfd, resp, strlen(resp));
  close(cfd);
}

int PlatformCLISendCommand(const char *sockPath, const char *cmd,
                           char *respBuf, size_t respSize) {
  int fd;
  struct sockaddr_un addr;
  char req[1024];
  size_t rlen, off = 0;
  ssize_t n;

  if (sockPath == NULL || cmd == NULL || strlen(sockPath) >= sizeof(addr.sun_path)) {
    return 0;
  }
  fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) {
    return 0;
  }
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strcpy(addr.sun_path, sockPath);
  if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    close(fd);
    return 0;
  }
  rlen = (size_t)snprintf(req, sizeof(req), "%s\n", cmd);
  if (write(fd, req, rlen) != (ssize_t)rlen) {
    close(fd);
    return 0;
  }
  if (respBuf != NULL && respSize > 0) {
    while (off + 1 < respSize) {
      n = read(fd, respBuf + off, respSize - 1 - off);
      if (n <= 0) {
        break;
      }
      off += (size_t)n;
      if (respBuf[off - 1] == '\n') {
        break;
      }
    }
    respBuf[off] = '\0';
  }
  close(fd);
  return 1;
}

#endif /* !NIKOM_AMIGA */
