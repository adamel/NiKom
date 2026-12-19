#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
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
#include "PlatformSync.h"

/* Server lifecycle entry points (compiled with -DNIKOM_DAEMON_EMBEDDED). */
void NiKServerStartup(void);
void NiKServerRunLoop(void);
void NiKServerShutdown(void);
void cleanup(int exitCode, char *errorMsg);

static int handleFidoCLI(const char *cmd, char *resp, size_t respSize) {
  int conf = 0, lowtext = 0, res = 0;
  if (strcmp(cmd, "UPDATEFIDO") == 0) {
    NiKForbid();
    Matrix2NiKom();
    UpdateAllFidoConf();
    NiKPermit();
    snprintf(resp, respSize, "OK 0\n");
    return 1;
  }
  if (strncmp(cmd, "RESCANCONF ", 11) == 0 && sscanf(cmd + 11, "%d", &conf) == 1) {
    NiKForbid();
    ReScanFidoConf(NULL, conf);
    NiKPermit();
    snprintf(resp, respSize, "OK 0\n");
    return 1;
  }
  if (strcmp(cmd, "RESCANALLCONF") == 0) {
    NiKForbid();
    ReScanAllFidoConf();
    NiKPermit();
    snprintf(resp, respSize, "OK 0\n");
    return 1;
  }
  if (strncmp(cmd, "RENUMBERCONF ", 13) == 0 &&
      sscanf(cmd + 13, "%d %d", &conf, &lowtext) == 2) {
    NiKForbid();
    res = ReNumberConf(NULL, conf, lowtext);
    NiKPermit();
    snprintf(resp, respSize, "OK %d\n", res);
    return 1;
  }
  if (strncmp(cmd, "INITCOMMENTS ", 13) == 0 && sscanf(cmd + 13, "%d", &conf) == 1) {
    NiKForbid();
    res = FidoInitComments(conf);
    NiKPermit();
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
extern NIKOM_TLS char commandhistory[10][1025];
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

struct ActiveWorker {
  pthread_t thread;
  int clientFd;
  int finished;
  struct ActiveWorker *next;
};

static pthread_mutex_t g_workersMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_workersCond = PTHREAD_COND_INITIALIZER;
static struct ActiveWorker *g_workers = NULL;

static volatile sig_atomic_t g_stopDaemon = 0;
static int g_wakeupPipe[2] = { -1, -1 };

static void wakeMainLoop(void) {
  if (g_wakeupPipe[1] >= 0) {
    char b = 'x';
    (void)write(g_wakeupPipe[1], &b, 1);
  }
}

static void requestDaemonStop(void) {
  g_stopDaemon = 1;
  wakeMainLoop();
}

static void *signalThreadMain(void *arg) {
  sigset_t *set = (sigset_t *)arg;
  int sig = 0;
  if (sigwait(set, &sig) == 0) {
    requestDaemonStop();
  }
  return NULL;
}

static void markWorkerFinished(struct ActiveWorker *w) {
  pthread_mutex_lock(&g_workersMutex);
  w->clientFd = -1;
  w->finished = 1;
  pthread_cond_broadcast(&g_workersCond);
  pthread_mutex_unlock(&g_workersMutex);
}

static void reapFinishedWorkers(void) {
  struct ActiveWorker **pp, *doneList = NULL, *it;

  pthread_mutex_lock(&g_workersMutex);
  pp = &g_workers;
  while (*pp != NULL) {
    if ((*pp)->finished) {
      struct ActiveWorker *cur = *pp;
      *pp = cur->next;
      cur->next = doneList;
      doneList = cur;
    } else {
      pp = &(*pp)->next;
    }
  }
  pthread_mutex_unlock(&g_workersMutex);

  while (doneList != NULL) {
    it = doneList;
    doneList = it->next;
    pthread_join(it->thread, NULL);
    free(it);
  }
}

static void shutdownAndJoinAllWorkers(void) {
  int i;
  struct timespec ts;
  struct ActiveWorker *it;

  for (i = 0; i < MAXNOD; i++) {
    PlatformIPCSetNodeState(i, NIKSTATE_AUTOLOGOUT);
  }

  pthread_mutex_lock(&g_workersMutex);
  if (g_workers != NULL) {
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += 300000000L;
    if (ts.tv_nsec >= 1000000000L) {
      ts.tv_sec += 1;
      ts.tv_nsec -= 1000000000L;
    }
    while (g_workers != NULL) {
      int anyRunning = 0;
      for (it = g_workers; it != NULL; it = it->next) {
        if (!it->finished) {
          anyRunning = 1;
          break;
        }
      }
      if (!anyRunning) {
        break;
      }
      if (pthread_cond_timedwait(&g_workersCond, &g_workersMutex, &ts) == ETIMEDOUT) {
        break;
      }
    }
    for (it = g_workers; it != NULL; it = it->next) {
      if (!it->finished && it->clientFd >= 0) {
        (void)shutdown(it->clientFd, SHUT_RDWR);
      }
    }
  }
  it = g_workers;
  g_workers = NULL;
  pthread_mutex_unlock(&g_workersMutex);

  while (it != NULL) {
    struct ActiveWorker *next = it->next;
    pthread_join(it->thread, NULL);
    free(it);
    it = next;
  }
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
    (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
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
      if (n < 0 && errno == EINTR) {
        continue;
      }
      break;
    }
    off += (size_t)n;
  }
}

static int handleRexxCLI(const char *cmd, int clientFd) {
  const char *p = cmd + 8;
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
    writeAllFd(clientFd, hdr, strlen(hdr));
    close(clientFd);
    return 1;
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

  res = PlatformRexxRunScriptCLI(script, argStr, &rc, clientFd);
  if (res < 0) {
    if (res == -1) {
      snprintf(hdr, sizeof(hdr), "E:could not open or run '%s'\n", script);
    } else {
      snprintf(hdr, sizeof(hdr), "E:REXX error %d (rc=%d)\n", -res, rc);
    }
    writeAllFd(clientFd, hdr, strlen(hdr));
  } else {
    snprintf(hdr, sizeof(hdr), "R:%d\n", rc);
    writeAllFd(clientFd, hdr, strlen(hdr));
  }
  PlatformRexxThreadCleanup();
  close(clientFd);
  return 1;
}

static void *cliWorkerMain(void *arg) {
  struct ActiveWorker *worker = (struct ActiveWorker *)arg;
  int reqStop = 0;

  PlatformCLIHandleClientFd(worker->clientFd, Servermem, &reqStop);
  if (reqStop) {
    requestDaemonStop();
  }
  markWorkerFinished(worker);
  return NULL;
}

static void *serverThreadMain(void *arg) {
  (void)arg;
  NiKServerRunLoop();
  return NULL;
}

static void *nodeThreadMain(void *arg) {
  struct ActiveWorker *worker = (struct ActiveWorker *)arg;
  int clientFd = worker->clientFd;
  int going, forsok, newUser, tmpUserId, slotRes, maxTries;
  long tid;
  char tellstr[100];

  (void)fcntl(clientFd, F_SETFD, FD_CLOEXEC);

  /* Reset per-node state for this connection. */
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
  g_Catalog = NULL;
  argument = "";
  memset(&Statstr, 0, sizeof(Statstr));
  memset(&g_preLoginUserData, 0, sizeof(g_preLoginUserData));
  memset(&g_newUserUnreadTexts, 0, sizeof(g_newUserUnreadTexts));
  memset(commandhistory, 0, sizeof(commandhistory));
  NewList((struct List *)&aliaslist);
  NewList((struct List *)&edit_list);

  PlatformIOSetClientFd(clientFd, 1);
  if (!initnode(NODSER)) {
    close(clientFd);
    markWorkerFinished(worker);
    return NULL;
  }
  PlatformIPCRegisterNode(nodnr, &nodestate);
  if (!OpenIO(NULL)) {
    PlatformIPCUnregisterNode(nodnr);
    shutdownnode(NODSER);
    close(clientFd);
    markWorkerFinished(worker);
    return NULL;
  }

  {
    char cfgPath[64];
    char resolvedCfg[512];
    snprintf(cfgPath, sizeof(cfgPath), "NiKom:DatoCfg/TelNode%d.cfg", nodnr + 1);
    if (NiKomResolvePath(cfgPath, resolvedCfg, sizeof(resolvedCfg)) &&
        access(resolvedCfg, R_OK) == 0) {
      getnodeconfig(cfgPath);
    } else {
      getnodeconfig("NiKom:DatoCfg/SerNode.cfg");
    }
  }
  if (nodid[0] != '\0') {
    snprintf(Servermem->nodeInfo[nodnr].nodeIdStr,
             sizeof(Servermem->nodeInfo[nodnr].nodeIdStr), "%s", nodid);
  } else {
    strcpy(Servermem->nodeInfo[nodnr].nodeIdStr, "TELNET");
  }
  Servermem->nodeInfo[nodnr].connectBps = 57600;
  Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);

  do {
    nodestate = 0;
    inloggad = -1;
    g_userDataSlot = -1;
    mote2 = -1;
    area2 = 0;
    radcnt = 0;
    rad = 0;
    nu_skrivs = 0;
    senast_text_typ = 0;
    senast_text_nr = -1;
    senast_text_mote = -1;
    senast_brev_nr = -1;
    senast_brev_anv = -1;
    argument = "";
    memset(&Statstr, 0, sizeof(Statstr));
    memset(&g_preLoginUserData, 0, sizeof(g_preLoginUserData));
    memset(&g_newUserUnreadTexts, 0, sizeof(g_newUserUnreadTexts));
    memset(commandhistory, 0, sizeof(commandhistory));
    g_preLoginUserData.flaggor = Servermem->cfg->defaultflags;
    g_preLoginUserData.chrset = CHRS_LATIN1;
    Servermem->nodeInfo[nodnr].userLoggedIn = -2;
    Servermem->nodeInfo[nodnr].action = 0;
    Servermem->nodeInfo[nodnr].currentActivity = NULL;
    Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);
    StartHeartBeat(TRUE);

    sendfile("NiKom:Texter/Login.txt");
    if (Servermem->cfg->ar.preinlogg) {
      sendautorexx(Servermem->cfg->ar.preinlogg);
    }
    g_preLoginUserData.chrset = 0;

    maxTries = (Servermem->cfg->logintries > 0) ? Servermem->cfg->logintries : 5;
    going = 1;
    newUser = FALSE;
    tmpUserId = -1;
    while (going && going <= maxTries && !ImmediateLogout() && !ConnectionLost()) {
      Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);
      SendStringNoBrk("\r\nName: ");
      if (getstring(EKO, 40, NULL) || ImmediateLogout() || ConnectionLost()) {
        goto done;
      }
      if (Servermem->cfg->ny[0] &&
          !stricmp(inmat, Servermem->cfg->ny) &&
          !(Servermem->cfg->cfgflags & NICFG_CLOSEDBBS)) {
        tmpUserId = RegisterNewUser(&g_preLoginUserData);
        if (tmpUserId < 0) {
          goto done;
        }
        newUser = TRUE;
        going = 0;
      } else if ((tmpUserId = parsenamn(inmat)) >= 0) {
        if (!ReadUser(tmpUserId, &g_preLoginUserData)) {
          goto done;
        }
        forsok = 2;
        while (forsok && !ImmediateLogout() && !ConnectionLost()) {
          SendStringNoBrk("\r\nPassword: ");
          if (g_preLoginUserData.flaggor & STAREKOFLAG) {
            if (getstring(STAREKO, 15, NULL)) {
              goto done;
            }
          } else {
            if (getstring(EJEKO, 15, NULL)) {
              goto done;
            }
          }
          if (ImmediateLogout() || ConnectionLost()) {
            goto done;
          }
          if (CheckPassword(inmat, g_preLoginUserData.losen)) {
            forsok = 0;
            going = 0;
          } else {
            forsok--;
          }
        }
        if (going && (Servermem->cfg->logmask & LOG_FAILINLOGG)) {
          LogEvent(USAGE_LOG, WARN, "Nod %d, %s angivet som namn, fel lösen.",
                   nodnr, getusername(tmpUserId));
        }
        if (going) {
          going++;
        }
      } else if (tmpUserId == -1) {
        SendStringNoBrk("\r\nNo such user\r\n");
      }
    }

    if (ImmediateLogout() || ConnectionLost()) {
      goto done;
    }
    if (going) {
      putstring("\n\n\rTyvärr. Du har försökt maximalt antal gånger att logga in. Kopplar ned.\n\r", -1, 0);
      goto done;
    }
    if (tmpUserId < 0) {
      goto done;
    }

    if (!newUser && !ReadUnreadTexts(&g_newUserUnreadTexts, tmpUserId)) {
      LogEvent(SYSTEM_LOG, ERROR, "Can't read unread text info for user %d", tmpUserId);
      goto done;
    }

    ObtainSemaphore(&Servermem->semaphores[NIKSEM_USERDATASLOT]);
    slotRes = AllocateUserDataSlot(nodnr, tmpUserId);
    if (slotRes == 0) {
      ReleaseSemaphore(&Servermem->semaphores[NIKSEM_USERDATASLOT]);
      LogEvent(SYSTEM_LOG, ERROR, "Can't allocate userDataSlot for user %d", tmpUserId);
      goto done;
    }
    if (slotRes == 2) {
      int slot = Servermem->nodeInfo[nodnr].userDataSlot;
      memcpy(&Servermem->userData[slot], &g_preLoginUserData, sizeof(struct User));
      memcpy(&Servermem->unreadTexts[slot], &g_newUserUnreadTexts, sizeof(struct UnreadTexts));
    }
    inloggad = tmpUserId;
    g_userDataSlot = Servermem->nodeInfo[nodnr].userDataSlot;
    Servermem->nodeInfo[nodnr].userLoggedIn = inloggad;
    ReleaseSemaphore(&Servermem->semaphores[NIKSEM_USERDATASLOT]);

    Servermem->nodeInfo[nodnr].lastActiveTime = time(NULL);
    if (newUser && Servermem->cfg->ar.nyanv) {
      sendrexx(Servermem->cfg->ar.nyanv);
    }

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

    time(&tid);
    CURRENT_USER->senast_in = tid;
    CURRENT_USER->tot_tid += (tid - logintime);
    CURRENT_USER->loggin++;
    Servermem->info.inloggningar++;
    CURRENT_USER->defarea = area2;
    WriteUser(inloggad, CURRENT_USER, FALSE);
    WriteUnreadTexts(CUR_USER_UNREAD, inloggad);

    Servermem->nodeInfo[nodnr].action = 0;
    Servermem->nodeInfo[nodnr].currentActivity = NULL;
    ReleaseUserDataSlot(nodnr);
    inloggad = -1;
    g_userDataSlot = -1;
    writesenaste();
    freealiasmem();
    freeeditlist();
    CloseCatalog(g_Catalog);
    g_Catalog = NULL;
  } while ((nodestate & NIKSTATE_RELOGIN) &&
           !(nodestate & (NIKSTATE_AUTOLOGOUT | NIKSTATE_INACTIVITY)) &&
           !ConnectionLost() && !g_stopDaemon);

done:
  StopHeartBeat();
  CloseCatalog(g_Catalog);
  g_Catalog = NULL;
  PlatformRexxThreadCleanup();
  freealiasmem();
  freeeditlist();
  CloseIO();
  if (PlatformIOGetClientFd() >= 0) {
    close(PlatformIOGetClientFd());
  }
  PlatformIPCUnregisterNode(nodnr);
  shutdownnode(NODSER);
  markWorkerFinished(worker);
  return NULL;
}

static int spawnTrackedWorker(int clientFd, void *(*fn)(void *)) {
  struct ActiveWorker *w = (struct ActiveWorker *)calloc(1, sizeof(*w));
  if (w == NULL) {
    close(clientFd);
    return 0;
  }
  w->clientFd = clientFd;
  w->finished = 0;

  pthread_mutex_lock(&g_workersMutex);
  w->next = g_workers;
  g_workers = w;
  if (pthread_create(&w->thread, NULL, fn, w) != 0) {
    g_workers = w->next;
    pthread_mutex_unlock(&g_workersMutex);
    free(w);
    close(clientFd);
    return 0;
  }
  pthread_mutex_unlock(&g_workersMutex);
  return 1;
}

int main(int argc, char **argv) {
  int i, port = 2323, listenFd, cliFd = -1, haveSigThread = 0;
  const char *bindAddr = "0.0.0.0";
  const char *sockPath = NULL;
  sigset_t stopSigs;
  pthread_t serverThread, sigThread;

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

  signal(SIGPIPE, SIG_IGN);
  sigemptyset(&stopSigs);
  sigaddset(&stopSigs, SIGINT);
  sigaddset(&stopSigs, SIGTERM);
  pthread_sigmask(SIG_BLOCK, &stopSigs, NULL);

  if (pipe(g_wakeupPipe) == 0) {
    (void)fcntl(g_wakeupPipe[0], F_SETFD, FD_CLOEXEC);
    (void)fcntl(g_wakeupPipe[1], F_SETFD, FD_CLOEXEC);
    (void)fcntl(g_wakeupPipe[0], F_SETFL, O_NONBLOCK);
    (void)fcntl(g_wakeupPipe[1], F_SETFL, O_NONBLOCK);
  }
  if (pthread_create(&sigThread, NULL, signalThreadMain, &stopSigs) == 0) {
    haveSigThread = 1;
  }

  NiKServerStartup();
  PlatformRexxInit();
  if (pthread_create(&serverThread, NULL, serverThreadMain, NULL) != 0) {
    fprintf(stderr, "nikomd: failed to start server thread\n");
    if (haveSigThread) {
      pthread_kill(sigThread, SIGTERM);
      pthread_join(sigThread, NULL);
    }
    return 1;
  }

  listenFd = openListenSocket(bindAddr, port);
  if (listenFd < 0) {
    PlatformIPCShutdown();
    pthread_join(serverThread, NULL);
    if (haveSigThread) {
      pthread_kill(sigThread, SIGTERM);
      pthread_join(sigThread, NULL);
    }
    PlatformRexxShutdown();
    NiKServerShutdown();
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
    struct pollfd pfds[3];
    int nfds = 0, idxListen = -1, idxCli = -1, idxWake = -1, pr;

    idxListen = nfds;
    pfds[nfds].fd = listenFd;
    pfds[nfds].events = POLLIN;
    pfds[nfds].revents = 0;
    nfds++;

    if (cliFd >= 0) {
      idxCli = nfds;
      pfds[nfds].fd = cliFd;
      pfds[nfds].events = POLLIN;
      pfds[nfds].revents = 0;
      nfds++;
    }
    if (g_wakeupPipe[0] >= 0) {
      idxWake = nfds;
      pfds[nfds].fd = g_wakeupPipe[0];
      pfds[nfds].events = POLLIN;
      pfds[nfds].revents = 0;
      nfds++;
    }

    pr = poll(pfds, (nfds_t)nfds, 250);
    reapFinishedWorkers();
    if (pr < 0) {
      if (errno == EINTR) {
        continue;
      }
      break;
    }
    if (pr == 0) {
      continue;
    }
    if (idxWake >= 0 && (pfds[idxWake].revents & POLLIN)) {
      char drain[32];
      while (read(g_wakeupPipe[0], drain, sizeof(drain)) > 0) {
      }
    }
    if (g_stopDaemon) {
      break;
    }
    if (idxCli >= 0 && (pfds[idxCli].revents & POLLIN)) {
      int cfd = accept(cliFd, NULL, NULL);
      if (cfd >= 0) {
        (void)spawnTrackedWorker(cfd, cliWorkerMain);
      }
    }
    if (pfds[idxListen].revents & POLLIN) {
      int clientFd = accept(listenFd, NULL, NULL);
      if (clientFd >= 0) {
        (void)spawnTrackedWorker(clientFd, nodeThreadMain);
      }
    }
  }

  printf("nikomd shutting down...\n");
  fflush(stdout);
  PlatformCLICloseListener(cliFd, sockPath);
  close(listenFd);

  shutdownAndJoinAllWorkers();

  PlatformIPCShutdown();
  pthread_join(serverThread, NULL);

  if (haveSigThread) {
    pthread_kill(sigThread, SIGTERM);
    pthread_join(sigThread, NULL);
  }
  if (g_wakeupPipe[0] >= 0) {
    close(g_wakeupPipe[0]);
    g_wakeupPipe[0] = -1;
  }
  if (g_wakeupPipe[1] >= 0) {
    close(g_wakeupPipe[1]);
    g_wakeupPipe[1] = -1;
  }

  PlatformRexxShutdown();
  NiKServerShutdown();
  return 0;
}

#endif /* !NIKOM_AMIGA */
