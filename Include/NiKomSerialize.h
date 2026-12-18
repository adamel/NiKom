#ifndef NIKOMSERIALIZE_H
#define NIKOMSERIALIZE_H

#include "NiKomCompat.h"
#include "NiKomStr.h"

/*
 * Explicit Amiga m68k 32-bit big-endian on-disk sizes (2-byte alignment,
 * matching SAS/C 6.58 and m68k-amigaos-gcc).
 */
#define NIKOM_DISK_MINNODE_SIZE             8
#define NIKOM_DISK_MINLIST_SIZE             12

#define NIKOM_DISK_SYSINFO_SIZE             452
#define NIKOM_DISK_MOTE_SIZE                314
#define NIKOM_DISK_USER_SIZE                888
#define NIKOM_DISK_HEADER_SIZE              200
#define NIKOM_DISK_HEADEREXTENSIONITEM_SIZE 68
#define NIKOM_DISK_HEADEREXTENSION_SIZE     274
#define NIKOM_DISK_AREA_SIZE                1006
#define NIKOM_DISK_DISKFIL_SIZE             168
#define NIKOM_DISK_INLOGGNING_SIZE          18
#define NIKOM_DISK_USERGROUP_SIZE           56
#define NIKOM_DISK_UNREADTEXTS_SIZE         12292

/*
 * Pack/unpack helpers converting between in-memory structs and exact
 * Amiga m68k 32-bit big-endian .dat records.
 *
 * On Amiga (big-endian 32-bit m68k), these expand directly to memcpy().
 * On non-Amiga hosts, they serialize exact byte offsets via
 * Platform/NiKomSerialize.c; embedded MinNode/MinList fields and trailing
 * padding bytes are zeroed.
 *
 * Note: HeaderExtensionItem.data is copied verbatim as 64 raw bytes.
 * Callers interpreting typed payloads such as HeaderExtension_Reaction
 * must perform 32-bit big-endian conversion on the payload elements.
 */
#ifdef NIKOM_AMIGA

#include <string.h>

#define NiKomPackSysInfo(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct SysInfo)))
#define NiKomUnpackSysInfo(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct SysInfo)))

#define NiKomPackMote(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct Mote)))
#define NiKomUnpackMote(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct Mote)))

#define NiKomPackUser(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct User)))
#define NiKomUnpackUser(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct User)))

#define NiKomPackHeader(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct Header)))
#define NiKomUnpackHeader(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct Header)))

#define NiKomPackHeaderExtension(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct HeaderExtension)))
#define NiKomUnpackHeaderExtension(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct HeaderExtension)))

#define NiKomPackArea(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct Area)))
#define NiKomUnpackArea(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct Area)))

#define NiKomPackDiskFil(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct DiskFil)))
#define NiKomUnpackDiskFil(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct DiskFil)))

#define NiKomPackInloggning(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct Inloggning)))
#define NiKomUnpackInloggning(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct Inloggning)))

#define NiKomPackUserGroup(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct UserGroup)))
#define NiKomUnpackUserGroup(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct UserGroup)))

#define NiKomPackUnreadTexts(buf, src) \
  ((void)memcpy((buf), (src), sizeof(struct UnreadTexts)))
#define NiKomUnpackUnreadTexts(dst, buf) \
  ((void)memcpy((dst), (buf), sizeof(struct UnreadTexts)))

#define NiKomReadSysInfo(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct SysInfo))
#define NiKomWriteSysInfo(fh, src) \
  Write((fh), (void *)(src), sizeof(struct SysInfo))

#define NiKomReadMote(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct Mote))
#define NiKomWriteMote(fh, src) \
  Write((fh), (void *)(src), sizeof(struct Mote))

#define NiKomReadUser(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct User))
#define NiKomWriteUser(fh, src) \
  Write((fh), (void *)(src), sizeof(struct User))

#define NiKomReadHeader(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct Header))
#define NiKomWriteHeader(fh, src) \
  Write((fh), (void *)(src), sizeof(struct Header))

#define NiKomReadHeaderExtension(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct HeaderExtension))
#define NiKomWriteHeaderExtension(fh, src) \
  Write((fh), (void *)(src), sizeof(struct HeaderExtension))

#define NiKomReadArea(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct Area))
#define NiKomWriteArea(fh, src) \
  Write((fh), (void *)(src), sizeof(struct Area))

#define NiKomReadDiskFil(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct DiskFil))
#define NiKomWriteDiskFil(fh, src) \
  Write((fh), (void *)(src), sizeof(struct DiskFil))

#define NiKomReadInloggning(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct Inloggning))
#define NiKomWriteInloggning(fh, src) \
  Write((fh), (void *)(src), sizeof(struct Inloggning))

#define NiKomReadUserGroup(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct UserGroup))
#define NiKomWriteUserGroup(fh, src) \
  Write((fh), (void *)(src), sizeof(struct UserGroup))

#define NiKomReadUnreadTexts(fh, dst) \
  Read((fh), (void *)(dst), sizeof(struct UnreadTexts))
#define NiKomWriteUnreadTexts(fh, src) \
  Write((fh), (void *)(src), sizeof(struct UnreadTexts))

#define NiKomReadInloggningArray(fh, dst, count) \
  Read((fh), (void *)(dst), sizeof(struct Inloggning) * (count))
#define NiKomWriteInloggningArray(fh, src, count) \
  Write((fh), (void *)(src), sizeof(struct Inloggning) * (count))

#define NiKomReadAreaArray(fh, dst, count) \
  Read((fh), (void *)(dst), sizeof(struct Area) * (count))
#define NiKomWriteAreaArray(fh, src, count) \
  Write((fh), (void *)(src), sizeof(struct Area) * (count))

#define NiKomReadBE16Array(fh, dst, count) \
  Read((fh), (void *)(dst), sizeof(int16_t) * (count))
#define NiKomWriteBE16Array(fh, src, count) \
  Write((fh), (void *)(src), sizeof(int16_t) * (count))

#else /* !NIKOM_AMIGA */

#include <stddef.h>
#include "PlatformDOS.h"

void NiKomPackSysInfo(uint8_t *buf, const struct SysInfo *src);
void NiKomUnpackSysInfo(struct SysInfo *dst, const uint8_t *buf);

void NiKomPackMote(uint8_t *buf, const struct Mote *src);
void NiKomUnpackMote(struct Mote *dst, const uint8_t *buf);

void NiKomPackUser(uint8_t *buf, const struct User *src);
void NiKomUnpackUser(struct User *dst, const uint8_t *buf);

void NiKomPackHeader(uint8_t *buf, const struct Header *src);
void NiKomUnpackHeader(struct Header *dst, const uint8_t *buf);

void NiKomPackHeaderExtension(uint8_t *buf, const struct HeaderExtension *src);
void NiKomUnpackHeaderExtension(struct HeaderExtension *dst,
                                const uint8_t *buf);

void NiKomPackArea(uint8_t *buf, const struct Area *src);
void NiKomUnpackArea(struct Area *dst, const uint8_t *buf);

void NiKomPackDiskFil(uint8_t *buf, const struct DiskFil *src);
void NiKomUnpackDiskFil(struct DiskFil *dst, const uint8_t *buf);

void NiKomPackInloggning(uint8_t *buf, const struct Inloggning *src);
void NiKomUnpackInloggning(struct Inloggning *dst, const uint8_t *buf);

void NiKomPackUserGroup(uint8_t *buf, const struct UserGroup *src);
void NiKomUnpackUserGroup(struct UserGroup *dst, const uint8_t *buf);

void NiKomPackUnreadTexts(uint8_t *buf, const struct UnreadTexts *src);
void NiKomUnpackUnreadTexts(struct UnreadTexts *dst, const uint8_t *buf);

int32_t NiKomReadSysInfo(BPTR fh, struct SysInfo *dst);
int32_t NiKomWriteSysInfo(BPTR fh, const struct SysInfo *src);

int32_t NiKomReadMote(BPTR fh, struct Mote *dst);
int32_t NiKomWriteMote(BPTR fh, const struct Mote *src);

int32_t NiKomReadUser(BPTR fh, struct User *dst);
int32_t NiKomWriteUser(BPTR fh, const struct User *src);

int32_t NiKomReadHeader(BPTR fh, struct Header *dst);
int32_t NiKomWriteHeader(BPTR fh, const struct Header *src);

int32_t NiKomReadHeaderExtension(BPTR fh, struct HeaderExtension *dst);
int32_t NiKomWriteHeaderExtension(BPTR fh, const struct HeaderExtension *src);

int32_t NiKomReadArea(BPTR fh, struct Area *dst);
int32_t NiKomWriteArea(BPTR fh, const struct Area *src);

int32_t NiKomReadDiskFil(BPTR fh, struct DiskFil *dst);
int32_t NiKomWriteDiskFil(BPTR fh, const struct DiskFil *src);

int32_t NiKomReadInloggning(BPTR fh, struct Inloggning *dst);
int32_t NiKomWriteInloggning(BPTR fh, const struct Inloggning *src);

int32_t NiKomReadUserGroup(BPTR fh, struct UserGroup *dst);
int32_t NiKomWriteUserGroup(BPTR fh, const struct UserGroup *src);

int32_t NiKomReadUnreadTexts(BPTR fh, struct UnreadTexts *dst);
int32_t NiKomWriteUnreadTexts(BPTR fh, const struct UnreadTexts *src);

int32_t NiKomReadInloggningArray(BPTR fh, struct Inloggning *dst, size_t count);
int32_t NiKomWriteInloggningArray(BPTR fh, const struct Inloggning *src,
                                  size_t count);

int32_t NiKomReadAreaArray(BPTR fh, struct Area *dst, size_t count);
int32_t NiKomWriteAreaArray(BPTR fh, const struct Area *src, size_t count);

int32_t NiKomReadBE16Array(BPTR fh, short *dst, size_t count);
int32_t NiKomWriteBE16Array(BPTR fh, const short *src, size_t count);

#endif /* NIKOM_AMIGA */

#endif /* NIKOMSERIALIZE_H */
