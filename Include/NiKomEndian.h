#ifndef NIKOMENDIAN_H
#define NIKOMENDIAN_H

#include "NiKomCompat.h"

/*
 * Endianness detection and big-endian 16/32-bit helpers.
 *
 * On big-endian targets, byte-order conversion macros are no-ops.
 * On m68020+ Amiga targets, unaligned 16/32-bit accesses are supported
 * directly; elsewhere, portable shift-based byte operations are used.
 *
 * Note: Macro arguments must be free of side effects.
 */
#if defined(NIKOM_AMIGA) || \
    defined(__BIG_ENDIAN__) || \
    defined(__ARMEB__) || \
    (defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && \
     __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
# ifndef NIKOM_BIG_ENDIAN
#  define NIKOM_BIG_ENDIAN 1
# endif
#else
# ifndef NIKOM_LITTLE_ENDIAN
#  define NIKOM_LITTLE_ENDIAN 1
# endif
#endif

#define NIKOM_BSWAP16(x) \
  ((uint16_t)(((uint16_t)(x) >> 8) | ((uint16_t)(x) << 8)))

#define NIKOM_BSWAP32(x) \
  ((uint32_t)((((uint32_t)(x) & 0x000000FFUL) << 24) | \
              (((uint32_t)(x) & 0x0000FF00UL) << 8)  | \
              (((uint32_t)(x) & 0x00FF0000UL) >> 8)  | \
              (((uint32_t)(x) & 0xFF000000UL) >> 24)))

#ifdef NIKOM_BIG_ENDIAN
# define NIKOM_HTOBE16(x) ((uint16_t)(x))
# define NIKOM_BE16TOH(x) ((uint16_t)(x))
# define NIKOM_HTOBE32(x) ((uint32_t)(x))
# define NIKOM_BE32TOH(x) ((uint32_t)(x))
#else
# define NIKOM_HTOBE16(x) NIKOM_BSWAP16(x)
# define NIKOM_BE16TOH(x) NIKOM_BSWAP16(x)
# define NIKOM_HTOBE32(x) NIKOM_BSWAP32(x)
# define NIKOM_BE32TOH(x) NIKOM_BSWAP32(x)
#endif

#if defined(NIKOM_BIG_ENDIAN) && defined(NIKOM_AMIGA) && \
    (defined(_M68020) || defined(__mc68020__))

# define NiKomGetBE16(p) (*(const uint16_t *)(const void *)(p))
# define NiKomGetBE32(p) (*(const uint32_t *)(const void *)(p))

# define NiKomPutBE16(p, v) \
   do { *(uint16_t *)(void *)(p) = (uint16_t)(v); } while (0)

# define NiKomPutBE32(p, v) \
   do { *(uint32_t *)(void *)(p) = (uint32_t)(v); } while (0)

#else

# define NiKomGetBE16(p) \
   ((uint16_t)(((uint16_t)((const uint8_t *)(p))[0] << 8) | \
               ((uint16_t)((const uint8_t *)(p))[1])))

# define NiKomGetBE32(p) \
   ((uint32_t)(((uint32_t)((const uint8_t *)(p))[0] << 24) | \
               ((uint32_t)((const uint8_t *)(p))[1] << 16) | \
               ((uint32_t)((const uint8_t *)(p))[2] << 8)  | \
               ((uint32_t)((const uint8_t *)(p))[3])))

# define NiKomPutBE16(p, v) \
   do { \
     uint8_t *nik_be_p_ = (uint8_t *)(p); \
     uint16_t nik_be_v_ = (uint16_t)(v); \
     nik_be_p_[0] = (uint8_t)(nik_be_v_ >> 8); \
     nik_be_p_[1] = (uint8_t)(nik_be_v_ & 0xFFU); \
   } while (0)

# define NiKomPutBE32(p, v) \
   do { \
     uint8_t *nik_be_p_ = (uint8_t *)(p); \
     uint32_t nik_be_v_ = (uint32_t)(v); \
     nik_be_p_[0] = (uint8_t)(nik_be_v_ >> 24); \
     nik_be_p_[1] = (uint8_t)((nik_be_v_ >> 16) & 0xFFUL); \
     nik_be_p_[2] = (uint8_t)((nik_be_v_ >> 8) & 0xFFUL); \
     nik_be_p_[3] = (uint8_t)(nik_be_v_ & 0xFFUL); \
   } while (0)

#endif

#endif /* NIKOMENDIAN_H */
