#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "NiKomStr.h"
#include "NiKomLib.h"
#include "NiKomNodeCommon.h"
#include "Nodes.h"
#include "NiKomFuncs.h"
#include "BasicIO.h"
#include "Terminal.h"
#include "StyleSheets.h"
#include "HeartBeat.h"
#include "UserDataUtils.h"
#include "PlatformDOS.h"
#include "PlatformIO.h"

/* Telnet protocol bytes (RFC 854). */
#define TELNET_IAC  255
#define TELNET_DONT 254
#define TELNET_DO   253
#define TELNET_WONT 252
#define TELNET_WILL 251
#define TELNET_SB   250
#define TELNET_SE   240
#define TELNET_OPT_ECHO 1
#define TELNET_OPT_SGA  3

#define TYPEAHEAD_CAP 64

extern struct System *Servermem;
extern NIKOM_TLS int nodnr;
extern NIKOM_TLS int inloggad;
extern NIKOM_TLS int g_userDataSlot;
extern NIKOM_TLS int nodestate;
extern NIKOM_TLS struct User g_preLoginUserData;
extern NIKOM_TLS char nodid[20];

static NIKOM_TLS int g_clientFd = -1;
static NIKOM_TLS int g_isTelnet = 0;
static NIKOM_TLS int g_connLost = 0;
static NIKOM_TLS int g_immediateLogout = 0;
static NIKOM_TLS int g_hasUnget = 0;
static NIKOM_TLS unsigned char g_ungetBuf = 0;
static NIKOM_TLS char g_chrsetPassthrough = 0;
static NIKOM_TLS int g_chrsetOverride = 0;
static NIKOM_TLS int g_lastWasCR = 0;
static NIKOM_TLS int g_heartBeatActive = 0;
static NIKOM_TLS time_t g_latestActivityTime = 0;
static NIKOM_TLS time_t g_lastKeepAliveTime = 0;
static NIKOM_TLS time_t g_lastHeartBeatTime = 0;
static NIKOM_TLS long g_keepAliveMinutes = 0;
static NIKOM_TLS char g_typeaheadBuf[TYPEAHEAD_CAP];
static NIKOM_TLS int g_typeaheadLen = 0;

static struct User *effectiveUser(void) {
  if (Servermem != NULL && inloggad >= 0 &&
      g_userDataSlot >= 0 && g_userDataSlot < MAXNOD) {
    return &Servermem->userData[g_userDataSlot];
  }
  return &g_preLoginUserData;
}

static int effectiveCharset(void) {
  struct User *u;
  if (g_chrsetOverride > 0) {
    return g_chrsetOverride;
  }
  u = effectiveUser();
  return (u != NULL && u->chrset != 0) ? (int)u->chrset : CHRS_LATIN1;
}

void PlatformIOSetClientFd(int fd, int isTelnet) {
  g_clientFd = fd;
  g_isTelnet = isTelnet;
  g_connLost = 0;
  g_immediateLogout = 0;
  g_hasUnget = 0;
  g_lastWasCR = 0;
  g_chrsetPassthrough = 0;
  g_chrsetOverride = 0;
  g_heartBeatActive = 0;
  g_latestActivityTime = time(NULL);
  g_lastKeepAliveTime = g_latestActivityTime;
  g_lastHeartBeatTime = g_latestActivityTime;
  g_typeaheadLen = 0;
}

int PlatformIOGetClientFd(void) {
  return g_clientFd;
}


void PlatformIOSetCharsetOverride(int chrset) {
  g_chrsetOverride = chrset;
}

static void writeAll(const unsigned char *buf, size_t len) {
  size_t off = 0;
  ssize_t n;

  if (g_clientFd < 0 || g_connLost || len == 0) {
    return;
  }
  while (off < len) {
    n = write(g_clientFd, buf + off, len - off);
    if (n > 0) {
      off += (size_t)n;
    } else if (n < 0 && errno == EINTR) {
      continue;
    } else {
      g_connLost = 1;
      g_immediateLogout = 1;
      return;
    }
  }
}

static void writeTelnetEscaped(const unsigned char *buf, size_t len) {
  unsigned char out[512];
  size_t i, o = 0;

  if (!g_isTelnet) {
    writeAll(buf, len);
    return;
  }
  for (i = 0; i < len; i++) {
    if (o + 2 > sizeof(out)) {
      writeAll(out, o);
      o = 0;
    }
    out[o++] = buf[i];
    if (buf[i] == TELNET_IAC) {
      out[o++] = TELNET_IAC;
    }
  }
  if (o > 0) {
    writeAll(out, o);
  }
}

static void writeBytesConverted(const char *str, size_t len) {
  char convBuf[512];
  size_t off = 0;
  int chrset;

  if (len == 0) {
    return;
  }
  if (g_chrsetPassthrough) {
    writeTelnetEscaped((const unsigned char *)str, len);
    return;
  }
  chrset = effectiveCharset();
  if (chrset == CHRS_LATIN1) {
    writeTelnetEscaped((const unsigned char *)str, len);
    return;
  }
  while (off < len) {
    size_t chunk = len - off;
    size_t zeroPos = 0;
    if (chunk > 200) {
      chunk = 200;
    }
    while (zeroPos < chunk && str[off + zeroPos] != '\0') {
      zeroPos++;
    }
    if (zeroPos > 0) {
      int outBytes = ConvMBChrsFromAmiga(convBuf, (char *)(str + off),
                                         (int)zeroPos, chrset,
                                         (int)sizeof(convBuf));
      if (outBytes > 0) {
        writeTelnetEscaped((const unsigned char *)convBuf, (size_t)outBytes);
      }
      off += zeroPos;
    }
    if (off < len && str[off] == '\0') {
      unsigned char nul = 0;
      writeAll(&nul, 1);
      off++;
    }
  }
}

static int readRawByte(int timeoutMs, unsigned char *outByte) {
  struct pollfd pfd;
  int pr;
  ssize_t n;

  if (g_hasUnget) {
    *outByte = g_ungetBuf;
    g_hasUnget = 0;
    return 1;
  }
  if (g_clientFd < 0 || g_connLost) {
    return -1;
  }
  for (;;) {
    pfd.fd = g_clientFd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    pr = poll(&pfd, 1, timeoutMs);
    if (pr < 0) {
      if (errno == EINTR) {
        continue;
      }
      g_connLost = 1;
      g_immediateLogout = 1;
      return -1;
    }
    if (pr == 0) {
      return 0;
    }
    if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
      if (!(pfd.revents & POLLIN)) {
        g_connLost = 1;
        g_immediateLogout = 1;
        return -1;
      }
    }
    n = read(g_clientFd, outByte, 1);
    if (n == 1) {
      return 1;
    }
    if (n < 0 && errno == EINTR) {
      continue;
    }
    g_connLost = 1;
    g_immediateLogout = 1;
    return -1;
  }
}

static int skipTelnetIAC(unsigned char *outLiteral) {
  unsigned char cmd, opt;

  if (readRawByte(500, &cmd) <= 0) {
    return 0;
  }
  if (cmd == TELNET_IAC) {
    *outLiteral = TELNET_IAC;
    return 1;
  }
  if (cmd == TELNET_WILL || cmd == TELNET_WONT ||
      cmd == TELNET_DO || cmd == TELNET_DONT) {
    (void)readRawByte(500, &opt);
    return 0;
  }
  if (cmd == TELNET_SB) {
    unsigned char prev = 0, cur = 0;
    while (readRawByte(500, &cur) == 1) {
      if (prev == TELNET_IAC && cur == TELNET_SE) {
        break;
      }
      prev = cur;
    }
    return 0;
  }
  return 0;
}

/* Read and decode a single character if available (timeoutMs=0 for non-blocking). */
static int readDecodedChar(int timeoutMs, char *outCh) {
  char mbBuf[8];
  int mbLen = 0;

  for (;;) {
    unsigned char c = 0;
    int r;

    if (ImmediateLogout() || g_connLost) {
      return -1;
    }
    r = readRawByte(mbLen > 0 ? 50 : timeoutMs, &c);
    if (r < 0) {
      return -1;
    }
    if (r == 0) {
      if (mbLen > 0) {
        *outCh = '?';
        return 1;
      }
      if (timeoutMs > 0 && g_heartBeatActive) {
        time_t now = time(NULL);
        if (g_lastHeartBeatTime == 0 || (now - g_lastHeartBeatTime) >= 61) {
          g_lastHeartBeatTime = now;
          HandleHeartBeat();
        } else {
          CheckInactivity();
        }
      }
      return 0;
    }
    if (g_isTelnet && c == TELNET_IAC) {
      if (!skipTelnetIAC(&c)) {
        if (timeoutMs == 0 && mbLen == 0) {
          return 0;
        }
        continue;
      }
    }
    RecordActivity();
    if (g_lastWasCR) {
      g_lastWasCR = 0;
      if (c == '\n' || c == '\0') {
        if (timeoutMs == 0 && mbLen == 0) {
          return 0;
        }
        continue;
      }
    }
    if (c == '\r') {
      g_lastWasCR = 1;
      *outCh = '\r';
      return 1;
    }
    if (c == '\n' && !g_chrsetPassthrough) {
      *outCh = '\r';
      return 1;
    }
    if (g_chrsetPassthrough || c == 0) {
      *outCh = (char)c;
      return 1;
    }
    mbBuf[mbLen++] = (char)c;
    {
      char decoded = 0;
      int conv = ConvMBChrsToAmiga(&decoded, mbBuf, mbLen, effectiveCharset());
      if (conv >= 1) {
        *outCh = decoded;
        return 1;
      }
      if (mbLen >= 6) {
        *outCh = '?';
        return 1;
      }
    }
  }
}

int OpenIO(struct Window *win) {
  static const unsigned char telnetInit[] = {
    TELNET_IAC, TELNET_WILL, TELNET_OPT_ECHO,
    TELNET_IAC, TELNET_WILL, TELNET_OPT_SGA,
    TELNET_IAC, TELNET_DO,   TELNET_OPT_SGA
  };
  (void)win;
  if (g_clientFd >= 0 && g_isTelnet) {
    writeAll(telnetInit, sizeof(telnetInit));
  }
  RecordActivity();
  return 1;
}

void CloseIO(void) {
  if (g_clientFd >= 0 && g_isTelnet) {
    close(g_clientFd);
    g_clientFd = -1;
  }
}

void CloseConsole(void) {}
void CloseTimer(struct timerequest *treq) { (void)treq; }
void conreqtkn(void) {}

char gettekn(void) {
  char ch = 0;

  if (g_typeaheadLen > 0) {
    ch = g_typeaheadBuf[0];
    g_typeaheadLen--;
    if (g_typeaheadLen > 0) {
      memmove(g_typeaheadBuf, g_typeaheadBuf + 1, (size_t)g_typeaheadLen);
    }
    return ch;
  }
  for (;;) {
    int r = readDecodedChar(500, &ch);
    if (r < 0) {
      return 0;
    }
    if (r > 0) {
      return ch;
    }
  }
}

char congettkn(void) {
  return gettekn();
}

int PlatformIOTryReadChar(char *outChar) {
  if (g_typeaheadLen > 0) {
    *outChar = g_typeaheadBuf[0];
    g_typeaheadLen--;
    if (g_typeaheadLen > 0) {
      memmove(g_typeaheadBuf, g_typeaheadBuf + 1, (size_t)g_typeaheadLen);
    }
    return 1;
  }
  return readDecodedChar(0, outChar);
}

void eka(char tecken) {
  writeBytesConverted(&tecken, 1);
  if (tecken == '\n' && !g_chrsetPassthrough) {
    incantrader();
  }
}

void sereka(char tecken) {
  eka(tecken);
}

static struct StyleSheet *effectiveStyleSheet(void) {
  struct User *u;
  int idx;

  if (Servermem == NULL || Servermem->cfg == NULL || g_chrsetPassthrough) {
    return NULL;
  }
  u = effectiveUser();
  if (u == NULL) {
    return NULL;
  }
  idx = (int)u->styleSheet;
  if (idx >= 0 && idx < MAXSTYLESHEET) {
    return &Servermem->cfg->styleSheets[idx];
  }
  return NULL;
}

static char *renderStyledString(char *str, char *stackBuf, size_t stackCap,
                                char **outHeapBuf) {
  struct StyleSheet *ss = effectiveStyleSheet();
  size_t maxNeed;

  *outHeapBuf = NULL;
  maxNeed = strlen(str) * 8 + 64;
  if (maxNeed <= stackCap) {
    RenderStyle(stackBuf, str, ss);
    return stackBuf;
  }
  *outHeapBuf = (char *)malloc(maxNeed);
  if (*outHeapBuf == NULL) {
    return str;
  }
  RenderStyle(*outHeapBuf, str, ss);
  return *outHeapBuf;
}

static int pollOutputInterrupt(void) {
  char ch = 0;
  int paused = 0;
  struct User *u = effectiveUser();

  while (readDecodedChar(0, &ch) == 1) {
    if (ch == 3) {
      putstring("^C\n\r", -1, 0);
      return 1;
    }
    if ((ch == ' ' && u != NULL && (u->flaggor & MELLANSLAG)) || ch == 19) {
      paused = 1;
    } else if (ch != 0 && g_typeaheadLen < TYPEAHEAD_CAP) {
      g_typeaheadBuf[g_typeaheadLen++] = ch;
    }
  }
  while (paused && !ImmediateLogout() && !g_connLost) {
    int r = readDecodedChar(500, &ch);
    if (r < 0) {
      return 1;
    }
    if (r > 0) {
      if (ch == 3) {
        putstring("^C\n\r", -1, 0);
        return 1;
      }
      paused = 0;
    }
  }
  return ImmediateLogout() || g_connLost;
}

void putstring(char *pekare, int size, long flags) {
  char stackBuf[4096];
  char *heapBuf = NULL;
  char *out;
  (void)flags;

  if (pekare == NULL) {
    return;
  }
  if (size == -1) {
    if (pekare[0] == '\0') {
      return;
    }
    if (g_chrsetPassthrough) {
      writeBytesConverted(pekare, strlen(pekare));
      return;
    }
    out = renderStyledString(pekare, stackBuf, sizeof(stackBuf), &heapBuf);
    writeBytesConverted(out, strlen(out));
    free(heapBuf);
  } else if (size > 0) {
    writeBytesConverted(pekare, (size_t)size);
  }
}

int puttekn(char *str, int size) {
  char stackBuf[4096];
  char *heapBuf = NULL;
  const char *p;
  size_t totalLen, pos = 0;
  int aborted = FALSE;

  if (str == NULL) {
    return FALSE;
  }
  if (ImmediateLogout() || g_connLost) {
    return TRUE;
  }
  if (size == -1) {
    if (str[0] == '\0') {
      return FALSE;
    }
    if (g_chrsetPassthrough) {
      p = str;
    } else {
      p = renderStyledString(str, stackBuf, sizeof(stackBuf), &heapBuf);
    }
    totalLen = strlen(p);
  } else if (size > 0) {
    p = str;
    totalLen = (size_t)size;
  } else {
    return FALSE;
  }

  while (pos < totalLen && !aborted) {
    size_t nl = pos;
    int hasNewline = 0;
    while (nl < totalLen && p[nl] != '\n') {
      nl++;
    }
    if (nl < totalLen && p[nl] == '\n') {
      nl++;
      hasNewline = 1;
    }
    writeBytesConverted(p + pos, nl - pos);
    pos = nl;
    if (!g_chrsetPassthrough) {
      if (pollOutputInterrupt()) {
        aborted = TRUE;
        break;
      }
      if (hasNewline && incantrader()) {
        aborted = TRUE;
        break;
      }
    }
  }

  free(heapBuf);
  return (aborted || ImmediateLogout() || g_connLost) ? TRUE : FALSE;
}

int serputtekn(char *pekare, int size) {
  return puttekn(pekare, size);
}

int sendtocon(char *pekare, int size) {
  return puttekn(pekare, size);
}

int sendtoser(char *pekare, int size) {
  return puttekn(pekare, size);
}

int checkcharbuffer(void) {
  struct pollfd pfd;
  if (g_typeaheadLen > 0 || g_hasUnget) {
    return 1;
  }
  if (g_clientFd < 0 || g_connLost) {
    return 0;
  }
  pfd.fd = g_clientFd;
  pfd.events = POLLIN;
  pfd.revents = 0;
  return poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN);
}

int ImmediateLogout(void) {
#if defined(__GNUC__) || defined(__clang__)
  int state = __atomic_load_n(&nodestate, __ATOMIC_SEQ_CST);
#else
  int state = *(volatile int *)&nodestate;
#endif
  return g_immediateLogout ||
         ((state & (NIKSTATE_NOCARRIER | NIKSTATE_AUTOLOGOUT | NIKSTATE_INACTIVITY)) != 0);
}

int ConnectionLost(void) {
  return g_connLost;
}

void QueryCarrierDropped(void) {}
static const char *matchNodeCfgValue(const char *line, const char *key) {
  size_t klen = strlen(key);
  const char *p;
  if (strncasecmp(line, key, klen) != 0) {
    return NULL;
  }
  p = line + klen;
  if (*p != '=' && *p != ' ' && *p != '\t') {
    return NULL;
  }
  p++;
  while (*p == ' ' || *p == '\t') {
    p++;
  }
  return p;
}

void getnodeconfig(char *filename) {
  char resolved[512];
  char buffer[256];
  FILE *fp;

  g_keepAliveMinutes = 0;
  g_lastKeepAliveTime = time(NULL);
  nodid[0] = '\0';
  if (Servermem != NULL && nodnr >= 0 && nodnr < MAXNOD) {
    Servermem->nodeInfo[nodnr].maxInactiveTime = 5;
  }
  if (filename == NULL || filename[0] == '\0') {
    return;
  }
  if (!NiKomResolvePath(filename, resolved, sizeof(resolved))) {
    return;
  }
  fp = fopen(resolved, "r");
  if (fp == NULL) {
    return;
  }
  while (fgets(buffer, sizeof(buffer), fp) != NULL) {
    size_t len = strlen(buffer);
    const char *val;
    char *endp;
    long parsed;
    while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
      buffer[--len] = '\0';
    }
    if ((val = matchNodeCfgValue(buffer, "NODEID")) != NULL) {
      strncpy(nodid, val, 19);
      nodid[19] = '\0';
    } else if ((val = matchNodeCfgValue(buffer, "INACTIVETIME")) != NULL) {
      parsed = strtol(val, &endp, 10);
      if (endp != val && parsed >= 0 && Servermem != NULL && nodnr >= 0 && nodnr < MAXNOD) {
        Servermem->nodeInfo[nodnr].maxInactiveTime = parsed;
      }
    } else if ((val = matchNodeCfgValue(buffer, "KEEPALIVEMINUTES")) != NULL) {
      parsed = strtol(val, &endp, 10);
      if (endp != val && parsed >= 0) {
        g_keepAliveMinutes = parsed;
      }
    }
  }
  fclose(fp);
}

void StartHeartBeat(int recordActivity) {
  g_heartBeatActive = 1;
  g_lastHeartBeatTime = time(NULL);
  if (recordActivity) {
    RecordActivity();
  }
}

void StopHeartBeat(void) {
  g_heartBeatActive = 0;
}

void RecordActivity(void) {
  time_t now = time(NULL);
  g_latestActivityTime = now;
#if defined(__GNUC__) || defined(__clang__)
  __atomic_and_fetch(&nodestate, ~NIKSTATE_INACTIVITY, __ATOMIC_SEQ_CST);
#else
  nodestate &= ~NIKSTATE_INACTIVITY;
#endif
  if (Servermem != NULL && nodnr >= 0 && nodnr < MAXNOD) {
    Servermem->nodeInfo[nodnr].lastActiveTime = now;
  }
}

void CheckInactivity(void) {
  long maxMin;
  if (!g_heartBeatActive || Servermem == NULL || nodnr < 0 || nodnr >= MAXNOD) {
    return;
  }
  maxMin = Servermem->nodeInfo[nodnr].maxInactiveTime;
  if (maxMin > 0 && g_latestActivityTime > 0 &&
      time(NULL) > g_latestActivityTime + (time_t)(maxMin * 60L)) {
#if defined(__GNUC__) || defined(__clang__)
    __atomic_or_fetch(&nodestate, NIKSTATE_INACTIVITY, __ATOMIC_SEQ_CST);
#else
    nodestate |= NIKSTATE_INACTIVITY;
#endif
  }
}

void HandleKeepAlive(void) {
  time_t now;
  time_t last;

  if (g_keepAliveMinutes <= 0 || g_clientFd < 0) {
    return;
  }
  now = time(NULL);
  last = (g_latestActivityTime > g_lastKeepAliveTime)
    ? g_latestActivityTime : g_lastKeepAliveTime;
  if ((now - last) > (time_t)(g_keepAliveMinutes * 60L)) {
    putstring(" \b", -1, 0);
    g_lastKeepAliveTime = now;
  }
}

void HandleHeartBeat(void) {
  CheckInactivity();
  if (Servermem != NULL && inloggad >= 0 &&
      g_userDataSlot >= 0 && g_userDataSlot < MAXNOD) {
    WriteUser(inloggad, CURRENT_USER, FALSE);
    WriteUnreadTexts(CUR_USER_UNREAD, inloggad);
  }
  HandleKeepAlive();
}

int getfifoevent(struct MsgPort *fifoport, char *puthere) {
  (void)fifoport;
  (void)puthere;
  return 0;
}

void SetCharacterSetPassthrough(char enabled) {
  g_chrsetPassthrough = enabled;
}

#endif /* !NIKOM_AMIGA */
