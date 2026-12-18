#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <dirent.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "BasicIO.h"
#include "DiskUtils.h"
#include "Logging.h"
#include "NiKomFuncs.h"
#include "NiKomList.h"
#include "NiKomStr.h"
#include "PlatformDOS.h"
#include "PlatformExec.h"
#include "PlatformIO.h"
#include "Terminal.h"

#define TELNET_IAC        255
#define TELNET_WILL       251
#define TELNET_WONT       252
#define TELNET_DO         253
#define TELNET_DONT       254
#define TELNET_SB         250
#define TELNET_SE         240
#define TELNET_OPT_BINARY 0

#define MAX_ZMODEM_FILES  64
#define MAX_DIR_SNAPSHOT  512

extern struct System *Servermem;
extern NIKOM_TLS int inloggad;
extern NIKOM_TLS int nodnr;
extern NIKOM_TLS int g_userDataSlot;

NIKOM_TLS struct MinList tf_list;

struct DirSnapEntry {
  char name[256];
  time_t mtime;
  off_t size;
};

static void writeAllRaw(int fd, const unsigned char *buf, size_t len) {
  size_t off = 0;
  while (off < len) {
    ssize_t n = write(fd, buf + off, len - off);
    if (n < 0) {
      if (errno == EINTR) continue;
      break;
    }
    if (n == 0) break;
    off += (size_t)n;
  }
}

/* Escape 0xFF as 0xFF 0xFF for Telnet 8-bit binary mode. */
static void writeTelnetBinary(int fd, const unsigned char *buf, size_t len) {
  unsigned char out[1024];
  size_t i, o = 0;

  for (i = 0; i < len; i++) {
    if (o + 2 > sizeof(out)) {
      writeAllRaw(fd, out, o);
      o = 0;
    }
    out[o++] = buf[i];
    if (buf[i] == TELNET_IAC) {
      out[o++] = TELNET_IAC;
    }
  }
  if (o > 0) {
    writeAllRaw(fd, out, o);
  }
}

/*
 * Run an external ZMODEM binary (sz or rz) bridged over the Telnet socket
 * in 8-bit binary mode with IAC escaping/unescaping.
 */
static int runZmodemBridge(char *const argv[], const char *workDir) {
  static const unsigned char binStart[] = {
    TELNET_IAC, TELNET_WILL, TELNET_OPT_BINARY,
    TELNET_IAC, TELNET_DO,   TELNET_OPT_BINARY
  };
  static const unsigned char binEnd[] = {
    TELNET_IAC, TELNET_WONT, TELNET_OPT_BINARY,
    TELNET_IAC, TELNET_DONT, TELNET_OPT_BINARY
  };
  int toChild[2], fromChild[2];
  int clientFd, status = 0;
  pid_t pid;
  int iacState = 0; /* 0=normal, 1=saw IAC, 2=skip opt byte, 3=in SB, 4=SB saw IAC */
  int childOutOpen = 1, childInOpen = 1;

  clientFd = PlatformIOGetClientFd();
  if (clientFd < 0) {
    return 2;
  }
  if (pipe(toChild) < 0) {
    return 2;
  }
  if (pipe(fromChild) < 0) {
    close(toChild[0]);
    close(toChild[1]);
    return 2;
  }

  writeAllRaw(clientFd, binStart, sizeof(binStart));

  pid = fork();
  if (pid < 0) {
    close(toChild[0]);
    close(toChild[1]);
    close(fromChild[0]);
    close(fromChild[1]);
    writeAllRaw(clientFd, binEnd, sizeof(binEnd));
    return 2;
  }

  if (pid == 0) {
    int fd;
    FILE *errf;
    if (workDir != NULL && workDir[0] != '\0') {
      if (chdir(workDir) != 0) {
        _exit(126);
      }
    }
    (void)dup2(toChild[0], STDIN_FILENO);
    (void)dup2(fromChild[1], STDOUT_FILENO);
    errf = fopen("/dev/null", "wb");
    if (errf != NULL) {
      (void)dup2(fileno(errf), STDERR_FILENO);
      fclose(errf);
    }
    for (fd = 3; fd < 256; fd++) {
      close(fd);
    }
    signal(SIGINT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    signal(SIGHUP, SIG_DFL);
    signal(SIGPIPE, SIG_DFL);
    execvp(argv[0], argv);
    _exit(127);
  }

  close(toChild[0]);
  close(fromChild[1]);
  StopHeartBeat();

  while (childOutOpen) {
    struct pollfd pfds[2];
    int nfds = 0, pr;
    int idxChild = -1, idxClient = -1;

    if (ImmediateLogout() || ConnectionLost()) {
      break;
    }

    idxChild = nfds;
    pfds[nfds].fd = fromChild[0];
    pfds[nfds].events = POLLIN;
    pfds[nfds].revents = 0;
    nfds++;

    if (childInOpen) {
      idxClient = nfds;
      pfds[nfds].fd = clientFd;
      pfds[nfds].events = POLLIN;
      pfds[nfds].revents = 0;
      nfds++;
    }

    pr = poll(pfds, (nfds_t)nfds, 250);
    if (pr < 0) {
      if (errno == EINTR) continue;
      break;
    }
    if (pr == 0) {
      continue;
    }

    if (idxChild >= 0 && (pfds[idxChild].revents & (POLLIN | POLLHUP | POLLERR))) {
      unsigned char buf[1024];
      ssize_t n = read(fromChild[0], buf, sizeof(buf));
      if (n <= 0) {
        childOutOpen = 0;
      } else {
        writeTelnetBinary(clientFd, buf, (size_t)n);
      }
    }

    if (childOutOpen && idxClient >= 0 &&
        (pfds[idxClient].revents & (POLLIN | POLLHUP | POLLERR))) {
      unsigned char raw[1024];
      unsigned char clean[1024];
      ssize_t n = read(clientFd, raw, sizeof(raw));
      if (n <= 0) {
        close(toChild[1]);
        childInOpen = 0;
        break;
      } else {
        ssize_t i;
        size_t o = 0;
        for (i = 0; i < n; i++) {
          unsigned char b = raw[i];
          if (iacState == 0) {
            if (b == TELNET_IAC) {
              iacState = 1;
            } else {
              clean[o++] = b;
            }
          } else if (iacState == 1) {
            if (b == TELNET_IAC) {
              clean[o++] = TELNET_IAC;
              iacState = 0;
            } else if (b == TELNET_WILL || b == TELNET_WONT ||
                       b == TELNET_DO || b == TELNET_DONT) {
              iacState = 2;
            } else if (b == TELNET_SB) {
              iacState = 3;
            } else {
              iacState = 0;
            }
          } else if (iacState == 2) {
            iacState = 0;
          } else if (iacState == 3) {
            if (b == TELNET_IAC) {
              iacState = 4;
            }
          } else if (iacState == 4) {
            if (b == TELNET_SE) {
              iacState = 0;
            } else if (b != TELNET_IAC) {
              iacState = 3;
            }
          }
        }
        if (o > 0) {
          writeAllRaw(toChild[1], clean, o);
        }
      }
    }
  }

  if (childInOpen) {
    close(toChild[1]);
  }
  close(fromChild[0]);

  if (ImmediateLogout() || ConnectionLost()) {
    kill(pid, SIGTERM);
  }
  if (waitpid(pid, &status, 0) < 0) {
    status = -1;
  }

  writeAllRaw(clientFd, binEnd, sizeof(binEnd));
  StartHeartBeat(TRUE);

  if (WIFEXITED(status)) {
    return WEXITSTATUS(status);
  }
  return 1;
}

static int takeDirSnapshot(const char *dirPath, struct DirSnapEntry *entries,
                           int maxEntries) {
  DIR *dir;
  struct dirent *ent;
  int count = 0;

  dir = opendir(dirPath);
  if (dir == NULL) {
    return 0;
  }
  while ((ent = readdir(dir)) != NULL && count < maxEntries) {
    char full[1280];
    struct stat st;
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
      continue;
    }
    if (snprintf(full, sizeof(full), "%s/%s", dirPath, ent->d_name) >= (int)sizeof(full)) {
      continue;
    }
    if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
      strncpy(entries[count].name, ent->d_name, sizeof(entries[count].name) - 1);
      entries[count].name[sizeof(entries[count].name) - 1] = '\0';
      entries[count].mtime = st.st_mtime;
      entries[count].size = st.st_size;
      count++;
    }
  }
  closedir(dir);
  return count;
}

int sendbinfile(void) {
  struct TransferFiles *tf;
  char resolved[MAX_ZMODEM_FILES][1024];
  char *argv[MAX_ZMODEM_FILES + 5];
  int argc = 0, fileCnt = 0, ret;
  time_t t0, elapsed;

  argv[argc++] = "sz";
  argv[argc++] = "--zmodem";
  argv[argc++] = "--quiet";
  argv[argc++] = "--";

  ITER_EL(tf, tf_list, node, struct TransferFiles *) {
    if (fileCnt >= MAX_ZMODEM_FILES) {
      break;
    }
    if (NiKomResolvePath(tf->path, resolved[fileCnt], sizeof(resolved[fileCnt]))) {
      argv[argc++] = resolved[fileCnt];
      fileCnt++;
    }
  }
  if (fileCnt == 0) {
    return 1;
  }
  argv[argc] = NULL;

  puttekn("\r\nStarting ZMODEM download (Ctrl-X to abort)...\r\n", -1);
  t0 = time(NULL);
  ret = runZmodemBridge(argv, NULL);
  elapsed = time(NULL) - t0;
  if (elapsed < 1) elapsed = 1;

  if (ret == 0) {
    int idx = 0;
    ITER_EL(tf, tf_list, node, struct TransferFiles *) {
      struct stat st;
      if (idx < fileCnt && stat(resolved[idx], &st) == 0) {
        tf->sucess = 1;
        tf->cps = (long)(st.st_size / elapsed);
        if (Servermem != NULL && g_userDataSlot >= 0) {
          Servermem->userData[g_userDataSlot].downloadbytes += (long)st.st_size;
        }
      }
      idx++;
    }
    return 0;
  }
  return 1;
}

int recbinfile(char *dir) {
  char resolvedDir[1024];
  struct DirSnapEntry *before, *after;
  int beforeCnt, afterCnt, i, j, ret, received = 0;
  char *argv[6];
  time_t t0, elapsed;

  NewList((struct List *)&tf_list);

  if (dir == NULL || !NiKomResolvePath(dir, resolvedDir, sizeof(resolvedDir))) {
    LogEvent(SYSTEM_LOG, ERROR, "recbinfile: invalid upload directory");
    return 2;
  }
  if (access(resolvedDir, W_OK) != 0) {
    LogEvent(SYSTEM_LOG, ERROR, "Upload directory '%s' does not exist or is not writable.", dir);
    return 2;
  }
  if (Servermem != NULL && Servermem->cfg != NULL &&
      Servermem->cfg->diskfree != 0 &&
      !HasPartitionEnoughFreeSpace(dir, Servermem->cfg->diskfree)) {
    puttekn("\r\nDisk free space limit exceeded.\r\n", -1);
    return 2;
  }

  before = (struct DirSnapEntry *)calloc(MAX_DIR_SNAPSHOT, sizeof(*before));
  after = (struct DirSnapEntry *)calloc(MAX_DIR_SNAPSHOT, sizeof(*after));
  if (before == NULL || after == NULL) {
    free(before);
    free(after);
    return 2;
  }

  beforeCnt = takeDirSnapshot(resolvedDir, before, MAX_DIR_SNAPSHOT);

  argv[0] = "rz";
  argv[1] = "--zmodem";
  argv[2] = "--quiet";
  argv[3] = "--restricted";
  argv[4] = "--overwrite";
  argv[5] = NULL;

  puttekn("\r\nReady to receive via ZMODEM (Ctrl-X to abort)...\r\n", -1);
  t0 = time(NULL);
  ret = runZmodemBridge(argv, resolvedDir);
  elapsed = time(NULL) - t0;
  if (elapsed < 1) elapsed = 1;

  afterCnt = takeDirSnapshot(resolvedDir, after, MAX_DIR_SNAPSHOT);
  for (i = 0; i < afterCnt; i++) {
    int existed = 0;
    for (j = 0; j < beforeCnt; j++) {
      if (strcmp(after[i].name, before[j].name) == 0 &&
          after[i].mtime == before[j].mtime &&
          after[i].size == before[j].size) {
        existed = 1;
        break;
      }
    }
    if (!existed) {
      struct TransferFiles *tf = (struct TransferFiles *)AllocMem(
          sizeof(struct TransferFiles), MEMF_CLEAR);
      if (tf != NULL) {
        snprintf(tf->Filnamn, sizeof(tf->Filnamn), "%s%s%s",
                 dir,
                 (dir[0] && dir[strlen(dir) - 1] != '/' && dir[strlen(dir) - 1] != ':') ? "/" : "",
                 after[i].name);
        {
          size_t plen = strlen(tf->Filnamn);
          if (plen >= sizeof(tf->path)) plen = sizeof(tf->path) - 1;
          memcpy(tf->path, tf->Filnamn, plen);
          tf->path[plen] = '\0';
        }
        tf->sucess = 1;
        tf->cps = (long)(after[i].size / elapsed);
        if (Servermem != NULL && g_userDataSlot >= 0) {
          Servermem->userData[g_userDataSlot].uploadbytes += (long)after[i].size;
        }
        AddTail((struct List *)&tf_list, (struct Node *)tf);
        received++;
      }
    }
  }

  free(before);
  free(after);

  if (ret != 0 || received == 0) {
    return 1;
  }
  return 0;
}

#endif /* !NIKOM_AMIGA */
