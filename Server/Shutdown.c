#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <proto/exec.h>
#ifdef HAVE_PROTO_ALIB_H
/* For DeletePort() */
# include <proto/alib.h>
#endif
#include <proto/intuition.h>
#else
#include "PlatformExec.h"
#include "PlatformUI.h"
#include "PlatformIPC.h"
#include "PlatformSync.h"
#include "NiKomList.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include "NiKomStr.h"
#include "NiKomLib.h"
#include "Startup.h"
#include "Config.h"
#include "UserMessageUtils.h"

#include "Shutdown.h"

#define OK	     0

#include "ServerFuncs.h"

void freefilemem(void) {
	int x;
	struct Fil *pekare;
	for(x=0;x<MAXAREA;x++) {
		while(Servermem->areor[x].ar_list.mlh_Head->mln_Succ) {
			pekare=(struct Fil *)Servermem->areor[x].ar_list.mlh_Head;
			RemHead((struct List *)&Servermem->areor[x].ar_list);
			FreeMem(pekare,sizeof(struct Fil));
		}
	}
}

void freemotmem(void) {
	struct ExtMote *pek;
	while((pek=(struct ExtMote *)RemHead((struct List *)&Servermem->mot_list))) {
#ifndef NIKOM_AMIGA
		DestroySemaphore(&pek->fidoCommentsSemaphore);
#endif
		FreeMem(pek,sizeof(struct ExtMote));
	}
}

void freeshortusermem(void) {
	struct ShortUser *pekare;
	while(Servermem->user_list.mlh_Head->mln_Succ) {
		pekare=(struct ShortUser *)Servermem->user_list.mlh_Head;
		RemHead((struct List *)&Servermem->user_list);
		FreeMem(pekare,sizeof(struct ShortUser));
	}
}

void freegroupmem(void) {
	struct UserGroup *pekare;
	while(Servermem->grupp_list.mlh_Head->mln_Succ) {
		pekare=(struct UserGroup *)Servermem->grupp_list.mlh_Head;
		RemHead((struct List *)&Servermem->grupp_list);
		FreeMem(pekare,sizeof(struct UserGroup));
	}
}

void freeusermessagesmem(void) {
	int x;
	for(x=0;x<MAXNOD;x++) {
		ClearUserMessages(x);
	}
}

void cleanup(int exitCode,char *errorMsg) {
#ifdef NIKOM_AMIGA
  if(rexxport) {
    RegisterARexxFunctionHost(FALSE);
    DeletePort(rexxport);
  }
  if(NiKomBase) {
    InitServermem(NULL); /* Stänger av nikom.library */
  }
#else
  InitServermem(NULL);
#endif
  if(Servermem) {
    if(exitCode == OK) {
      writeinfo();
    }
    freeusermessagesmem();
    freegroupmem();
    freefilemem();
    FreeAllConfigs(Servermem->cfg);
    freemotmem();
    freeshortusermem();
#ifndef NIKOM_AMIGA
    {
      int i;
      FreeRetiredConfigs();
      for(i = 0; i < NIKSEM_NOOF; i++) {
        DestroySemaphore(&Servermem->semaphores[i]);
      }
    }
#endif
    if(Servermem->confTexts.texts != NULL) {
      FreeMem(Servermem->confTexts.texts,
              Servermem->confTexts.arraySize * sizeof(short));
    }
    FreeMem(Servermem,sizeof(struct System));
    Servermem = NULL;
  }
#ifdef NIKOM_AMIGA
  if(NiKWindow) CloseWindow(NiKWindow);
  if(nodereplyport) DeleteMsgPort(nodereplyport);
  if(permitport) DeletePort(permitport);
  if(NiKomBase) CloseLibrary(NiKomBase);
  if(UtilityBase) CloseLibrary(UtilityBase);
  if(RexxSysBase) CloseLibrary((struct Library *)RexxSysBase);
  if(IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
  if(NiKPort) DeletePort(NiKPort);
  if(startupPort) DeletePort(startupPort);
#else
  PlatformIPCShutdown();
#endif

  if(exitCode != OK) {
    printf("\n\nShutting down NiKServer with error code %d: %s\n",
           exitCode, errorMsg);
  }
  exit(exitCode);
}
