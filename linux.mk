# Native POSIX (Linux/macOS) build rules for nikomd and CLI tools.
# Builds separate build-linux/ objects without touching Amiga SAS/C outputs.

CC = gcc
AR = ar
ARFLAGS = rcs
RM = rm -f
MKDIR_P = mkdir -p
FLEXCAT ?= flexcat
FLEXCATSD ?=
ifeq ($(FLEXCATSD),)
FLEXCAT_SD_FILE ?= $(firstword $(wildcard \
	/usr/lib/flexcat/CatComp_h.sd \
	/usr/local/lib/flexcat/CatComp_h.sd \
	/usr/share/flexcat/CatComp_h.sd \
	$(HOME)/inst/lib/flexcat/CatComp_h.sd \
	$(HOME)/lib/flexcat/CatComp_h.sd) CatComp_h.sd)
else
FLEXCAT_SD_FILE ?= $(FLEXCATSD)CatComp_h.sd
endif

CATALOG_HEADER = Include/CatalogDefaults.h
CATALOG_SV = Catalogs/svenska/NiKom.catalog

INCLUDES = -IInclude -IPlatform -IUtilLib -INiKomLib
DEFINES = -D_POSIX_C_SOURCE=200809L
GIT_HASH ?= $(shell git rev-parse --short HEAD 2>/dev/null)
NIKVERSION_CFLAGS = $(if $(strip $(GIT_HASH)),-DNIKOM_GIT_HASH=\"$(strip $(GIT_HASH))\")

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
LINK_GROUP_START =
LINK_GROUP_END =
else
LINK_GROUP_START = -Wl,--start-group
LINK_GROUP_END = -Wl,--end-group
endif

HAVE_REGINA ?= 1
ifeq ($(HAVE_REGINA),1)
REGINA_CFLAGS := $(shell command -v regina-config >/dev/null 2>&1 && regina-config --cflags)
REGINA_LIBS := $(shell command -v regina-config >/dev/null 2>&1 && regina-config --libs)
REXX_CFLAGS = -DNIKOM_HAVE_REGINA $(REGINA_CFLAGS)
REXX_LIBS = $(if $(strip $(REGINA_LIBS)),$(REGINA_LIBS),-lregina)
else
REXX_CFLAGS =
REXX_LIBS =
endif

OPTFLAGS ?= -O2 -g
EXTRA_CFLAGS ?=
EXTRA_LDFLAGS ?=

ifeq ($(SANITIZE),1)
SANITIZE_FLAGS ?= -fsanitize=address,undefined
SANITIZE_CC_OK := $(shell printf 'int main(void){return 0;}\n' | $(CC) $(SANITIZE_FLAGS) -x c - -o /dev/null >/dev/null 2>&1 && echo 1 || echo 0)
ifeq ($(SANITIZE_CC_OK),0)
ifneq ($(shell command -v clang 2>/dev/null),)
CC = clang
endif
endif
OPTFLAGS = -O1 -g -fno-omit-frame-pointer
EXTRA_CFLAGS += $(SANITIZE_FLAGS)
EXTRA_LDFLAGS += $(SANITIZE_FLAGS)
endif

PLATFORM_CFLAGS = -std=gnu89 -pthread -Wall -Wextra $(OPTFLAGS) $(DEFINES) $(INCLUDES) $(EXTRA_CFLAGS)
UTIL_CFLAGS = -std=gnu89 -pthread -fno-strict-aliasing -fsigned-char -Wall -Wextra -Wno-unused -Wno-sign-compare -Wno-char-subscripts $(OPTFLAGS) $(DEFINES) $(INCLUDES) $(EXTRA_CFLAGS)
NIKOMLIB_CFLAGS = $(UTIL_CFLAGS) -funsigned-char -DNIKOMLIB=1 -INiKomLib

PLATFORM_SRCS = \
	Platform/PlatformList.c \
	Platform/PlatformExec.c \
	Platform/PlatformDOS.c \
	Platform/PlatformString.c \
	Platform/PlatformTagItem.c \
	Platform/PlatformSync.c \
	Platform/PlatformLocale.c \
	Platform/PlatformIPC.c \
	Platform/PlatformCLI.c \
	Platform/NiKomSerialize.c

PLATFORM_OBJS = $(PLATFORM_SRCS:.c=.o)
PLATFORM_LIB = Platform/libnikomplatform.a

UTIL_OBJDIR = UtilLib/build-linux
UTIL_SRCS = \
	UtilLib/BTree.c \
	UtilLib/CommandParser.c \
	UtilLib/ConfigUtils.c \
	UtilLib/DateUtils.c \
	UtilLib/DiskMem.c \
	UtilLib/DiskUtils.c \
	UtilLib/FidoUtils.c \
	UtilLib/FileAreaUtils.c \
	UtilLib/IntList.c \
	UtilLib/Logging.c \
	UtilLib/Notifications.c \
	UtilLib/RexxUtils.c \
	UtilLib/ServerMemUtils.c \
	UtilLib/Stack.c \
	UtilLib/StringUtils.c \
	UtilLib/Trie.c \
	UtilLib/UserDataUtils.c \
	UtilLib/UserMessageUtils.c

UTIL_OBJS = $(patsubst UtilLib/%.c,$(UTIL_OBJDIR)/%.o,$(UTIL_SRCS))
UTIL_LIB = $(UTIL_OBJDIR)/libnikomutils.a

NIKOMLIB_OBJDIR = NiKomLib/build-linux
NIKOMLIB_SRCS = \
	NiKomLib/Conf.c \
	NiKomLib/ConferenceTexts.c \
	NiKomLib/Crypt.c \
	NiKomLib/Echo.c \
	NiKomLib/FCrypt.c \
	NiKomLib/Hash.c \
	NiKomLib/Lock.c \
	NiKomLib/Matrix.c \
	NiKomLib/NodeTypes.c \
	NiKomLib/ReadFidoText.c \
	NiKomLib/Terminal.c \
	NiKomLib/UnreadTexts.c \
	NiKomLib/Util.c

NIKOMLIB_OBJS = $(patsubst NiKomLib/%.c,$(NIKOMLIB_OBJDIR)/%.o,$(NIKOMLIB_SRCS)) \
	$(NIKOMLIB_OBJDIR)/PlatformNiKomLib.o
NIKOMLIB_LIB = $(NIKOMLIB_OBJDIR)/libnikom.a

SERVER_SRCS = \
	Server/Config.c \
	Server/Startup.c \
	Server/Shutdown.c \
	Server/NiKServer.c \
	Server/NiKHost.c \
	Server/NiKHost2.c \
	Server/NiKHost3.c \
	Server/NodeComm.c \
	Server/NiKVersion.c

NODES_OBJDIR = Nodes/build-linux
NODES_CFLAGS = $(UTIL_CFLAGS) -DNiKom_NUMBERS -DNiKom_STRINGS -DNIKOM_DAEMON_EMBEDDED -INodes
NODES_SRCS = \
	Nodes/ServerComm.c \
	Nodes/Terminal.c \
	Nodes/KOM.c \
	Nodes/NewUser.c \
	Nodes/CharacterSets.c \
	Nodes/Languages.c \
	Nodes/InfoFiles.c \
	Nodes/StyleSheets.c \
	Nodes/ConfCommon.c \
	Nodes/ConfHeaderExtensions.c \
	Nodes/OrgMeet.c \
	Nodes/FidoMeet.c \
	Nodes/Brev.c \
	Nodes/Cmd_KOM.c \
	Nodes/Cmd_Users.c \
	Nodes/Cmd_Conf.c \
	Nodes/Cmd_Misc.c \
	Nodes/NiKEditor.c \
	Nodes/NiKFuncs.c \
	Nodes/NiKFuncs2.c \
	Nodes/NiKFuncs3.c \
	Nodes/NiKFuncs4.c \
	Nodes/NiKFuncs5.c \
	Nodes/NiKFiles.c \
	Nodes/NiKOffline.c \
	Nodes/NiKRexx.c \
	Nodes/NiKTransfer.c \
	Nodes/NiKVersion.c
NODES_OBJS = $(patsubst Nodes/%.c,$(NODES_OBJDIR)/%.o,$(NODES_SRCS)) \
	$(NODES_OBJDIR)/PlatformIO.o \
	$(NODES_OBJDIR)/PlatformFifo.o \
	$(NODES_OBJDIR)/PlatformTransfer.o \
	$(NODES_OBJDIR)/PlatformNodeStubs.o
NODES_LIB = $(NODES_OBJDIR)/libnikomnodes.a

EMBED_OBJDIR = Server/build-linux/embedded
EMBED_SERVER_OBJS = $(patsubst Server/%.c,$(EMBED_OBJDIR)/%.o,$(SERVER_SRCS))
NIKOMD_BIN = nikomd

INIT_OBJDIR = InitNiKom/build-linux
INIT_BIN = $(INIT_OBJDIR)/InitNiKom

SETNODE_OBJDIR = Tools/SetNodeState/build-linux
SETNODE_BIN = $(SETNODE_OBJDIR)/SetNodeState

CRYPT_OBJDIR = Tools/CryptPasswords/build-linux
CRYPT_BIN = $(CRYPT_OBJDIR)/CryptPasswords

FIDO_OBJDIR = Tools/NiKomFido/build-linux
FIDO_BIN = $(FIDO_OBJDIR)/NiKomFido

RX_OBJDIR = Tools/NiKomRx/build-linux
RX_BIN = $(RX_OBJDIR)/nikom-rx

.PHONY: all catalogs platform util nikomlib nodes daemon tools clean

all: catalogs platform util nikomlib nodes $(NIKOMD_BIN) tools

catalogs: $(CATALOG_HEADER) $(CATALOG_SV)

$(CATALOG_HEADER): Catalogs/NiKom.cd
	$(FLEXCAT) $< $@=$(FLEXCAT_SD_FILE) QUIET || [ $$? -eq 5 ]
	test -s $@

$(CATALOG_SV): Catalogs/NiKom.cd Catalogs/NiKom_svenska.ct
	$(MKDIR_P) Catalogs/svenska
	$(FLEXCAT) Catalogs/NiKom.cd Catalogs/NiKom_svenska.ct CATALOG $@ QUIET || [ $$? -eq 5 ]
	test -s $@

daemon: $(NIKOMD_BIN)

tools: $(INIT_BIN) $(SETNODE_BIN) $(CRYPT_BIN) $(FIDO_BIN) $(RX_BIN)

platform: $(PLATFORM_LIB)

util: $(UTIL_LIB)

nikomlib: $(NIKOMLIB_LIB)


nodes: $(NODES_LIB)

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

$(NIKOMLIB_OBJDIR):
	$(MKDIR_P) $(NIKOMLIB_OBJDIR)

$(NIKOMLIB_LIB): $(NIKOMLIB_OBJS)
	$(AR) $(ARFLAGS) $@ $(NIKOMLIB_OBJS)

$(NIKOMLIB_OBJDIR)/%.o: NiKomLib/%.c | $(NIKOMLIB_OBJDIR)
	$(CC) $(NIKOMLIB_CFLAGS) -c $< -o $@

$(NIKOMLIB_OBJDIR)/PlatformNiKomLib.o: Platform/PlatformNiKomLib.c | $(NIKOMLIB_OBJDIR)
	$(CC) $(UTIL_CFLAGS) -c $< -o $@




$(NODES_OBJDIR):
	$(MKDIR_P) $(NODES_OBJDIR)

$(NODES_OBJS) $(EMBED_OBJDIR)/nikomd.o: $(CATALOG_HEADER)

$(NODES_LIB): $(NODES_OBJS)
	$(AR) $(ARFLAGS) $@ $(NODES_OBJS)

$(NODES_OBJDIR)/NiKVersion.o: Nodes/NiKVersion.c | $(NODES_OBJDIR)
	$(CC) $(NODES_CFLAGS) $(NIKVERSION_CFLAGS) -c $< -o $@

$(NODES_OBJDIR)/%.o: Nodes/%.c | $(NODES_OBJDIR)
	$(CC) $(NODES_CFLAGS) -c $< -o $@

$(NODES_OBJDIR)/PlatformIO.o: Platform/PlatformIO.c | $(NODES_OBJDIR)
	$(CC) $(NODES_CFLAGS) -c $< -o $@

$(NODES_OBJDIR)/PlatformFifo.o: Platform/PlatformFifo.c | $(NODES_OBJDIR)
	$(CC) $(NODES_CFLAGS) -c $< -o $@

$(NODES_OBJDIR)/PlatformTransfer.o: Platform/PlatformTransfer.c | $(NODES_OBJDIR)
	$(CC) $(NODES_CFLAGS) -c $< -o $@

$(NODES_OBJDIR)/PlatformNodeStubs.o: Platform/PlatformNodeStubs.c | $(NODES_OBJDIR)
	$(CC) $(NODES_CFLAGS) -c $< -o $@

$(EMBED_OBJDIR):
	$(MKDIR_P) $(EMBED_OBJDIR)

$(EMBED_OBJDIR)/%.o: Server/%.c | $(EMBED_OBJDIR)
	$(CC) $(UTIL_CFLAGS) -DNIKOM_DAEMON_EMBEDDED -IServer -c $< -o $@

$(EMBED_OBJDIR)/PlatformRexx.o: Platform/PlatformRexx.c | $(EMBED_OBJDIR)
	$(CC) $(PLATFORM_CFLAGS) $(REXX_CFLAGS) -c $< -o $@

$(EMBED_OBJDIR)/nikomd.o: Platform/nikomd.c | $(EMBED_OBJDIR)
	$(CC) $(NODES_CFLAGS) -c $< -o $@

$(NIKOMD_BIN): $(EMBED_OBJDIR)/nikomd.o $(EMBED_OBJDIR)/PlatformRexx.o $(EMBED_SERVER_OBJS) $(NODES_LIB) $(NIKOMLIB_LIB) $(UTIL_LIB) $(PLATFORM_LIB)
	$(CC) -pthread $(LDFLAGS) $(EXTRA_LDFLAGS) $(EMBED_OBJDIR)/nikomd.o $(EMBED_OBJDIR)/PlatformRexx.o $(EMBED_SERVER_OBJS) $(LINK_GROUP_START) $(NODES_LIB) $(NIKOMLIB_LIB) $(UTIL_LIB) $(PLATFORM_LIB) $(LINK_GROUP_END) $(REXX_LIBS) -lm -o $@

$(INIT_OBJDIR):
	$(MKDIR_P) $(INIT_OBJDIR)

$(INIT_BIN): InitNiKom/InitNiKom.c $(PLATFORM_LIB) | $(INIT_OBJDIR)
	$(CC) $(UTIL_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) InitNiKom/InitNiKom.c $(PLATFORM_LIB) -o $@

$(SETNODE_OBJDIR):
	$(MKDIR_P) $(SETNODE_OBJDIR)

$(SETNODE_BIN): Tools/SetNodeState/SetNodeState.c $(PLATFORM_LIB) | $(SETNODE_OBJDIR)
	$(CC) $(UTIL_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) Tools/SetNodeState/SetNodeState.c $(PLATFORM_LIB) -o $@

$(CRYPT_OBJDIR):
	$(MKDIR_P) $(CRYPT_OBJDIR)

$(CRYPT_BIN): Tools/CryptPasswords/CryptPasswords.c NiKomLib/FCrypt.c $(PLATFORM_LIB) | $(CRYPT_OBJDIR)
	$(CC) $(UTIL_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) Tools/CryptPasswords/CryptPasswords.c NiKomLib/FCrypt.c $(PLATFORM_LIB) -o $@

$(FIDO_OBJDIR):
	$(MKDIR_P) $(FIDO_OBJDIR)

$(FIDO_BIN): Tools/NiKomFido/NiKomFido.c $(PLATFORM_LIB) | $(FIDO_OBJDIR)
	$(CC) $(UTIL_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) Tools/NiKomFido/NiKomFido.c $(PLATFORM_LIB) -o $@

$(RX_OBJDIR):
	$(MKDIR_P) $(RX_OBJDIR)

$(RX_BIN): Tools/NiKomRx/nikom-rx.c $(PLATFORM_LIB) | $(RX_OBJDIR)
	$(CC) $(UTIL_CFLAGS) $(LDFLAGS) $(EXTRA_LDFLAGS) Tools/NiKomRx/nikom-rx.c $(PLATFORM_LIB) -o $@

clean:
	$(RM) $(PLATFORM_OBJS) $(PLATFORM_LIB) $(NIKOMD_BIN)
	$(RM) -r $(UTIL_OBJDIR) $(NIKOMLIB_OBJDIR) Server/build-linux $(NODES_OBJDIR) $(INIT_OBJDIR) $(SETNODE_OBJDIR) $(CRYPT_OBJDIR) $(FIDO_OBJDIR) $(RX_OBJDIR)
