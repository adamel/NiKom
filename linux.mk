# Native Linux build rules (Phase 3a scaffolding).
# Builds the Platform compatibility layer and portable UtilLib modules
# without touching Amiga SAS/C or m68k-amigaos-gcc object files.

CC = gcc
AR = ar
ARFLAGS = rcs
RM = rm -f
MKDIR_P = mkdir -p

INCLUDES = -IInclude -IPlatform -IUtilLib
DEFINES = -D_POSIX_C_SOURCE=200809L

PLATFORM_CFLAGS = -std=c89 -Wall -Wextra -pedantic -O2 $(DEFINES) $(INCLUDES)
UTIL_CFLAGS = -std=c89 -Wall -Wextra -Wno-unused -Wno-sign-compare -Wno-char-subscripts -O2 $(DEFINES) $(INCLUDES)

PLATFORM_SRCS = \
	Platform/PlatformList.c \
	Platform/PlatformExec.c \
	Platform/PlatformDOS.c \
	Platform/PlatformString.c \
	Platform/NiKomSerialize.c

PLATFORM_OBJS = $(PLATFORM_SRCS:.c=.o)
PLATFORM_LIB = Platform/libnikomplatform.a

UTIL_OBJDIR = UtilLib/build-linux
UTIL_SRCS = \
	UtilLib/CommandParser.c \
	UtilLib/ConfigUtils.c \
	UtilLib/DateUtils.c \
	UtilLib/DiskUtils.c \
	UtilLib/FileAreaUtils.c \
	UtilLib/IntList.c \
	UtilLib/ServerMemUtils.c \
	UtilLib/Stack.c \
	UtilLib/StringUtils.c \
	UtilLib/Trie.c

UTIL_OBJS = $(patsubst UtilLib/%.c,$(UTIL_OBJDIR)/%.o,$(UTIL_SRCS))
UTIL_LIB = $(UTIL_OBJDIR)/libnikomutils.a

.PHONY: all platform util clean

all: platform util

platform: $(PLATFORM_LIB)

util: $(UTIL_LIB)

$(PLATFORM_LIB): $(PLATFORM_OBJS)
	$(AR) $(ARFLAGS) $@ $(PLATFORM_OBJS)

Platform/%.o: Platform/%.c
	$(CC) $(PLATFORM_CFLAGS) -c $< -o $@

$(UTIL_OBJDIR):
	$(MKDIR_P) $(UTIL_OBJDIR)

$(UTIL_LIB): $(UTIL_OBJS)
	$(AR) $(ARFLAGS) $@ $(UTIL_OBJS)

$(UTIL_OBJDIR)/%.o: UtilLib/%.c | $(UTIL_OBJDIR)
	$(CC) $(UTIL_CFLAGS) -c $< -o $@

clean:
	$(RM) $(PLATFORM_OBJS) $(PLATFORM_LIB)
	$(RM) -r $(UTIL_OBJDIR)
