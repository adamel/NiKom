#include "NiKomSerialize.h"

#ifndef NIKOM_AMIGA

#include <stddef.h>
#include <string.h>
#include "NiKomEndian.h"

static void put_be16_at(uint8_t *buf, size_t off, int16_t val) {
  NiKomPutBE16(buf + off, (uint16_t)val);
}

static void put_be32_at(uint8_t *buf, size_t off, int32_t val) {
  NiKomPutBE32(buf + off, (uint32_t)val);
}

static int16_t get_be16_at(const uint8_t *buf, size_t off) {
  return (int16_t)NiKomGetBE16(buf + off);
}

static int32_t get_be32_at(const uint8_t *buf, size_t off) {
  return (int32_t)NiKomGetBE32(buf + off);
}

static long get_ube32_at(const uint8_t *buf, size_t off) {
  return (long)(uint32_t)NiKomGetBE32(buf + off);
}

void NiKomPackSysInfo(uint8_t *buf, const struct SysInfo *src) {
  size_t i;

  memset(buf, 0, NIKOM_DISK_SYSINFO_SIZE);
  put_be32_at(buf, 0, (int32_t)src->hightext);
  put_be32_at(buf, 4, (int32_t)src->lowtext);
  put_be32_at(buf, 8, (int32_t)src->inloggningar);
  put_be32_at(buf, 12, (int32_t)src->skrivna);
  put_be32_at(buf, 16, (int32_t)src->lasta);
  put_be32_at(buf, 20, (int32_t)src->uloads);
  put_be32_at(buf, 24, (int32_t)src->dloads);
  put_be32_at(buf, 28, (int32_t)src->radbytes);
  put_be32_at(buf, 32, (int32_t)src->lowbrev);
  put_be32_at(buf, 36, (int32_t)src->highbrev);
  put_be32_at(buf, 40, (int32_t)src->radbytesbrev);
  put_be32_at(buf, 44, (int32_t)src->users);
  put_be16_at(buf, 48, (int16_t)src->moten);
  put_be16_at(buf, 50, (int16_t)src->areor);
  for (i = 0; i < 50; i++) {
    put_be32_at(buf, 52 + i * 4, (int32_t)src->bps[i]);
    put_be32_at(buf, 252 + i * 4, (int32_t)src->antbps[i]);
  }
}

void NiKomUnpackSysInfo(struct SysInfo *dst, const uint8_t *buf) {
  size_t i;

  dst->hightext = get_be32_at(buf, 0);
  dst->lowtext = get_be32_at(buf, 4);
  dst->inloggningar = get_be32_at(buf, 8);
  dst->skrivna = get_be32_at(buf, 12);
  dst->lasta = get_be32_at(buf, 16);
  dst->uloads = get_be32_at(buf, 20);
  dst->dloads = get_be32_at(buf, 24);
  dst->radbytes = get_be32_at(buf, 28);
  dst->lowbrev = get_be32_at(buf, 32);
  dst->highbrev = get_be32_at(buf, 36);
  dst->radbytesbrev = get_be32_at(buf, 40);
  dst->users = get_be32_at(buf, 44);
  dst->moten = get_be16_at(buf, 48);
  dst->areor = get_be16_at(buf, 50);
  for (i = 0; i < 50; i++) {
    dst->bps[i] = get_be32_at(buf, 52 + i * 4);
    dst->antbps[i] = get_be32_at(buf, 252 + i * 4);
  }
}

void NiKomPackMote(uint8_t *buf, const struct Mote *src) {
  memset(buf, 0, NIKOM_DISK_MOTE_SIZE);
  /* Bytes 0..7: mot_node (left zeroed). */
  put_be32_at(buf, 8, (int32_t)src->skapat_tid);
  put_be32_at(buf, 12, (int32_t)src->grupper);
  put_be32_at(buf, 16, (int32_t)src->skapat_av);
  put_be32_at(buf, 20, (int32_t)src->mad);
  put_be32_at(buf, 24, (int32_t)src->sortpri);
  put_be32_at(buf, 28, (int32_t)src->lowtext);
  put_be32_at(buf, 32, (int32_t)src->domain);
  put_be32_at(buf, 36, (int32_t)src->texter);
  put_be32_at(buf, 40, (int32_t)src->renumber_offset);
  put_be32_at(buf, 44, (int32_t)src->reserv1);
  put_be32_at(buf, 48, (int32_t)src->reserv2);
  put_be32_at(buf, 52, (int32_t)src->reserv3);
  put_be32_at(buf, 56, (int32_t)src->reserv4);
  put_be32_at(buf, 60, (int32_t)src->reserv5);
  put_be16_at(buf, 64, (int16_t)src->gren);
  put_be16_at(buf, 66, (int16_t)src->status);
  put_be16_at(buf, 68, (int16_t)src->charset);
  put_be16_at(buf, 70, (int16_t)src->nummer);
  buf[72] = (uint8_t)src->type;
  memcpy(buf + 73, src->namn, 41);
  memcpy(buf + 114, src->origin, 70);
  memcpy(buf + 184, src->tagnamn, 50);
  memcpy(buf + 234, src->dir, 80);
}

void NiKomUnpackMote(struct Mote *dst, const uint8_t *buf) {
  memset(&dst->mot_node, 0, sizeof(dst->mot_node));
  dst->skapat_tid = get_be32_at(buf, 8);
  dst->grupper = get_ube32_at(buf, 12);
  dst->skapat_av = get_be32_at(buf, 16);
  dst->mad = get_be32_at(buf, 20);
  dst->sortpri = get_be32_at(buf, 24);
  dst->lowtext = get_be32_at(buf, 28);
  dst->domain = get_be32_at(buf, 32);
  dst->texter = get_be32_at(buf, 36);
  dst->renumber_offset = get_be32_at(buf, 40);
  dst->reserv1 = get_be32_at(buf, 44);
  dst->reserv2 = get_be32_at(buf, 48);
  dst->reserv3 = get_be32_at(buf, 52);
  dst->reserv4 = get_be32_at(buf, 56);
  dst->reserv5 = get_be32_at(buf, 60);
  dst->gren = get_be16_at(buf, 64);
  dst->status = get_be16_at(buf, 66);
  dst->charset = get_be16_at(buf, 68);
  dst->nummer = get_be16_at(buf, 70);
  dst->type = (char)buf[72];
  memcpy(dst->namn, buf + 73, 41);
  memcpy(dst->origin, buf + 114, 70);
  memcpy(dst->tagnamn, buf + 184, 50);
  memcpy(dst->dir, buf + 234, 80);
}

void NiKomPackUser(uint8_t *buf, const struct User *src) {
  memset(buf, 0, NIKOM_DISK_USER_SIZE);
  put_be32_at(buf, 0, (int32_t)src->tot_tid);
  put_be32_at(buf, 4, (int32_t)src->forst_in);
  put_be32_at(buf, 8, (int32_t)src->senast_in);
  put_be32_at(buf, 12, (int32_t)src->read);
  put_be32_at(buf, 16, (int32_t)src->skrivit);
  put_be32_at(buf, 20, (int32_t)src->flaggor);
  put_be32_at(buf, 24, (int32_t)src->former_textpek);
  put_be32_at(buf, 28, (int32_t)src->brevpek);
  put_be32_at(buf, 32, (int32_t)src->grupper);
  put_be32_at(buf, 36, (int32_t)src->defarea);
  put_be32_at(buf, 40, (int32_t)src->downloadbytes);
  put_be32_at(buf, 44, (int32_t)src->chrset);
  put_be32_at(buf, 48, (int32_t)src->uploadbytes);
  put_be32_at(buf, 52, (int32_t)src->styleSheet);
  put_be32_at(buf, 56, (int32_t)src->upload);
  put_be32_at(buf, 60, (int32_t)src->download);
  put_be32_at(buf, 64, (int32_t)src->loggin);
  put_be32_at(buf, 68, (int32_t)src->shell);
  memcpy(buf + 72, src->namn, 41);
  memcpy(buf + 113, src->gata, 41);
  memcpy(buf + 154, src->postadress, 41);
  memcpy(buf + 195, src->land, 41);
  memcpy(buf + 236, src->telefon, 21);
  memcpy(buf + 257, src->annan_info, 61);
  memcpy(buf + 318, src->losen, 16);
  buf[334] = (uint8_t)src->status;
  buf[335] = (uint8_t)src->rader;
  buf[336] = (uint8_t)src->language;
  memcpy(buf + 337, src->prompt, 6);
  memcpy(buf + 343, src->motratt, MAXMOTE / 8);
  memcpy(buf + 599, src->motmed, MAXMOTE / 8);
  memcpy(buf + 855, src->vote, MAXVOTE);
  /* Byte 887: trailing alignment padding (left zeroed). */
}

void NiKomUnpackUser(struct User *dst, const uint8_t *buf) {
  dst->tot_tid = get_be32_at(buf, 0);
  dst->forst_in = get_be32_at(buf, 4);
  dst->senast_in = get_be32_at(buf, 8);
  dst->read = get_be32_at(buf, 12);
  dst->skrivit = get_be32_at(buf, 16);
  dst->flaggor = get_ube32_at(buf, 20);
  dst->former_textpek = get_be32_at(buf, 24);
  dst->brevpek = get_be32_at(buf, 28);
  dst->grupper = get_ube32_at(buf, 32);
  dst->defarea = get_be32_at(buf, 36);
  dst->downloadbytes = get_be32_at(buf, 40);
  dst->chrset = get_be32_at(buf, 44);
  dst->uploadbytes = get_be32_at(buf, 48);
  dst->styleSheet = get_be32_at(buf, 52);
  dst->upload = get_be32_at(buf, 56);
  dst->download = get_be32_at(buf, 60);
  dst->loggin = get_be32_at(buf, 64);
  dst->shell = get_be32_at(buf, 68);
  memcpy(dst->namn, buf + 72, 41);
  memcpy(dst->gata, buf + 113, 41);
  memcpy(dst->postadress, buf + 154, 41);
  memcpy(dst->land, buf + 195, 41);
  memcpy(dst->telefon, buf + 236, 21);
  memcpy(dst->annan_info, buf + 257, 61);
  memcpy(dst->losen, buf + 318, 16);
  dst->status = (char)buf[334];
  dst->rader = (char)buf[335];
  dst->language = (unsigned char)buf[336];
  memcpy(dst->prompt, buf + 337, 6);
  memcpy(dst->motratt, buf + 343, MAXMOTE / 8);
  memcpy(dst->motmed, buf + 599, MAXMOTE / 8);
  memcpy(dst->vote, buf + 855, MAXVOTE);
}

void NiKomPackHeader(uint8_t *buf, const struct Header *src) {
  size_t i;

  memset(buf, 0, NIKOM_DISK_HEADER_SIZE);
  put_be16_at(buf, 0, (int16_t)src->rader);
  put_be16_at(buf, 2, (int16_t)src->mote);
  put_be16_at(buf, 4, (int16_t)src->extensionIndex);
  put_be32_at(buf, 6, (int32_t)src->person);
  for (i = 0; i < MAXKOM; i++) {
    put_be32_at(buf, 10 + i * 4, (int32_t)src->kom_av[i]);
  }
  put_be32_at(buf, 70, (int32_t)src->kom_till_per);
  put_be32_at(buf, 74, (int32_t)src->nummer);
  put_be32_at(buf, 78, (int32_t)src->textoffset);
  put_be32_at(buf, 82, (int32_t)src->tid);
  for (i = 0; i < MAXKOM; i++) {
    put_be32_at(buf, 86 + i * 4, (int32_t)src->kom_i[i]);
  }
  put_be32_at(buf, 146, (int32_t)src->kom_till_nr);
  put_be32_at(buf, 150, (int32_t)src->root_text);
  put_be32_at(buf, 154, (int32_t)src->footNote);
  memcpy(buf + 158, src->arende, 41);
  /* Byte 199: trailing alignment padding (left zeroed). */
}

void NiKomUnpackHeader(struct Header *dst, const uint8_t *buf) {
  size_t i;

  dst->rader = get_be16_at(buf, 0);
  dst->mote = get_be16_at(buf, 2);
  dst->extensionIndex = get_be16_at(buf, 4);
  dst->person = get_be32_at(buf, 6);
  for (i = 0; i < MAXKOM; i++) {
    dst->kom_av[i] = get_be32_at(buf, 10 + i * 4);
  }
  dst->kom_till_per = get_be32_at(buf, 70);
  dst->nummer = get_be32_at(buf, 74);
  dst->textoffset = (intptr_t)get_be32_at(buf, 78);
  dst->tid = get_be32_at(buf, 82);
  for (i = 0; i < MAXKOM; i++) {
    dst->kom_i[i] = get_be32_at(buf, 86 + i * 4);
  }
  dst->kom_till_nr = get_be32_at(buf, 146);
  dst->root_text = get_be32_at(buf, 150);
  dst->footNote = get_be32_at(buf, 154);
  memcpy(dst->arende, buf + 158, 41);
}

void NiKomPackHeaderExtension(uint8_t *buf, const struct HeaderExtension *src) {
  size_t i;

  memset(buf, 0, NIKOM_DISK_HEADEREXTENSION_SIZE);
  put_be16_at(buf, 0, (int16_t)src->nextIndex);
  for (i = 0; i < 4; i++) {
    size_t off = 2 + i * NIKOM_DISK_HEADEREXTENSIONITEM_SIZE;
    put_be32_at(buf, off, (int32_t)src->items[i].type);
    memcpy(buf + off + 4, src->items[i].data, 64);
  }
}

void NiKomUnpackHeaderExtension(struct HeaderExtension *dst,
                                const uint8_t *buf) {
  size_t i;

  dst->nextIndex = get_be16_at(buf, 0);
  for (i = 0; i < 4; i++) {
    size_t off = 2 + i * NIKOM_DISK_HEADEREXTENSIONITEM_SIZE;
    dst->items[i].type = (enum HeaderExtensionType)get_be32_at(buf, off);
    memcpy(dst->items[i].data, buf + off + 4, 64);
  }
}

void NiKomPackArea(uint8_t *buf, const struct Area *src) {
  memset(buf, 0, NIKOM_DISK_AREA_SIZE);
  /* Bytes 0..11: ar_list (left zeroed). */
  put_be32_at(buf, 12, (int32_t)src->skapad_tid);
  put_be32_at(buf, 16, (int32_t)src->skapad_av);
  put_be32_at(buf, 20, (int32_t)src->senast_ul);
  put_be32_at(buf, 24, (int32_t)src->senast_dl);
  put_be32_at(buf, 28, (int32_t)src->grupper);
  put_be32_at(buf, 32, (int32_t)src->flaggor);
  put_be32_at(buf, 36, (int32_t)src->reserv2);
  put_be32_at(buf, 40, (int32_t)src->reserv3);
  put_be32_at(buf, 44, (int32_t)src->reserv4);
  put_be16_at(buf, 48, (int16_t)src->filer);
  put_be16_at(buf, 50, (int16_t)src->mote);
  memcpy(buf + 52, src->namn, 41);
  memcpy(buf + 93, src->dir, sizeof(src->dir));
  memcpy(buf + 749, src->nycklar, sizeof(src->nycklar));
  buf[1005] = (uint8_t)src->status;
}

void NiKomUnpackArea(struct Area *dst, const uint8_t *buf) {
  memset(&dst->ar_list, 0, sizeof(dst->ar_list));
  dst->skapad_tid = get_be32_at(buf, 12);
  dst->skapad_av = get_be32_at(buf, 16);
  dst->senast_ul = get_be32_at(buf, 20);
  dst->senast_dl = get_be32_at(buf, 24);
  dst->grupper = get_ube32_at(buf, 28);
  dst->flaggor = get_ube32_at(buf, 32);
  dst->reserv2 = get_be32_at(buf, 36);
  dst->reserv3 = get_be32_at(buf, 40);
  dst->reserv4 = get_be32_at(buf, 44);
  dst->filer = get_be16_at(buf, 48);
  dst->mote = get_be16_at(buf, 50);
  memcpy(dst->namn, buf + 52, 41);
  memcpy(dst->dir, buf + 93, sizeof(dst->dir));
  memcpy(dst->nycklar, buf + 749, sizeof(dst->nycklar));
  dst->status = (char)buf[1005];
}

void NiKomPackDiskFil(uint8_t *buf, const struct DiskFil *src) {
  memset(buf, 0, NIKOM_DISK_DISKFIL_SIZE);
  /* Bytes 0..7: f_node (left zeroed). */
  put_be32_at(buf, 8, (int32_t)src->tid);
  put_be32_at(buf, 12, (int32_t)src->size);
  put_be32_at(buf, 16, (int32_t)src->senast_dl);
  put_be32_at(buf, 20, (int32_t)src->uppladdare);
  put_be32_at(buf, 24, (int32_t)src->dir);
  put_be32_at(buf, 28, (int32_t)src->flaggor);
  put_be32_at(buf, 32, (int32_t)src->validtime);
  put_be16_at(buf, 36, (int16_t)src->downloads);
  memcpy(buf + 38, src->namn, 41);
  memcpy(buf + 79, src->nycklar, MAXNYCKLAR / 8);
  buf[95] = (uint8_t)src->status;
  memcpy(buf + 96, src->beskr, 71);
  /* Byte 167: trailing alignment padding (left zeroed). */
}

void NiKomUnpackDiskFil(struct DiskFil *dst, const uint8_t *buf) {
  memset(&dst->f_node, 0, sizeof(dst->f_node));
  dst->tid = get_be32_at(buf, 8);
  dst->size = get_be32_at(buf, 12);
  dst->senast_dl = get_be32_at(buf, 16);
  dst->uppladdare = get_be32_at(buf, 20);
  dst->dir = get_be32_at(buf, 24);
  dst->flaggor = get_ube32_at(buf, 28);
  dst->validtime = get_be32_at(buf, 32);
  dst->downloads = get_be16_at(buf, 36);
  memcpy(dst->namn, buf + 38, 41);
  memcpy(dst->nycklar, buf + 79, MAXNYCKLAR / 8);
  dst->status = (char)buf[95];
  memcpy(dst->beskr, buf + 96, 71);
}

void NiKomPackInloggning(uint8_t *buf, const struct Inloggning *src) {
  memset(buf, 0, NIKOM_DISK_INLOGGNING_SIZE);
  put_be32_at(buf, 0, (int32_t)src->utloggtid);
  put_be32_at(buf, 4, (int32_t)src->anv);
  put_be16_at(buf, 8, (int16_t)src->tid_inloggad);
  put_be16_at(buf, 10, (int16_t)src->read);
  put_be16_at(buf, 12, (int16_t)src->write);
  put_be16_at(buf, 14, (int16_t)src->ul);
  put_be16_at(buf, 16, (int16_t)src->dl);
}

void NiKomUnpackInloggning(struct Inloggning *dst, const uint8_t *buf) {
  dst->utloggtid = get_be32_at(buf, 0);
  dst->anv = get_be32_at(buf, 4);
  dst->tid_inloggad = get_be16_at(buf, 8);
  dst->read = get_be16_at(buf, 10);
  dst->write = get_be16_at(buf, 12);
  dst->ul = get_be16_at(buf, 14);
  dst->dl = get_be16_at(buf, 16);
}

void NiKomPackUserGroup(uint8_t *buf, const struct UserGroup *src) {
  memset(buf, 0, NIKOM_DISK_USERGROUP_SIZE);
  /* Bytes 0..7: grupp_node (left zeroed). */
  memcpy(buf + 8, src->namn, 41);
  buf[49] = (uint8_t)src->flaggor;
  buf[50] = (uint8_t)src->autostatus;
  buf[51] = (uint8_t)src->nummer;
  put_be32_at(buf, 52, (int32_t)src->groupadmin);
}

void NiKomUnpackUserGroup(struct UserGroup *dst, const uint8_t *buf) {
  memset(&dst->grupp_node, 0, sizeof(dst->grupp_node));
  memcpy(dst->namn, buf + 8, 41);
  dst->flaggor = (char)buf[49];
  dst->autostatus = (char)buf[50];
  dst->nummer = (char)buf[51];
  dst->groupadmin = (int)get_be32_at(buf, 52);
}

void NiKomPackUnreadTexts(uint8_t *buf, const struct UnreadTexts *src) {
  size_t i;

  memset(buf, 0, NIKOM_DISK_UNREADTEXTS_SIZE);
  put_be32_at(buf, 0, (int32_t)src->bitmapStartText);
  memcpy(buf + 4, src->bitmap, UNREADTEXTS_BITMAPSIZE / 8);
  for (i = 0; i < MAXMOTE; i++) {
    put_be32_at(buf, 4100 + i * 4, (int32_t)src->lowestPossibleUnreadText[i]);
  }
}

void NiKomUnpackUnreadTexts(struct UnreadTexts *dst, const uint8_t *buf) {
  size_t i;

  dst->bitmapStartText = get_be32_at(buf, 0);
  memcpy(dst->bitmap, buf + 4, UNREADTEXTS_BITMAPSIZE / 8);
  for (i = 0; i < MAXMOTE; i++) {
    dst->lowestPossibleUnreadText[i] = get_be32_at(buf, 4100 + i * 4);
  }
}

#define NIKOM_DEF_DOS_IO(Name, Type, Size) \
int32_t NiKomRead##Name(BPTR fh, struct Type *dst) { \
  uint8_t buf[Size]; \
  int32_t res = Read(fh, buf, (int32_t)(Size)); \
  if (res == (int32_t)(Size)) { \
    NiKomUnpack##Name(dst, buf); \
  } \
  return res; \
} \
int32_t NiKomWrite##Name(BPTR fh, const struct Type *src) { \
  uint8_t buf[Size]; \
  NiKomPack##Name(buf, src); \
  return Write(fh, buf, (int32_t)(Size)); \
}

#define NIKOM_DEF_DOS_ARRAY_IO(Name, Type, Size) \
int32_t NiKomRead##Name##Array(BPTR fh, struct Type *dst, size_t count) { \
  size_t i; \
  int32_t total = 0; \
  for (i = 0; i < count; i++) { \
    int32_t res = NiKomRead##Name(fh, &dst[i]); \
    if (res < 0) { \
      return -1; \
    } \
    total += res; \
    if (res != (int32_t)(Size)) { \
      break; \
    } \
  } \
  return total; \
} \
int32_t NiKomWrite##Name##Array(BPTR fh, const struct Type *src, size_t count) { \
  size_t i; \
  int32_t total = 0; \
  for (i = 0; i < count; i++) { \
    int32_t res = NiKomWrite##Name(fh, &src[i]); \
    if (res < 0) { \
      return -1; \
    } \
    total += res; \
    if (res != (int32_t)(Size)) { \
      break; \
    } \
  } \
  return total; \
}

NIKOM_DEF_DOS_IO(SysInfo, SysInfo, NIKOM_DISK_SYSINFO_SIZE)
NIKOM_DEF_DOS_IO(Mote, Mote, NIKOM_DISK_MOTE_SIZE)
NIKOM_DEF_DOS_IO(User, User, NIKOM_DISK_USER_SIZE)
NIKOM_DEF_DOS_IO(Header, Header, NIKOM_DISK_HEADER_SIZE)
NIKOM_DEF_DOS_IO(HeaderExtension, HeaderExtension, NIKOM_DISK_HEADEREXTENSION_SIZE)
NIKOM_DEF_DOS_IO(Area, Area, NIKOM_DISK_AREA_SIZE)
NIKOM_DEF_DOS_IO(DiskFil, DiskFil, NIKOM_DISK_DISKFIL_SIZE)
NIKOM_DEF_DOS_IO(Inloggning, Inloggning, NIKOM_DISK_INLOGGNING_SIZE)
NIKOM_DEF_DOS_IO(UserGroup, UserGroup, NIKOM_DISK_USERGROUP_SIZE)
NIKOM_DEF_DOS_IO(UnreadTexts, UnreadTexts, NIKOM_DISK_UNREADTEXTS_SIZE)

NIKOM_DEF_DOS_ARRAY_IO(Inloggning, Inloggning, NIKOM_DISK_INLOGGNING_SIZE)
NIKOM_DEF_DOS_ARRAY_IO(Area, Area, NIKOM_DISK_AREA_SIZE)

int32_t NiKomReadBE16Array(BPTR fh, short *dst, size_t count) {
  size_t i;
  int32_t total = 0;

  for (i = 0; i < count; i++) {
    uint8_t buf[2];
    int32_t res = Read(fh, buf, 2);
    if (res < 0) {
      return -1;
    }
    total += res;
    if (res != 2) {
      break;
    }
    dst[i] = (short)NiKomGetBE16(buf);
  }
  return total;
}

int32_t NiKomWriteBE16Array(BPTR fh, const short *src, size_t count) {
  size_t i;
  int32_t total = 0;

  for (i = 0; i < count; i++) {
    uint8_t buf[2];
    int32_t res;
    NiKomPutBE16(buf, (uint16_t)src[i]);
    res = Write(fh, buf, 2);
    if (res < 0) {
      return -1;
    }
    total += res;
    if (res != 2) {
      break;
    }
  }
  return total;
}

#endif /* !NIKOM_AMIGA */
