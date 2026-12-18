#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <exec/ports.h>
#endif
#include <stdio.h>
#include "NiKomStr.h"
#include "NiKomFuncs.h"
#include "NiKomLib.h"
#ifdef NIKOM_AMIGA
#include <proto/exec.h>
#include <exec/exec.h>
#include "ExecUtils.h"
#else
#include <string.h>
#include "PlatformIPC.h"
#endif

#ifdef NIKOM_AMIGA
static struct NiKMess *servermess;
static struct MsgPort *serverport, *NiKomPort, *permitport;
#endif

NIKOM_TLS int nodnr = -1, nodestate;
#ifdef NIKOM_DAEMON_EMBEDDED
extern struct System *Servermem;
#else
struct System *Servermem;
#endif

int initnode(int type) {
#ifndef NIKOM_AMIGA
	struct NiKMess mess;
	memset(&mess, 0, sizeof(mess));
	if(type == NODSPAWNED) {
		mess.kommando = GETADRESS;
		mess.nod = (char)nodnr;
	} else {
		mess.kommando = NYNOD;
		mess.data = type;
	}
	if(!PlatformIPCPostAndWait(&mess)) return(FALSE);
	if(!(Servermem = (struct System *)mess.data)) return(FALSE);
	nodnr = (int)mess.nod;
	return(TRUE);
#else
	if(!(serverport=(struct MsgPort *)CreateMsgPort()))
		return(FALSE);
	if(!(servermess=(struct NiKMess *)AllocMem(sizeof(struct NiKMess), MEMF_PUBLIC | MEMF_CLEAR)))
		return(FALSE);

	servermess->stdmess.mn_Node.ln_Type = NT_MESSAGE;
	servermess->stdmess.mn_Length = sizeof(struct NiKMess);
	servermess->stdmess.mn_ReplyPort=serverport;

	if(type == NODSPAWNED) {
		servermess->kommando = GETADRESS;
		servermess->nod = nodnr;
	} else {
		servermess->kommando=NYNOD;
		servermess->data=type;
	}

	if(!(NiKomPort = SafePutToPort((struct Message *)servermess, "NiKomPort"))) {
		printf("Hittar inte NiKServer\n");
		return(FALSE);
	}
	WaitPort(serverport);
	GetMsg(serverport);
	if(!(Servermem=(struct System *)servermess->data))
		return(FALSE);
	nodnr = servermess->nod;
	if(!(permitport=(struct MsgPort *)FindPort("NiKomPermit")))
		return(FALSE);
	return(TRUE);
#endif
}

void shutdownnode(int type) {
#ifndef NIKOM_AMIGA
	if((type != NODSPAWNED) && (nodnr != -1)) {
		struct NiKMess mess;
		Servermem->nodeInfo[nodnr].userLoggedIn = -1;
		Servermem->nodeInfo[nodnr].userDataSlot = -1;
		Servermem->nodeInfo[nodnr].action = 0;
		Servermem->nodeInfo[nodnr].currentActivity = NULL;
		memset(&mess, 0, sizeof(mess));
		mess.kommando = NODSLUTAR;
		mess.nod = (char)nodnr;
		PlatformIPCPostAndWait(&mess);
		nodnr = -1;
	}
#else
	if((type != NODSPAWNED) && (nodnr!=-1)) {
		Servermem->nodeInfo[nodnr].userLoggedIn = -1;
		Servermem->nodeInfo[nodnr].userDataSlot = -1;
		Servermem->nodeInfo[nodnr].action = 0;
		servermess->kommando=NODSLUTAR;
		servermess->nod=nodnr;
		PutMsg(NiKomPort,(struct Message *)servermess);
		WaitPort(serverport);
		GetMsg(serverport);
	}
	if(servermess) FreeMem(servermess,sizeof(struct NiKMess));
	if(serverport) DeleteMsgPort(serverport);
#endif
}

#ifdef NIKOM_AMIGA
void NiKForbid(void) {
	servermess->kommando=FORBID;
	PutMsg(NiKomPort,(struct Message *)servermess);
	WaitPort(serverport);
	GetMsg(serverport);
}

void NiKPermit(void) {
	PutMsg(permitport,(struct Message *)servermess);
	WaitPort(serverport);
	GetMsg(serverport);
}
#endif

long sendservermess(short kommando, intptr_t data) {
#ifndef NIKOM_AMIGA
	struct NiKMess mess;
	memset(&mess, 0, sizeof(mess));
	mess.kommando = kommando;
	mess.data = data;
	mess.nod = (char)nodnr;
	if(!PlatformIPCPostAndWait(&mess)) return 0L;
	return (long)mess.data;
#else
	servermess->kommando=kommando;
	servermess->data=data;
	servermess->nod=nodnr;
	PutMsg(NiKomPort,(struct Message *)servermess);
	WaitPort(serverport);
	GetMsg(serverport);
	return((long)servermess->data);
#endif
}

void handleservermess(struct NiKMess *mess) {
	if(mess->kommando == NIKMESS_SETNODESTATE) nodestate = mess->data;
}
