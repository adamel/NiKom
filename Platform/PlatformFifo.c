#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 600
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif

#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include "BasicIO.h"
#include "Fifo.h"
#include "Logging.h"
#include "NiKomFuncs.h"
#include "PlatformIO.h"
#include "PlatformRexx.h"
#include "Terminal.h"

extern char **environ;
extern NIKOM_TLS int inloggad;
extern NIKOM_TLS int nodnr;

static pthread_mutex_t g_ptyOpenMutex = PTHREAD_MUTEX_INITIALIZER;

static int openPtyMaster(char *slavePath, size_t slaveSize) {
  int masterFd;
  const char *name;

  pthread_mutex_lock(&g_ptyOpenMutex);
  masterFd = posix_openpt(O_RDWR | O_NOCTTY);
  if (masterFd < 0) {
    pthread_mutex_unlock(&g_ptyOpenMutex);
    return -1;
  }
  (void)fcntl(masterFd, F_SETFD, FD_CLOEXEC);
  if (grantpt(masterFd) != 0 || unlockpt(masterFd) != 0 ||
      (name = ptsname(masterFd)) == NULL ||
      strlen(name) >= slaveSize) {
    close(masterFd);
    pthread_mutex_unlock(&g_ptyOpenMutex);
    return -1;
  }
  strcpy(slavePath, name);
  pthread_mutex_unlock(&g_ptyOpenMutex);
  return masterFd;
}

static void writeAllPty(int fd, const char *buf, size_t len) {
  size_t off = 0;
  while (off < len) {
    ssize_t n = write(fd, buf + off, len - off);
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      break;
    }
    if (n == 0) {
      break;
    }
    off += (size_t)n;
  }
}

void ExecFifo(char *command, int cooked) {
  char slavePath[128];
  int masterFd, clientFd, nfds, going = 1, status = 0;
  pid_t pid;
  struct winsize ws;
  struct pollfd pfds[2];
  char buf[512];

  if (command == NULL || command[0] == '\0') {
    return;
  }

  {
    char *delOut = NULL;
    size_t delLen = 0;
    if (PlatformRexxTryRunDelete(command, &delOut, &delLen)) {
      SendString("\n\n\r");
      if (delOut != NULL && delLen > 0) {
        size_t i;
        for (i = 0; i < delLen; i++) {
          if (delOut[i] == '\n') {
            putstring("\r\n", 2, 0);
          } else {
            putstring(&delOut[i], 1, 0);
          }
        }
      }
      free(delOut);
      return;
    }
  }

  masterFd = openPtyMaster(slavePath, sizeof(slavePath));
  if (masterFd < 0) {
    char errBuf[128];
    int savedErr = errno;
    errBuf[0] = '\0';
    (void)strerror_r(savedErr, errBuf, sizeof(errBuf));
    LogEvent(SYSTEM_LOG, ERROR, "ExecFifo: could not allocate PTY for '%s': %s (%d)",
             command, errBuf[0] ? errBuf : "error", savedErr);
    return;
  }

  memset(&ws, 0, sizeof(ws));
  ws.ws_col = 80;
  ws.ws_row = 24;
  (void)ioctl(masterFd, TIOCSWINSZ, &ws);

  {
    char **childEnv = environ;
    char **allocEnv = NULL;
    static char defaultTerm[] = "TERM=xterm";
    char *shArgv[4];

    if (getenv("TERM") == NULL && environ != NULL) {
      size_t envCnt = 0, ei;
      while (environ[envCnt] != NULL) {
        envCnt++;
      }
      allocEnv = (char **)malloc((envCnt + 2) * sizeof(char *));
      if (allocEnv != NULL) {
        for (ei = 0; ei < envCnt; ei++) {
          allocEnv[ei] = environ[ei];
        }
        allocEnv[envCnt] = defaultTerm;
        allocEnv[envCnt + 1] = NULL;
        childEnv = allocEnv;
      }
    }
    shArgv[0] = "sh";
    shArgv[1] = "-c";
    shArgv[2] = command;
    shArgv[3] = NULL;

    pid = fork();
    if (pid < 0) {
      char errBuf[128];
      int savedErr = errno;
      free(allocEnv);
      errBuf[0] = '\0';
      (void)strerror_r(savedErr, errBuf, sizeof(errBuf));
      LogEvent(SYSTEM_LOG, ERROR, "ExecFifo: fork failed for '%s': %s (%d)",
               command, errBuf[0] ? errBuf : "error", savedErr);
      close(masterFd);
      return;
    }

    if (pid == 0) {
      int slaveFd, fd;
      struct termios tio;
      sigset_t empty;
      long maxFd = sysconf(_SC_OPEN_MAX);

      if (maxFd < 256 || maxFd > 4096) {
        maxFd = 1024;
      }
      setsid();
      slaveFd = open(slavePath, O_RDWR);
      if (slaveFd < 0) {
        _exit(126);
      }
#ifdef TIOCSCTTY
      (void)ioctl(slaveFd, TIOCSCTTY, 0);
#endif
      (void)ioctl(slaveFd, TIOCSWINSZ, &ws);
      if (tcgetattr(slaveFd, &tio) == 0) {
        if (!cooked) {
          tio.c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | PARMRK | ISTRIP |
                                     INLCR | IGNCR | ICRNL | IXON);
          tio.c_oflag &= (tcflag_t)~OPOST;
          tio.c_lflag &= (tcflag_t)~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
          tio.c_cflag &= (tcflag_t)~(CSIZE | PARENB);
          tio.c_cflag |= CS8;
          tio.c_cc[VMIN] = 1;
          tio.c_cc[VTIME] = 0;
        } else {
          tio.c_iflag |= ICRNL;
          tio.c_oflag |= (OPOST | ONLCR);
          tio.c_lflag |= (ICANON | ECHO | ECHOE | ISIG);
        }
        (void)tcsetattr(slaveFd, TCSANOW, &tio);
      }

      (void)dup2(slaveFd, STDIN_FILENO);
      (void)dup2(slaveFd, STDOUT_FILENO);
      (void)dup2(slaveFd, STDERR_FILENO);
      for (fd = 3; fd < (int)maxFd; fd++) {
        close(fd);
      }

      sigemptyset(&empty);
      sigprocmask(SIG_SETMASK, &empty, NULL);
      signal(SIGINT, SIG_DFL);
      signal(SIGTERM, SIG_DFL);
      signal(SIGHUP, SIG_DFL);
      signal(SIGPIPE, SIG_DFL);
      signal(SIGCHLD, SIG_DFL);

      execve("/bin/sh", shArgv, childEnv);
      _exit(127);
    }
    free(allocEnv);
  }

  SendString("\n\n\r");
  StopHeartBeat();
  SetCharacterSetPassthrough(1);
  clientFd = PlatformIOGetClientFd();

  while (going) {
    int pr;
    if (ImmediateLogout() || ConnectionLost()) {
      break;
    }
    while (going) {
      char ch = 0;
      int tr = PlatformIOTryReadChar(&ch);
      if (tr < 0) {
        going = 0;
        break;
      }
      if (tr == 0) {
        break;
      }
      writeAllPty(masterFd, &ch, 1);
    }
    if (!going) {
      break;
    }

    pfds[0].fd = masterFd;
    pfds[0].events = POLLIN;
    pfds[0].revents = 0;
    nfds = 1;
    if (clientFd >= 0) {
      pfds[1].fd = clientFd;
      pfds[1].events = POLLIN;
      pfds[1].revents = 0;
      nfds = 2;
    }

    pr = poll(pfds, (nfds_t)nfds, 250);
    if (pr < 0) {
      if (errno == EINTR) {
        continue;
      }
      break;
    }
    if (pr == 0) {
      continue;
    }

    if (pfds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
      ssize_t n = read(masterFd, buf, sizeof(buf));
      if (n <= 0) {
        going = 0;
      } else {
        putstring(buf, (int)n, 0);
      }
    }

    if (going && nfds == 2 && (pfds[1].revents & (POLLIN | POLLHUP | POLLERR))) {
      for (;;) {
        char ch = 0;
        int tr = PlatformIOTryReadChar(&ch);
        if (tr < 0) {
          going = 0;
          break;
        }
        if (tr == 0) {
          break;
        }
        writeAllPty(masterFd, &ch, 1);
      }
    }
  }

  if (ImmediateLogout() || ConnectionLost()) {
    kill(-pid, SIGHUP);
    kill(-pid, SIGINT);
  }
  close(masterFd);

  if (waitpid(pid, &status, WNOHANG) == 0) {
    if (ImmediateLogout() || ConnectionLost()) {
      usleep(100000);
      if (waitpid(pid, &status, WNOHANG) == 0) {
        kill(-pid, SIGKILL);
        (void)waitpid(pid, &status, 0);
      }
    } else {
      (void)waitpid(pid, &status, 0);
    }
  }

  SetCharacterSetPassthrough(0);
  StartHeartBeat(TRUE);
}

#endif /* !NIKOM_AMIGA */
