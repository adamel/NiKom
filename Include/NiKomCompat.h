#ifndef NIKOMCOMPAT_H
#define NIKOMCOMPAT_H
/*
 * Handle differences between different compilers and platforms.
 */

#if defined(__AMIGA__) || defined(_AMIGA) || defined(AMIGA) || defined(__SASC)
# ifndef NIKOM_AMIGA
#  define NIKOM_AMIGA 1
# endif
#endif

/*
 * Standard fixed-width integer types.
 * Use <stdint.h> where available and provide C89 fallbacks for older
 * Amiga compilers (SAS/C 6.58, GCC 2.95.3).
 */
#if defined(HAVE_STDINT_H) || \
    (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L) || \
    (defined(__GNUC__) && __GNUC__ >= 3)
# include <stdint.h>
#else
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef long int32_t;
typedef unsigned long uint32_t;
typedef long intptr_t;
typedef unsigned long uintptr_t;
#endif

#ifdef NIKOM_AMIGA
# ifdef __GNUC__
typedef struct LocaleBase NiKomLocaleType;
# else
typedef struct Library NiKomLocaleType;
# endif

/* SAS/C specific functions. */
# ifndef __SASC
int dfind(struct FileInfoBlock *info, const char *name, int attr);
long getft(char *name);
int stcgfn(char *node, const char *name);
# endif
#endif /* NIKOM_AMIGA */

/*
 * Support argument passing in registers.
 *
 * GCC needs the register specification after the parameter type and
 * name, while SAS/C needs it before. In the source we specify
 * registers twice, and let the preprocessor decide which one to use.
 */
#ifdef NIKOM_AMIGA
# ifdef __GNUC__
#  define AASM
#  define __a0
#  define __a1
#  define __a6
#  define __d0
#  define __d1
#  define __d2
#  define AREG(reg) asm(#reg)
# else
#  define AASM __asm
#  define AREG(reg)
# endif
#else
# ifndef TRUE
#  define TRUE 1
# endif
# ifndef FALSE
#  define FALSE 0
# endif
# ifndef EXEC_TYPES_H
#  define EXEC_TYPES_H
# endif
# ifndef TAG_USER
#  define TAG_USER 0x80000000UL
# endif
# ifndef min
#  define min(a, b) (((a) < (b)) ? (a) : (b))
# endif
# ifndef max
#  define max(a, b) (((a) > (b)) ? (a) : (b))
# endif
typedef int8_t BYTE;
typedef uint8_t UBYTE;
typedef int16_t WORD;
typedef uint16_t UWORD;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef char *STRPTR;
typedef void *APTR;
typedef int16_t BOOL;
typedef int16_t SHORT;
typedef uint16_t USHORT;
# define AASM
# define __a0
# define __a1
# define __a6
# define __d0
# define __d1
# define __d2
# define AREG(reg)
# define __saveds
#endif

/* Header files. */
#if defined(NIKOM_AMIGA) && !defined(__SASC)
# define HAVE_PROTO_ALIB_H	1
#endif

/* Far pointer and alignment handling. */
#if defined(__GNUC__) || !defined(NIKOM_AMIGA)
# define __far
#endif

#if defined(NIKOM_AMIGA) && defined(__GNUC__)
# define __aligned __attribute__((aligned(4)))
#elif !defined(NIKOM_AMIGA)
# define __aligned
#endif

/* Thread-local storage qualifier for per-node globals on non-Amiga. */
#if defined(NIKOM_AMIGA)
# define NIKOM_TLS
#elif defined(__GNUC__)
# define NIKOM_TLS __thread
#else
# define NIKOM_TLS
#endif

#ifndef NIKOM_AMIGA
# include <time.h>
struct tm *NiKomLocalTime(const time_t *timep);
# define localtime(tp) NiKomLocalTime(tp)
#endif

#endif /* NIKOMCOMPAT_H */
