#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <exec/types.h>
#include <proto/exec.h>
#else
#include <string.h>
#include "PlatformString.h"
#include "PlatformCLI.h"
#endif
#include <stdlib.h>
#include <strings.h>
#include <stdio.h>

#include "NiKomLib.h"

struct Library *NiKomBase;

int main(int argc, char *argv[]) {
  int ret = 0;
  int nodnr, state = 0, i;
  if(argc < 2) {
    puts("Usage: SetNodeState <nodenr> [SERCLOSED] [NOANSWER] [LOGOUT]");
    return 10;
  }
  nodnr = atoi(argv[1]);
  for(i = 2; i < argc; i++) {
    if(!stricmp(argv[i],"SERCLOSED")) {
      state |= NIKSTATE_CLOSESER;
    }
    if(!stricmp(argv[i],"NOANSWER")) {
      state |= NIKSTATE_NOANSWER;
    }
    if(!stricmp(argv[i],"LOGOUT")) {
      state |= NIKSTATE_AUTOLOGOUT;
    }
  }
#ifdef NIKOM_AMIGA
  if((NiKomBase = OpenLibrary("nikom.library",0))) {
    if(SetNodeState(nodnr,state)) {
      puts("Suceeded");
    } else {
      puts("Failed");
      ret = 10;
    }
    CloseLibrary(NiKomBase);
  } else {
    puts("Kunde inte öppna nikom.library");
    ret = 20;
  }
#else
  {
    char sockPath[256], cmd[64], resp[128];
    PlatformCLIDefaultSocketPath(sockPath, sizeof(sockPath));
    for(i = 2; i < argc - 1; i++) {
      if(strcmp(argv[i], "--socket") == 0) {
        strncpy(sockPath, argv[i + 1], sizeof(sockPath) - 1);
        sockPath[sizeof(sockPath) - 1] = '\0';
      }
    }
    sprintf(cmd, "SETNODESTATE %d %d", nodnr, state);
    if(PlatformCLISendCommand(sockPath, cmd, resp, sizeof(resp))) {
      fputs(resp, stdout);
      ret = (strncmp(resp, "OK", 2) == 0) ? 0 : 10;
    } else {
      fprintf(stderr, "Could not connect to %s\n", sockPath);
      ret = 20;
    }
  }
#endif
  return ret;
}
