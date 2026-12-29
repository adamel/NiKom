#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <exec/types.h>
#include <rexx/storage.h>
#include <utility/tagitem.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <dos/dos.h>
#include <dos/exall.h>
#else
#include <time.h>
#include "PlatformDOS.h"
#include "PlatformExec.h"
#endif
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "NiKomStr.h"
#include "NiKomSerialize.h"

int deleteDir(char *dirname);

struct Library *NiKomBase;

/* A minimal user with name "Sysop" and password "sysop". */
struct User userData = {
	0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,0L,
	"Sysop","","","","","","hX62xN2A/dI0Q",
	100,25,0,"-->","","",""
};
struct SysInfo sysInfo;
struct UnreadTexts unreadTexts;

void createDirOrDie(char *dirname) {
  BPTR lock;
  struct FileInfoBlock __aligned fib;
  
  if((lock = Lock(dirname, ACCESS_READ))) {
    if(!Examine(lock, &fib)) {
      printf("Could not examine %s\n", dirname);
      UnLock(lock);
      exit(10);
    }
    UnLock(lock);
    if(fib.fib_DirEntryType <= 0) {
      printf("Can't create dir %s, there is a file with the same name.\n", dirname);
      exit(10);
    }
    return;
  }
  if(!(lock=CreateDir(dirname))) {
    printf("Couldn't create directory %s\n", dirname);
    exit(10);
  }
  UnLock(lock);
  printf("Created directory %s\n", dirname);
}

void createFile(char *filename, void *data, int size) {
  FILE *fp;
  if((fp = fopen(filename, "wb"))) {
    if(size > 0) {
      fwrite(data, size, 1, fp);
    }
    fclose(fp);
  } else {
    printf("Could not write %s\n", filename);
    exit(10);
  }
  printf("Created file %s\n", filename);
}

void createZeroFilledFile(char *filename, int size) {
  void *data;

  data = malloc(size);
  memset(data, 0, size);
  createFile(filename, data, size);
  free(data);
}

void createEmptyFile(char *filename) {
  createFile(filename, NULL, 0);
}

void initSysop(void) {
  long tid;
#ifndef NIKOM_AMIGA
  uint8_t userBuf[NIKOM_DISK_USER_SIZE];
  uint8_t unreadBuf[NIKOM_DISK_UNREADTEXTS_SIZE];
#endif

  createDirOrDie("NiKom:Users");
  createDirOrDie("NiKom:Users/0");
  createDirOrDie("NiKom:Users/0/0");

  time(&tid);
  userData.forst_in=tid;
  userData.senast_in=tid;
#ifdef NIKOM_AMIGA
  createFile("NiKom:Users/0/0/Data", &userData, sizeof(struct User));
#else
  NiKomPackUser(userBuf, &userData);
  createFile("NiKom:Users/0/0/Data", userBuf, NIKOM_DISK_USER_SIZE);
#endif

  unreadTexts.bitmapStartText = 0;
  memset(unreadTexts.bitmap, 0xff, UNREADTEXTS_BITMAPSIZE/8);
  memset(unreadTexts.lowestPossibleUnreadText, 0, MAXMOTE * sizeof(long));
#ifdef NIKOM_AMIGA
  createFile("NiKom:Users/0/0/UnreadTexts", &unreadTexts, sizeof(struct UnreadTexts));
#else
  NiKomPackUnreadTexts(unreadBuf, &unreadTexts);
  createFile("NiKom:Users/0/0/UnreadTexts", unreadBuf, NIKOM_DISK_UNREADTEXTS_SIZE);
#endif

  createFile("NiKom:Users/0/0/.firstletter", "0", 1);
  createFile("NiKom:Users/0/0/.nextletter", "0", 1);
}

void initFiles(void) {
  initSysop();
  createDirOrDie("NiKom:DatoCfg");
  createDirOrDie("NiKom:Moten");
  createDirOrDie("NiKom:Log");
  createDirOrDie("NiKom:Catalogs");
  createZeroFilledFile("NiKom:DatoCfg/Sysinfo.dat", NIKOM_DISK_SYSINFO_SIZE);
  createEmptyFile("NiKom:DatoCfg/Möten.dat");
  createEmptyFile("NiKom:DatoCfg/ConferenceTexts.dat");
  createEmptyFile("NiKom:DatoCfg/Areor.dat");
  createEmptyFile("NiKom:DatoCfg/Grupper.dat");
  createZeroFilledFile("NiKom:DatoCfg/Senaste.dat", NIKOM_DISK_INLOGGNING_SIZE * MAXSENASTE);
}

int deleteFile(char *filename) {
  BPTR lock;

  if(!(lock = Lock(filename, ACCESS_READ))) {
    // Can't get lock, assume it doesn't exist.
    return 1;
  }
  UnLock(lock);
  if(!DeleteFile(filename)) {
    printf("Couldn't delete file/dir '%s'\n", filename);
    return 0;
  }
  printf("Deleted file/dir '%s'\n", filename);
  return 1;
}

void deleteFileOrDie(char *filename) {
  if(!deleteFile(filename)) {
    exit(10);
  }
}

#ifdef NIKOM_AMIGA
int handleExAllResult(struct ExAllControl *ec, struct ExAllData *ed, char *dirname) {
  char filename[100];
  int success;
  if(ec->eac_Entries == 0) {
    return 1;
  }
  while(ed != NULL) {
    sprintf(filename, "%s/%s", dirname, ed->ed_Name);
    if(ed->ed_Type < 0) {
      success = deleteFile(filename);
    } else {
      success = deleteDir(filename);
    }
    if(!success) {
      return 0;
    }
    ed=ed->ed_Next;
  }
  return 1;
}

#endif

int deleteDir(char *dirname) {
#ifndef NIKOM_AMIGA
  BPTR lock;
  struct FileInfoBlock fib;
  char filename[256];
  int success = TRUE;
  if(!(lock = Lock(dirname, ACCESS_READ))) return 1;
  printf("Deleting all files in directory %s\n", dirname);
  if(Examine(lock, &fib)) {
    while(ExNext(lock, &fib)) {
      sprintf(filename, "%s/%s", dirname, fib.fib_FileName);
      if(fib.fib_DirEntryType < 0) success = deleteFile(filename);
      else success = deleteDir(filename);
      if(!success) break;
    }
  }
  UnLock(lock);
  if(success) success = deleteFile(dirname);
  return success;
#else
  char __aligned buffer[2048];
  struct ExAllControl *ec;
  int moreFromExAll, success = TRUE;
  BPTR lock;

  if(!(lock = Lock(dirname, ACCESS_READ))) {
    return 1;
  }
  printf("Deleting all files in directory %s\n", dirname);

  ec = (struct ExAllControl *) AllocDosObject(DOS_EXALLCONTROL, NULL);
  ec->eac_LastKey=0L;
  ec->eac_MatchString=NULL;
  ec->eac_MatchFunc=NULL;
  do {
    moreFromExAll = ExAll(lock, (struct ExAllData *)buffer, 2048, ED_TYPE, ec);
    if(!handleExAllResult(ec, (struct ExAllData *) buffer, dirname)) {
      success = FALSE;
      break;
    }
  } while(moreFromExAll);
  
  UnLock(lock);
  FreeDosObject(DOS_EXALLCONTROL,ec);
  if(success) {
    success = deleteFile(dirname);
  }
  return success;
#endif
}

void deleteDirOrDie(char *dirname) {
  if(!deleteDir(dirname)) {
    exit(10);
  }
}

void clearFiles(void) {
  deleteDirOrDie("NiKom:Users");
  deleteDirOrDie("NiKom:Moten");
  deleteFileOrDie("NiKom:DatoCfg/Sysinfo.dat");
  deleteFileOrDie("NiKom:DatoCfg/Möten.dat");
  deleteFileOrDie("NiKom:DatoCfg/ConferenceTexts.dat");
  deleteFileOrDie("NiKom:DatoCfg/Areor.dat");
  deleteFileOrDie("NiKom:DatoCfg/Grupper.dat");
  deleteFileOrDie("NiKom:DatoCfg/Senaste.dat");
}

int main(int argc, char **argv) {
  char input[20];
  int count=0;

  printf("The following files/dirs will be reset/deleted:\n");
  printf(" Users\n");
  printf(" Moten\n");
  printf(" DatoCfg/Sysinfo.dat\n");
  printf(" DatoCfg/Möten.dat\n");
  printf(" DatoCfg/ConferenceTexts.dat\n");
  printf(" DatoCfg/Areor.dat\n");
  printf(" DatoCfg/Grupper.dat\n");
  printf(" DatoCfg/Senaste.dat\n\n");
  printf("Is this ok? (y/N) ");
  while((input[count++] = getchar()) != '\n');
  if(input[0] != 'y' && input[0] != 'Y') {
    printf("Nope!\n");
    return 0;
  }

  printf("Yep!\n\n");
  printf("Creating files necessary for NiKom to start up, please wait...\n");
  fflush(stdout);
  clearFiles();
  initFiles();
  printf("Done!\n");

  return 0;
}

