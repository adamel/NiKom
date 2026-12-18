# NetHack Door Example

`ExtKom601.nik` provides a `NETHACK` external ARexx command that launches
NetHack over `runfifo` (POSIX PTY, with `Ctrl-C` prompting to quit cleanly)
in an isolated per-instance playground (`$NIKOM_ROOT/Nethack`) with shell
escapes (`!`), wizard mode, explore mode, and external pagers disabled.

Each BBS user plays as `user<id>` with their own save game while sharing the
instance's high-score table and bones files.

## Installation

Copy `ExtKom601.nik` into the instance's `rexx/` directory and append the
command definition to `DatoCfg/Commands.cfg`:

```ini
N=NETHACK
S=1
#=601
```

Or install it interactively against a running `nikomd` instance using
`InstallExtKom.rexx`:

```sh
nikom-run <instance> rx InstallExtKom /path/to/ExtKom601.nik
```

To include it in `Lista kommandon` / `List commands`, add an entry to
`Texter/svenska/ListCommands.txt`:

```text
Nethack                - Spela nethack
```

and `Texter/english/ListCommands.txt`:

```text
Nethack                - Play NetHack
```
