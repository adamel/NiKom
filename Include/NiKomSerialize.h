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

#else /* !NIKOM_AMIGA */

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

#endif /* NIKOM_AMIGA */

#endif /* NIKOMSERIALIZE_H */
