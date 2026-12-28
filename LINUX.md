# NiKom Native Linux Port

NiKom can be built as a native, single-process multi-threaded Linux daemon
(`nikomd`) that is binary-compatible with Amiga m68k 32-bit big-endian `.dat`
files while keeping the native AmigaOS SAS/C 6.58 builds untouched.

## Building

Requires GCC (C89 + POSIX pthreads), GNU Make, `flexcat` (to generate
`Include/CatalogDefaults.h` and `Catalogs/svenska/NiKom.catalog`), and Regina REXX
(`regina-rexx-devel` / `libregina`; pass `HAVE_REGINA=0` to build
without REXX support):

```sh
make -f linux.mk
```

This produces:

- `nikomd` — multi-threaded Telnet BBS daemon (embedded `NiKServer` + nodes)
- `InitNiKom/build-linux/InitNiKom` — database initializer
- `Tools/SetNodeState/build-linux/SetNodeState` — CLI node-state tool
- `Tools/CryptPasswords/build-linux/CryptPasswords` — password encryption tool
- `Tools/NiKomFido/build-linux/NiKomFido` — FidoNet update/rescan CLI tool
- `Tools/NiKomRx/build-linux/nikom-rx` — CLI client to run REXX scripts (`RUNREXX`)
- `Platform/libnikomplatform.a`, `UtilLib/build-linux/libnikomutils.a`,
  `NiKomLib/build-linux/libnikom.a`, `Nodes/build-linux/libnikomnodes.a`

Clean all Linux build outputs (without touching Amiga `.o` or `Debug/` files):

```sh
make -f linux.mk clean
```

Build with AddressSanitizer and UndefinedBehaviorSanitizer instrumentation:

```sh
make -f linux.mk clean && make -f linux.mk SANITIZE=1
```

## Initializing a Fresh Database

```sh
mkdir -p /srv/nikom
echo y | NIKOM_ROOT=/srv/nikom ./InitNiKom/build-linux/InitNiKom
cp -a DistrSkeleton/DatoCfg/*.cfg /srv/nikom/DatoCfg/
cp -a DistrSkeleton/Texter /srv/nikom/
cp -a Catalogs/svenska /srv/nikom/Catalogs/
```

This creates the default `Sysop` account (password `sysop`).

> **Note:** When copying an existing Amiga BBS tree onto a case-sensitive Linux
> filesystem, rename `Datocfg` to `DatoCfg` if needed. Swedish ISO-8859-1
> filenames (such as `Möten.dat`) are mapped to UTF-8 automatically.
>
> **Timezones:** Both Amiga and Linux store timestamps via `time()` and format
> them via `localtime()`. SAS/C's `_tzset.c` defaults to `CST6CDT` (UTC-6) when
> no `TZ` environment variable is set on AmigaOS, so displayed times may differ
> by the host timezone offset unless `TZ` matches on both systems.

## Running `nikomd`

```sh
./nikomd --root /srv/nikom --port 2323 --bind 0.0.0.0 --socket /tmp/nikomd.sock
```

Run `./nikomd --help` for all options (`--root`, `--tmp`, `--port`, `--bind`,
`--socket`). Connect with any Telnet client on port `2323`. Send `SIGINT` or
`SIGTERM` (or `SHUTDOWN` on the control socket) for a clean shutdown that
flushes `Sysinfo.dat`.

## CLI Control Socket

When `--socket <path>` is enabled, `nikomd` accepts newline-delimited commands
over an `AF_UNIX` stream socket:

- `STATUS` — returns active node count and global `lowtext`/`hightext`
- `SETNODESTATE <node> <state>` — updates `nodestate` on an active node thread
- `SHUTDOWN` — requests a clean daemon shutdown
- `UPDATEFIDO`, `RESCANCONF <conf>`, `RESCANALLCONF`, `RENUMBERCONF <conf> <low>`,
  `INITCOMMENTS <conf>` — FidoNet maintenance commands (used by `NiKomFido`)
- `RUNREXX <script> [args...]` — executes a REXX script with `SAY` output
  streamed back (used by `nikom-rx` and `nikom-run <inst> rx`)

`SetNodeState` connects to this socket automatically (`--socket`, `$NIKOM_SOCKET`,
or `$NIKOM_TMP/nikomd.sock`):

```sh
./Tools/SetNodeState/build-linux/SetNodeState 0 LOGOUT --socket /tmp/nikomd.sock
```

## Status & Deferred Features

**Working:**
- Binary-compatible m68k 32-bit big-endian `.dat` read/write (`SysInfo`, `Mote`,
  `User`, `Header`, `HeaderExtension`, `Area`, `DiskFil`, `Inloggning`,
  `UserGroup`, `UnreadTexts`, `ConferenceTexts.dat`)
- Concurrent multi-user Telnet sessions (IAC negotiation, UTF-8 / ISO-8859-1)
- New user registration, login/logout, live login/logout notifications
- Forums, reading/writing/commenting (line & full-screen editors), private mail
- Amiga IFF `CTLG` `.catalog` localization (`Catalogs/svenska/NiKom.catalog`)
- `InitNiKom`, `CryptPasswords`, and Unix-socket `SetNodeState` / `NiKomFido`
- FidoNet modules (`BTree`, `ReadFidoText`, `Matrix`, `Echo`, `FidoMeet`) and
  startup Fido forum scanning
- ARexx scripts (`NiKom:rexx/ExtKom*.nik`), standalone CLI scripts
  (`nikom-rx` / `RUNREXX`), and `NIKOM` server REXX functions via embedded
  Regina REXX (`libregina`)
- `runfifo` / `runrawfifo` (`ExecFifo`) interactive shell/doors via POSIX PTY
- ZMODEM file transfers (`sendbinfile` / `recbinfile`, file-area `download` /
  `upload`, and offline `OFFDOWN` grab) via `lrzsz` (`sz` / `rz`) over Telnet
  8-bit binary mode
