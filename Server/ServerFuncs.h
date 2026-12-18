#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <rexx/storage.h>
#else
struct RexxMsg;
#endif

#ifdef NIKOM_DAEMON_EMBEDDED
#define arearatt         nikhost_arearatt
#define edit_list        nikhost_edit_list
#define filinfo          nikhost_filinfo
#define freeeditlist     nikhost_freeeditlist
#define getmotnamn       nikhost_getmotnamn
#define getmotpek        nikhost_getmotpek
#define getusername      nikhost_getusername
#define matchar          nikhost_matchar
#define parsearea        nikhost_parsearea
#define parsefil         nikhost_parsefil
#define parsegrupp       nikhost_parsegrupp
#define parsemot         nikhost_parsemot
#define parsenamn        nikhost_parsenamn
#define parsenyckel      nikhost_parsenyckel
#define readtexthead     nikhost_readtexthead
#define skapafil         nikhost_skapafil
#define updatefile       nikhost_updatefile
#define updatenextletter nikhost_updatenextletter
#define userexists       nikhost_userexists
#define usernamebuf      nikhost_usernamebuf
#define valnamn          nikhost_valnamn
#define writefiles       nikhost_writefiles
#define writeinfo        server_writeinfo
#define writemeet        nikhost_writemeet
#define writetexthead    nikhost_writetexthead
#endif

/* Prototypes for functions defined in NiKHost.c */
void userinfo(struct RexxMsg *mess);
void motesinfo(struct RexxMsg *mess);
void chgmote(struct RexxMsg *mess);
void writemeet(struct Mote *motpek);
void nikparse(struct RexxMsg *mess);
void senaste(struct RexxMsg *mess);
void sysinfo(struct RexxMsg *mess);
void rexxreadcfg(struct RexxMsg *mess);
void handlerexx(struct RexxMsg *mess);
int parsenamn(char *skri);
int matchar(char *skrivet,char *facit);
char *hittaefter(char *strang);
int parsemot(char *skri);
int parsearea(char *skri);
int parsenyckel(char *skri);
struct Fil *parsefil(char *skri,int area);
char *getusername(int nummer);
int userexists(int nummer);
int getuserstatus(int nummer);
void kominfo(struct RexxMsg *mess);
void filinfo(struct RexxMsg *mess);
void areainfo(struct RexxMsg *mess);
void chguser(struct RexxMsg *mess);
void skapafil(struct RexxMsg *mess);
int valnamn(char *,int);

/* Prototypes for functions defined in NiKHost2.c */
int readtexthead(int nummer,struct Header *head);
int writetexthead(int nummer,struct Header *head);
void rexxnodeinfo(struct RexxMsg *mess);
void rexxnextfile(struct RexxMsg *mess);
void rexxraderafil(struct RexxMsg *mess);
void createtext(struct RexxMsg *mess);
int updatenextletter(int user);
void createletter(struct RexxMsg *mess);
void textinfo(struct RexxMsg *mess);
void nextunread(struct RexxMsg *mess);
void freeeditlist(void);
struct Mote *getmotpek(int);
char *getmotnamn(int);
void meetright(struct RexxMsg *);
void meetmember(struct RexxMsg *);
void chgmeetright(struct RexxMsg *);
void chgfile(struct RexxMsg *);
int parsegrupp(char *);
void keyinfo(struct RexxMsg *);
void getdir(struct RexxMsg *);
int choosedir(int, char *, int);
void rexxPurgeOldTexts(struct RexxMsg *);
void movefile(struct RexxMsg *);
void rexxnextpatternfile(struct RexxMsg *);

/* Prototypes for functions defined in NiKHost3.c */
void rxSendUserMessage(struct RexxMsg *mess);
void rexxstatusinfo(struct RexxMsg *);
void rexxarearight(struct RexxMsg *);
void sortbps(long *bps[], long *);
void swapbps(long *bps, long *);
void rexxstatusinfo(struct RexxMsg *);
void rexxsysteminfo(struct RexxMsg *);
int arearatt(int, int, struct User *);
void rexxmarktextread(struct RexxMsg *);
void rexxmarktextunread(struct RexxMsg *);
void rexxmarktext(struct RexxMsg *mess, int desiredUnreadStatus);
void rexxconsoletext(struct RexxMsg *);
void rexxcheckuserpassword(struct RexxMsg *);

/* NodeComm.c */
void writeinfo(void);
void setnodestate(struct NiKMess *);
long sendnodemess(short, long, long, long, long);
