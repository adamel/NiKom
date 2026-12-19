#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "NiKomStr.h"
#include "NiKomLib.h"
#include "NiKomNodeCommon.h"
#include "NiKomList.h"
#include "Nodes.h"
#include "NiKomFuncs.h"
#include "Terminal.h"
#include "BasicIO.h"
#include "Languages.h"
#include "InfoFiles.h"
#include "NewUser.h"
#include "KOM.h"
#include "UserDataUtils.h"
#include "UserMessageUtils.h"
#include "UserNotificationHooks.h"
#include "Logging.h"
#include "PlatformDOS.h"
#include "PlatformExec.h"
#include "PlatformIPC.h"
#include "PlatformIO.h"
#include "PlatformCLI.h"
#include "PlatformRexx.h"
#include "PlatformString.h"

/* Server lifecycle entry points (compiled with -DNIKOM_DAEMON_EMBEDDED). */
void NiKServerStartup(void);
void NiKServerRunLoop(void);
void NiKServerShutdown(void);
void cleanup(int exitCode, char *errorMsg);

static int handleFidoCLI(const char *cmd, char *resp, size_t respSize) {
  int conf = 0, lowtext = 0, res = 0;
  if (strcmp(cmd, "UPDATEFIDO") == 0) {
    Matrix2NiKom();
    UpdateAllFidoConf();
    snprintf(resp, respSize, "OK 0\n");
    return 1;
  }
  if (strncmp(cmd, "RESCANCONF ", 11) == 0 && sscanf(cmd + 11, "%d", &conf) == 1) {
    ReScanFidoConf(NULL, conf);
    snprintf(resp, respSize, "OK 0\n");
    return 1;
  }
  if (strcmp(cmd, "RESCANALLCONF") == 0) {
    ReScanAllFidoConf();
    snprintf(resp, respSize, "OK 0\n");
    return 1;
  }
  if (strncmp(cmd, "RENUMBERCONF ", 13) == 0 &&
      sscanf(cmd + 13, "%d %d", &conf, &lowtext) == 2) {
    res = ReNumberConf(NULL, conf, lowtext);
    snprintf(resp, respSize, "OK %d\n", res);
    return 1;
  }
  if (strncmp(cmd, "INITCOMMENTS ", 13) == 0 && sscanf(cmd + 13, "%d", &conf) == 1) {
    res = FidoInitComments(conf);
    snprintf(resp, respSize, "OK %d\n", res);
    return 1;
  }
  return 0;
}

extern struct System *Servermem;
extern NIKOM_TLS struct Inloggning Statstr;
extern NIKOM_TLS struct MinList aliaslist;
extern NIKOM_TLS struct MinList edit_list;
extern NIKOM_TLS struct Header readhead, sparhead;
extern NIKOM_TLS char commandhistory[];
extern NIKOM_TLS char inmat[];
extern NIKOM_TLS char *argument;
extern NIKOM_TLS int nodnr, nodestate;
extern NIKOM_TLS int mote2, area2, radcnt, rad, nu_skrivs;
extern NIKOM_TLS int senast_text_typ, senast_text_nr, senast_text_mote;
extern NIKOM_TLS int senast_brev_nr, senast_brev_anv;
extern NIKOM_TLS long logintime;

/* Node-level globals normally defined in NiKomCon.c / NiKomSer.c / IO. */
NIKOM_TLS int inloggad = -1;
NIKOM_TLS int g_userDataSlot = -1;
NIKOM_TLS int ysize = 0, xsize = 0;
NIKOM_TLS int rxlinecount = 0, buftkn = 0, connectbps = 57600;
NIKOM_TLS char outbuffer[1200], nodid[20];
NIKOM_TLS struct User g_preLoginUserData;
NIKOM_TLS struct UnreadTexts g_newUserUnreadTexts;
struct Window *NiKwind = NULL;
char rexxportnamn[15], nikomnodeportnamn[15];

static volatile sig_atomic_t g_stopDaemon = 0;

static void handleSignal(int sig) {
  (void)sig;
  g_stopDaemon = 1;
}

static void freealiasmem(void) {
  struct Alias *pekare;
  while ((pekare = (struct Alias *)RemHead((struct List *)&aliaslist)) != NULL) {
    FreeMem(pekare, sizeof(struct Alias));
  }
}

static int openListenSocket(const char *bindAddr, int port) {
  char hostBuf[256];
  char portBuf[16];
  const char *host = bindAddr;
  size_t len;
  struct addrinfo hints, *res = NULL, *ai;
  int fd = -1;
  int opt = 1;
  int gai;

  len = strlen(bindAddr);
  if (len >= 2 && bindAddr[0] == '[' && bindAddr[len - 1] == ']') {
    if (len - 2 >= sizeof(hostBuf)) {
      fprintf(stderr, "nikomd: invalid bind address '%s'\n", bindAddr);
      return -1;
    }
    memcpy(hostBuf, bindAddr + 1, len - 2);
    hostBuf[len - 2] = '\0';
    host = hostBuf;
  }

  snprintf(portBuf, sizeof(portBuf), "%d", port);
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_NUMERICHOST | AI_PASSIVE;

  gai = getaddrinfo(host, portBuf, &hints, &res);
  if (gai != 0) {
    fprintf(stderr, "nikomd: invalid bind address '%s': %s\n",
            bindAddr, gai_strerror(gai));
    return -1;
  }

  for (ai = res; ai != NULL; ai = ai->ai_next) {
    fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (fd < 0) {
      continue;
    }
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    if (ai->ai_family == AF_INET6) {
      struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)ai->ai_addr;
      int v6only = IN6_IS_ADDR_UNSPECIFIED(&sin6->sin6_addr) ? 0 : 1;
      setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &v6only, sizeof(v6only));
    }
    if (bind(fd, ai->ai_addr, ai->ai_addrlen) == 0 && listen(fd, 16) == 0) {
      break;
    }
    perror("bind/listen");
    close(fd);
    fd = -1;
  }

  freeaddrinfo(res);
  return fd;
}

static void writeAllFd(int fd, const char *buf, size_t len) {
  size_t off = 0;
  while (off < len) {
    ssize_t n = write(fd, buf + off, len - off);
    if (n <= 0) {
      break;
    }
    off += (size_t)n;
  }
}

struct RexxCLIJob {
  int clientFd;
  char cmd[1024];
};

static void *rexxCLIThreadMain(void *arg) {
  struct RexxCLIJob *job = (struct RexxCLIJob *)arg;
  const char *p = job->cmd + 8;
  const char *space;
  char script[1024];
  const char *argStr = "";
  size_t slen;
  int rc = 0, res;
  char hdr[1100];

  while (*p == ' ' || *p == '\t') {
    p++;
  }
  if (*p == '\0') {
    strcpy(hdr, "E:usage: RUNREXX <script> [args...]\n");
    writeAllFd(job->clientFd, hdr, strlen(hdr));
    close(job->clientFd);
    free(job);
    return NULL;
  }
  space = p;
  while (*space != '\0' && *space != ' ' && *space != '\t') {
    space++;
  }
  slen = (size_t)(space - p);
  if (slen >= sizeof(script)) {
    slen = sizeof(script) - 1;
  }
  memcpy(script, p, slen);
  script[slen] = '\0';
  while (*space == ' ' || *space == '\t') {
    space++;
  }
  if (*space != '\0') {
    argStr = space;
  }

  res = PlatformRexxRunScriptCLI(script, argStr, &rc, job->clientFd);
  if (res < 0) {
    if (res == -1) {
      snprintf(hdr, sizeof(hdr), "E:could not open or run '%s'\n", script);
    } else {
      snprintf(hdr, sizeof(hdr), "E:REXX error %d (rc=%d)\n", -res, rc);
    }
    writeAllFd(job->clientFd, hdr, strlen(hdr));
  } else {
    snprintf(hdr, sizeof(hdr), "R:%d\n", rc);
    writeAllFd(job->clientFd, hdr, strlen(hdr));
  }
  PlatformRexxThreadCleanup();
  close(job->clientFd);
  free(job);
  return NULL;
}

static int handleRexxCLI(const char *cmd, int clientFd) {
  struct RexxCLIJob *job = (struct RexxCLIJob *)malloc(sizeof(*job));
  pthread_t th;

  if (job == NULL) {
    const char *err = "E:out of memory\n";
    writeAllFd(clientFd, err, strlen(err));
    close(clientFd);
    return 1;
  }
  job->clientFd = clientFd;
  strncpy(job->cmd, cmd, sizeof(job->cmd) - 1);
  job->cmd[sizeof(job->cmd) - 1] = '\0';
  if (pthread_create(&th, NULL, rexxCLIThreadMain, job) == 0) {
    pthread_detach(th);
  } else {
    const char *err = "E:failed to start REXX thread\n";
    writeAllFd(clientFd, err, strlen(err));
    close(clientFd);
    free(job);
  }
  return 1;
}

static void *serverThreadMain(void *arg) {
  (void)arg;
  NiKServerRunLoop();
  return NULL;
}

static void *nodeThreadMain(void *arg) {
  int clientFd = *(int *)arg;
  int going, forsok, newUser, tmpUserId;
  long tid;
  char tellstr[100];

  free(arg);

  /* Reset per-node state for this session. */
  nodnr = -1;
  nodestate = 0;
  inloggad = -1;
  g_userDataSlot = -1;
  mote2 = -1;
  area2 = 0;
  radcnt = 0;
  rad = 0;
  nu_skrivs = 0;
  buftkn = 0;
  rxlinecount = 0;
  senast_text_typ = 0;
  senast_text_nr = -1;
  senast_text_mote = -1;
  senast_brev_nr = -1;
  senast_brev_anv = -1;
  argument = "";
  memset(&Statstr, 0, sizeof(Statstr));
  memset(&g_preLoginUserData, 0, sizeof(g_preLoginUserData));
  memset(&g_newUserUnreadTexts, 0, sizeof(g_newUserUnreadTexts));
  memset(commandhistory, 0, 1024);
  NewList((struct List *)&aliaslist);
  NewList((struct List *)&edit_list);

  PlatformIOSetClientFd(clientFd, 1);
  if (!initnode(NODSER)) {
    close(clientFd);
    return NULL;
  }
  PlatformIPCRegisterNode(nodnr, &nodestate);
  if (!OpenIO(NULL)) {
    PlatformIPCUnregisterNode(nodnr);
  shutdownnode(NODSER);
    close(clientFd);
    return NULL;
  }

  strcpy(Servermem->nodeInfo[nodnr].nodeIdStr, "TELNET");
  Servermem->nodeInfo[nodnr].connectBps = 57600;
  Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);

  if (Servermem->cfg->ar.preinlogg) {
    sendautorexx(Servermem->cfg->ar.preinlogg);
  }
  sendfile("NiKom:Texter/Login.txt");
  going = TRUE;
  newUser = FALSE;
  tmpUserId = -1;
  while (going && !ImmediateLogout() && !ConnectionLost()) {
    Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);
    SendStringNoBrk("\r\nName: ");
    getstring(EKO, 40, NULL);
    if (ImmediateLogout() || ConnectionLost()) {
      goto done;
    }
    if (Servermem->cfg->ny[0] && !stricmp(inmat, Servermem->cfg->ny)) {
      tmpUserId = RegisterNewUser(&g_preLoginUserData);
      if (tmpUserId < 0) {
        goto done;
      }
      newUser = TRUE;
      going = FALSE;
    } else if ((tmpUserId = parsenamn(inmat)) >= 0) {
      if (!ReadUser(tmpUserId, &g_preLoginUserData)) {
        goto done;
      }
      forsok = 2;
      while (forsok && !ImmediateLogout() && !ConnectionLost()) {
        SendStringNoBrk("\r\nPassword: ");
        if (g_preLoginUserData.flaggor & STAREKOFLAG) {
          getstring(STAREKO, 15, NULL);
        } else {
          getstring(EJEKO, 15, NULL);
        }
        if (ImmediateLogout() || ConnectionLost()) {
          goto done;
        }
        if (CheckPassword(inmat, g_preLoginUserData.losen)) {
          forsok = 0;
          going = FALSE;
        } else {
          forsok--;
        }
      }
    } else if (tmpUserId == -1) {
      SendStringNoBrk("\r\nNo such user\r\n");
    }
  }

  if (going || tmpUserId < 0) {
    goto done;
  }

  inloggad = tmpUserId;
  Servermem->nodeInfo[nodnr].userLoggedIn = inloggad;
  switch (AllocateUserDataSlot(nodnr, inloggad)) {
  case 0:
    LogEvent(SYSTEM_LOG, ERROR, "Can't allocate userDataSlot for user %d", inloggad);
    goto done;
  case 1:
    break;
  case 2:
    memcpy(&Servermem->userData[Servermem->nodeInfo[nodnr].userDataSlot],
           &g_preLoginUserData, sizeof(struct User));
    if (newUser) {
      memcpy(&Servermem->unreadTexts[Servermem->nodeInfo[nodnr].userDataSlot],
             &g_newUserUnreadTexts, sizeof(struct UnreadTexts));
    } else if (!ReadUnreadTexts(
                   &Servermem->unreadTexts[Servermem->nodeInfo[nodnr].userDataSlot],
                   inloggad)) {
      LogEvent(SYSTEM_LOG, ERROR, "Can't read unread text info for user %d", inloggad);
      goto done;
    }
    break;
  }
  g_userDataSlot = Servermem->nodeInfo[nodnr].userDataSlot;
  Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);

  connection();

  if (Servermem->cfg->logmask & LOG_UTLOGG) {
    LogEvent(USAGE_LOG, INFO, "%s logged out from node %d (%d written, %d read)",
             getusername(inloggad), nodnr, Statstr.write, Statstr.read);
  }
  if (ConnectionLost()) {
    if (Servermem->cfg->ar.cardropped) {
      sendautorexx(Servermem->cfg->ar.cardropped);
    }
  } else {
    if (nodestate & NIKSTATE_AUTOLOGOUT) {
      SendString("\n\n\r*** %s ***\n\n\r", CATSTR(MSG_KOM_AUTO_LOGOUT));
    } else if (nodestate & NIKSTATE_INACTIVITY) {
      SendString("\n\n\r*** %s ***\n\n\r", CATSTR(MSG_KOM_INACTIVITY_LOGOUT));
    }
    displaysay();
    if (Servermem->cfg->ar.utlogg) {
      sendautorexx(Servermem->cfg->ar.utlogg);
    }
    SendInfoFile("Logout.txt", 0);
  }
  sprintf(tellstr, "%d", nodnr);
  SendUserMessage(inloggad, -1, tellstr, NIK_MESSAGETYPE_LOGOUT);

  Servermem->nodeInfo[nodnr].userLoggedIn = -1;
  Servermem->nodeInfo[nodnr].action = 0;
  time(&tid);
  CURRENT_USER->senast_in = tid;
  CURRENT_USER->tot_tid += (tid - logintime);
  CURRENT_USER->loggin++;
  Servermem->info.inloggningar++;
  CURRENT_USER->defarea = area2;
  WriteUser(inloggad, CURRENT_USER, FALSE);
  WriteUnreadTexts(CUR_USER_UNREAD, inloggad);
  ReleaseUserDataSlot(nodnr);
  inloggad = -1;
  g_userDataSlot = -1;
  writesenaste();

done:
  PlatformRexxThreadCleanup();
  freealiasmem();
  freeeditlist();
  CloseIO();
  if (PlatformIOGetClientFd() >= 0) {
    close(PlatformIOGetClientFd());
  }
  PlatformIPCUnregisterNode(nodnr);
  shutdownnode(NODSER);
  return NULL;
}

int main(int argc, char **argv) {
  int i, port = 2323, listenFd, cliFd = -1, opt = 1;
  const char *bindAddr = "0.0.0.0";
  const char *sockPath = NULL;
  struct sockaddr_in addr;
  struct sigaction sa;
  pthread_t serverThread;

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
      NiKomSetRootDir(argv[++i]);
    } else if (strcmp(argv[i], "--tmp") == 0 && i + 1 < argc) {
      NiKomSetTmpDir(argv[++i]);
    } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
      port = atoi(argv[++i]);
    } else if (strcmp(argv[i], "--bind") == 0 && i + 1 < argc) {
      bindAddr = argv[++i];
    } else if (strcmp(argv[i], "--socket") == 0 && i + 1 < argc) {
      sockPath = argv[++i];
    } else if (strcmp(argv[i], "--no-stderr-log") == 0) {
      LogSetStderr(0);
    } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
      printf("Usage: %s [options]\n"
             "  --root <dir>     NiKom root directory (default: $NIKOM_ROOT or .)\n"
             "  --tmp <dir>      Temporary directory for T:/RAM: (default: $NIKOM_TMP or /tmp)\n"
             "  --port <port>    TCP Telnet listen port (default: 2323)\n"
             "  --bind <addr>    IPv4 bind address (default: 0.0.0.0)\n"
             "  --socket <path>  Unix domain socket path for CLI tools\n"
             "  --no-stderr-log  Disable mirroring NiKom log messages to stderr\n"
             "  --help, -h       Show this help message\n", argv[0]);
      return 0;
    }
  }

  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = handleSignal;
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);
  signal(SIGPIPE, SIG_IGN);

  NiKServerStartup();
  PlatformRexxInit();
  if (pthread_create(&serverThread, NULL, serverThreadMain, NULL) != 0) {
    fprintf(stderr, "nikomd: failed to start server thread\n");
    return 1;
  }

  (void)addr;
  (void)opt;
  listenFd = openListenSocket(bindAddr, port);
  if (listenFd < 0) {
    PlatformIPCShutdown();
    pthread_join(serverThread, NULL);
    return 1;
  }

  if (sockPath != NULL) {
    PlatformCLISetFidoHandler(handleFidoCLI);
    PlatformCLISetRexxHandler(handleRexxCLI);
    cliFd = PlatformCLIOpenListener(sockPath);
    if (cliFd >= 0) {
      printf("nikomd CLI socket listening on %s\n", sockPath);
    } else {
      fprintf(stderr, "nikomd: warning: could not open CLI socket '%s'\n", sockPath);
    }
  }

  printf("nikomd listening on %s:%d\n", bindAddr, port);
  fflush(stdout);

  while (!g_stopDaemon) {
    struct pollfd pfds[2];
    int nfds = 1, pr;
    pfds[0].fd = listenFd;
    pfds[0].events = POLLIN;
    pfds[0].revents = 0;
    if (cliFd >= 0) {
      pfds[1].fd = cliFd;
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
    if (cliFd >= 0 && (pfds[1].revents & POLLIN)) {
      int reqStop = 0;
      PlatformCLIHandleClient(cliFd, Servermem, &reqStop);
      if (reqStop) {
        g_stopDaemon = 1;
        break;
      }
    }
    if (pfds[0].revents & POLLIN) {
      int clientFd = accept(listenFd, NULL, NULL);
      if (clientFd >= 0) {
        int *fdArg = (int *)malloc(sizeof(int));
        pthread_t nodeThread;
        if (fdArg != NULL) {
          *fdArg = clientFd;
          if (pthread_create(&nodeThread, NULL, nodeThreadMain, fdArg) == 0) {
            pthread_detach(nodeThread);
          } else {
            free(fdArg);
            close(clientFd);
          }
        } else {
          close(clientFd);
        }
      }
    }
  }

  printf("nikomd shutting down...\n");
  fflush(stdout);
  PlatformCLICloseListener(cliFd, sockPath);
  close(listenFd);
  PlatformIPCShutdown();
  pthread_join(serverThread, NULL);
  NiKServerShutdown();
  return 0;
}

#endif /* !NIKOM_AMIGA */
