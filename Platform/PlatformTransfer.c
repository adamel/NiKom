#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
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

extern struct System *Servermem;
extern NIKOM_TLS int inloggad;
extern NIKOM_TLS int nodnr;
extern NIKOM_TLS int g_userDataSlot;

NIKOM_TLS struct MinList tf_list;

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
  (void)fcntl(toChild[0], F_SETFD, FD_CLOEXEC);
  (void)fcntl(toChild[1], F_SETFD, FD_CLOEXEC);
  if (pipe(fromChild) < 0) {
    close(toChild[0]);
    close(toChild[1]);
    return 2;
  }
  (void)fcntl(fromChild[0], F_SETFD, FD_CLOEXEC);
  (void)fcntl(fromChild[1], F_SETFD, FD_CLOEXEC);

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
    int fd, nullFd;
    sigset_t empty;
    long maxFd = sysconf(_SC_OPEN_MAX);
    if (maxFd < 256 || maxFd > 4096) {
      maxFd = 1024;
    }
    if (workDir != NULL && workDir[0] != '\0') {
      if (chdir(workDir) != 0) {
        _exit(126);
      }
    }
    (void)dup2(toChild[0], STDIN_FILENO);
    (void)dup2(fromChild[1], STDOUT_FILENO);
    nullFd = open("/dev/null", O_WRONLY);
    if (nullFd >= 0) {
      (void)dup2(nullFd, STDERR_FILENO);
      if (nullFd > STDERR_FILENO) close(nullFd);
    }
    for (fd = 3; fd < (int)maxFd; fd++) {
      close(fd);
    }
    sigemptyset(&empty);
    sigprocmask(SIG_SETMASK, &empty, NULL);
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
        if (Servermem != NULL && Servermem->cfg != NULL &&
            (Servermem->cfg->logmask & LOG_SENDFILE)) {
          LogEvent(USAGE_LOG, INFO, "Skickar filen %s till %s",
                   tf->path, getusername(inloggad));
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
  char stageDir[1060];
  DIR *sdir;
  struct dirent *ent;
  int ret, received = 0;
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

  if (snprintf(stageDir, sizeof(stageDir), "%s/.nikom_rz_XXXXXX", resolvedDir) >=
          (int)sizeof(stageDir) ||
      mkdtemp(stageDir) == NULL) {
    LogEvent(SYSTEM_LOG, ERROR, "recbinfile: could not create staging directory in '%s'", dir);
    return 2;
  }

  if (Servermem != NULL && Servermem->cfg != NULL && Servermem->cfg->ar.preup2) {
    sendautorexx(Servermem->cfg->ar.preup2);
  }

  argv[0] = "rz";
  argv[1] = "--zmodem";
  argv[2] = "--quiet";
  argv[3] = "--restricted";
  argv[4] = "--overwrite";
  argv[5] = NULL;

  puttekn("\r\nReady to receive via ZMODEM (Ctrl-X to abort)...\r\n", -1);
  t0 = time(NULL);
  ret = runZmodemBridge(argv, stageDir);
  elapsed = time(NULL) - t0;
  if (elapsed < 1) elapsed = 1;

  sdir = opendir(stageDir);
  if (sdir != NULL) {
    while ((ent = readdir(sdir)) != NULL) {
      char stageFile[1340], finalFile[1340];
      struct stat st;
      struct TransferFiles *tf;

      if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
        continue;
      }
      if (snprintf(stageFile, sizeof(stageFile), "%s/%s", stageDir, ent->d_name) >=
          (int)sizeof(stageFile)) {
        continue;
      }
      if (stat(stageFile, &st) != 0 || !S_ISREG(st.st_mode)) {
        (void)unlink(stageFile);
        continue;
      }
      if (snprintf(finalFile, sizeof(finalFile), "%s/%s", resolvedDir, ent->d_name) >=
              (int)sizeof(finalFile) ||
          rename(stageFile, finalFile) != 0) {
        (void)unlink(stageFile);
        continue;
      }
      tf = (struct TransferFiles *)AllocMem(sizeof(struct TransferFiles), MEMF_CLEAR);
      if (tf != NULL) {
        size_t plen;
        snprintf(tf->Filnamn, sizeof(tf->Filnamn), "%s%s%s",
                 dir,
                 (dir[0] && dir[strlen(dir) - 1] != '/' && dir[strlen(dir) - 1] != ':') ? "/" : "",
                 ent->d_name);
        plen = strlen(tf->Filnamn);
        if (plen >= sizeof(tf->path)) plen = sizeof(tf->path) - 1;
        memcpy(tf->path, tf->Filnamn, plen);
        tf->path[plen] = '\0';
        tf->sucess = 1;
        tf->cps = (long)(st.st_size / elapsed);
        if (Servermem != NULL && g_userDataSlot >= 0) {
          Servermem->userData[g_userDataSlot].uploadbytes += (long)st.st_size;
        }
        if (Servermem != NULL && Servermem->cfg != NULL &&
            (Servermem->cfg->logmask & LOG_RECFILE)) {
          LogEvent(USAGE_LOG, INFO, "Tog emot filen %s från %s",
                   tf->Filnamn, getusername(inloggad));
        }
        AddTail((struct List *)&tf_list, (struct Node *)tf);
        received++;
      } else {
        (void)unlink(finalFile);
      }
    }
    closedir(sdir);
  }
  (void)rmdir(stageDir);

  if (Servermem != NULL && Servermem->cfg != NULL && Servermem->cfg->ar.postup2) {
    sendautorexx(Servermem->cfg->ar.postup2);
  }

  if (ret != 0 || received == 0) {
    return 1;
  }
  return 0;
}

#endif /* !NIKOM_AMIGA */
