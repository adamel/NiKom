#include "NiKomCompat.h"

#ifndef NIKOM_AMIGA

#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "NiKomStr.h"
#include "NiKomLib.h"
#include "NiKomNodeCommon.h"
#include "BasicIO.h"
#include "StyleSheets.h"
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

extern struct System *Servermem;
extern NIKOM_TLS int inloggad;
extern NIKOM_TLS int g_userDataSlot;
extern NIKOM_TLS int nodestate;

static NIKOM_TLS int g_clientFd = -1;
static NIKOM_TLS int g_isTelnet = 0;
static NIKOM_TLS int g_connLost = 0;
static NIKOM_TLS int g_immediateLogout = 0;
static NIKOM_TLS int g_hasUnget = 0;
static NIKOM_TLS unsigned char g_ungetBuf = 0;
static NIKOM_TLS char g_chrsetPassthrough = 0;
static NIKOM_TLS int g_useUtf8 = -1; /* -1 = auto from user chrset */
static NIKOM_TLS int g_lastWasCR = 0;

void PlatformIOSetClientFd(int fd, int isTelnet) {
  g_clientFd = fd;
  g_isTelnet = isTelnet;
  g_connLost = 0;
  g_immediateLogout = 0;
  g_hasUnget = 0;
  g_lastWasCR = 0;
}

int PlatformIOGetClientFd(void) {
  return g_clientFd;
}

void PlatformIOSetUseUtf8(int enabled) {
  g_useUtf8 = enabled ? 1 : 0;
}

static int shouldUseUtf8(void) {
  if (g_chrsetPassthrough) {
    return 0;
  }
  if (g_useUtf8 >= 0) {
    return g_useUtf8;
  }
  if (Servermem != NULL && inloggad >= 0 && g_userDataSlot >= 0) {
    return Servermem->userData[g_userDataSlot].chrset == CHRS_UTF8;
  }
  return 0;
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

static void writeBytesConverted(const char *str, size_t len) {
  unsigned char out[512];
  size_t i, outLen = 0;
  int utf8 = shouldUseUtf8();

  if (!utf8) {
    writeAll((const unsigned char *)str, len);
    return;
  }
  for (i = 0; i < len; i++) {
    unsigned char c = (unsigned char)str[i];
    if (outLen + 2 > sizeof(out)) {
      writeAll(out, outLen);
      outLen = 0;
    }
    if (c < 0x80) {
      out[outLen++] = c;
    } else {
      out[outLen++] = (unsigned char)(0xC0 | (c >> 6));
      out[outLen++] = (unsigned char)(0x80 | (c & 0x3F));
    }
  }
  if (outLen > 0) {
    writeAll(out, outLen);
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
  unsigned char c = 0;
  int r;

  for (;;) {
    if (ImmediateLogout() || g_connLost) {
      return 0;
    }
    r = readRawByte(500, &c);
    if (r < 0) {
      return 0;
    }
    if (r == 0) {
      continue;
    }
    if (g_isTelnet && c == TELNET_IAC) {
      if (!skipTelnetIAC(&c)) {
        continue;
      }
    }
    if (g_lastWasCR) {
      g_lastWasCR = 0;
      if (c == '\n' || c == '\0') {
        continue;
      }
    }
    if (c == '\r') {
      g_lastWasCR = 1;
      return '\r';
    }
    if (c == '\n') {
      return '\r';
    }
    if ((c == 0xC2 || c == 0xC3) && !g_chrsetPassthrough) {
      unsigned char c2 = 0;
      if (readRawByte(50, &c2) == 1) {
        if ((c2 & 0xC0) == 0x80) {
          c = (unsigned char)(((c & 0x03) << 6) | (c2 & 0x3F));
        } else {
          g_ungetBuf = c2;
          g_hasUnget = 1;
        }
      }
    }
    return (char)c;
  }
}

char congettkn(void) {
  return gettekn();
}

int PlatformIOTryReadChar(char *outChar) {
  unsigned char c = 0;
  int r;

  for (;;) {
    if (ImmediateLogout() || g_connLost) {
      return -1;
    }
    r = readRawByte(0, &c);
    if (r <= 0) {
      return r;
    }
    if (g_isTelnet && c == TELNET_IAC) {
      if (!skipTelnetIAC(&c)) {
        continue;
      }
    }
    if (g_lastWasCR) {
      g_lastWasCR = 0;
      if (c == '\n' || c == '\0') {
        continue;
      }
    }
    if (c == '\r') {
      g_lastWasCR = 1;
      *outChar = '\r';
      return 1;
    }
    *outChar = (char)c;
    return 1;
  }
}

void eka(char tecken) {
  writeBytesConverted(&tecken, 1);
}

void sereka(char tecken) {
  eka(tecken);
}

void putstring(char *pekare, int size, long flags) {
  (void)flags;
  (void)puttekn(pekare, size);
}

int puttekn(char *str, int size) {
  char rendered[4096];
  size_t len;
  struct StyleSheet *ss = NULL;

  if (str == NULL) {
    return FALSE;
  }
  if (size == -1 && str[0] == '\0') {
    return FALSE;
  }
  if (Servermem != NULL && Servermem->cfg != NULL &&
      inloggad >= 0 && g_userDataSlot >= 0 && !g_chrsetPassthrough) {
    int idx = (int)Servermem->userData[g_userDataSlot].styleSheet;
    if (idx >= 0 && idx < MAXSTYLESHEET) {
      ss = &Servermem->cfg->styleSheets[idx];
    }
  }
  if (size == -1) {
    if (strlen(str) < sizeof(rendered) / 2) {
      RenderStyle(rendered, str, ss);
      writeBytesConverted(rendered, strlen(rendered));
    } else {
      writeBytesConverted(str, strlen(str));
    }
  } else if (size > 0) {
    len = (size_t)size;
    writeBytesConverted(str, len);
  }
  return ImmediateLogout() ? TRUE : FALSE;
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
  if (g_hasUnget) {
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
  int state = *(volatile int *)&nodestate;
  return g_immediateLogout ||
         ((state & (NIKSTATE_NOCARRIER | NIKSTATE_AUTOLOGOUT | NIKSTATE_INACTIVITY)) != 0);
}

int ConnectionLost(void) {
  return g_connLost;
}

void QueryCarrierDropped(void) {}
void getnodeconfig(char *filename) { (void)filename; }
void StartHeartBeat(int recordActivity) { (void)recordActivity; }
void StopHeartBeat(void) {}
void RecordActivity(void) {}
void CheckInactivity(void) {}
void HandleKeepAlive(void) {}

int getfifoevent(struct MsgPort *fifoport, char *puthere) {
  (void)fifoport;
  (void)puthere;
  return 0;
}

void SetCharacterSetPassthrough(char enabled) {
  g_chrsetPassthrough = enabled;
}

#endif /* !NIKOM_AMIGA */
