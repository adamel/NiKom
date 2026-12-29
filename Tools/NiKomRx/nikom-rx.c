#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "PlatformCLI.h"

static int writeAll(int fd, const char *buf, size_t len) {
  size_t sent = 0;
  while (sent < len) {
    ssize_t n = write(fd, buf + sent, len - sent);
    if (n <= 0) {
      return 0;
    }
    sent += (size_t)n;
  }
  return 1;
}

static int readLine(int fd, char *buf, size_t bufSize) {
  size_t len = 0;
  while (len + 1 < bufSize) {
    char c;
    ssize_t n = read(fd, &c, 1);
    if (n <= 0) {
      if (len == 0) {
        return 0;
      }
      break;
    }
    if (c == '\n') {
      break;
    }
    buf[len++] = c;
  }
  buf[len] = '\0';
  return 1;
}

int main(int argc, char **argv) {
  char sockPath[256];
  char req[1024];
  char line[4096];
  char inBuf[1024];
  const char *optSock = NULL;
  int i, firstArg = 1, fd, rc = 20, gotResult = 0;
  size_t off;
  struct sockaddr_un addr;

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--socket") == 0 && i + 1 < argc) {
      optSock = argv[++i];
      firstArg = i + 1;
    } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
      fprintf(stderr, "Usage: %s [--socket <path>] <script> [args...]\n", argv[0]);
      return 0;
    } else {
      firstArg = i;
      break;
    }
  }

  if (firstArg >= argc) {
    fprintf(stderr, "Usage: %s [--socket <path>] <script> [args...]\n", argv[0]);
    return 2;
  }

  if (optSock != NULL) {
    strncpy(sockPath, optSock, sizeof(sockPath) - 1);
    sockPath[sizeof(sockPath) - 1] = '\0';
  } else {
    PlatformCLIDefaultSocketPath(sockPath, sizeof(sockPath));
  }

  if (strlen(sockPath) >= sizeof(addr.sun_path)) {
    fprintf(stderr, "nikom-rx: socket path too long: %s\n", sockPath);
    return 20;
  }

  off = (size_t)snprintf(req, sizeof(req), "RUNREXX");
  for (i = firstArg; i < argc; i++) {
    int w = snprintf(req + off, sizeof(req) - off, " %s", argv[i]);
    if (w < 0 || off + (size_t)w >= sizeof(req) - 1) {
      fprintf(stderr, "nikom-rx: command line too long\n");
      return 20;
    }
    off += (size_t)w;
  }
  req[off++] = '\n';
  req[off] = '\0';

  fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) {
    perror("nikom-rx: socket");
    return 20;
  }
  memset(&addr, 0, sizeof(addr));
  addr.sun_family = AF_UNIX;
  strcpy(addr.sun_path, sockPath);
  if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    perror("nikom-rx: connect");
    close(fd);
    return 20;
  }

  if (!writeAll(fd, req, off)) {
    perror("nikom-rx: write");
    close(fd);
    return 20;
  }

  while (readLine(fd, line, sizeof(line))) {
    if (strncmp(line, "O:", 2) == 0) {
      puts(line + 2);
      fflush(stdout);
    } else if (strcmp(line, "I:") == 0) {
      if (fgets(inBuf, sizeof(inBuf), stdin) != NULL) {
        size_t ilen = strlen(inBuf);
        if (ilen == 0 || inBuf[ilen - 1] != '\n') {
          if (ilen + 1 < sizeof(inBuf)) {
            inBuf[ilen++] = '\n';
            inBuf[ilen] = '\0';
          }
        }
        (void)writeAll(fd, inBuf, ilen);
      } else {
        (void)writeAll(fd, "\n", 1);
      }
    } else if (strncmp(line, "R:", 2) == 0) {
      rc = atoi(line + 2);
      gotResult = 1;
      break;
    } else if (strncmp(line, "E:", 2) == 0) {
      fprintf(stderr, "nikom-rx: %s\n", line + 2);
      rc = 20;
      gotResult = 1;
      break;
    }
  }
  close(fd);
  if (!gotResult) {
    fprintf(stderr, "nikom-rx: unexpected EOF from nikomd\n");
    return 20;
  }
  return rc;
}
