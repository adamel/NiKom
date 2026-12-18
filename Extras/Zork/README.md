# Zork (Infocom) Door Example

`ExtKom600.nik` provides a `ZORK [<nr>]` external ARexx command that lists
Zork 1–3 when invoked without arguments, or launches `dfrotz` over `runfifo`
(POSIX PTY) with `-R` restricting save/restore/transcript files to each user's
own `NiKom:Users/<id/100>/<id>/Zork` directory.

## Installation

Copy `ExtKom600.nik` into the instance's `rexx/` directory and append the
command definition to `DatoCfg/Commands.cfg`:

```ini
N=ZORK
S=1
#=600
A=#
```

Or install it interactively against a running `nikomd` instance using
`InstallExtKom.rexx`:

```sh
nikom-run <instance> rx InstallExtKom /path/to/ExtKom600.nik
```

To include it in `Lista kommandon` / `List commands`, add an entry to
`Texter/svenska/ListCommands.txt`:

```text
Zork                   - Spela Zork 1, 2 eller 3
```

and `Texter/english/ListCommands.txt`:

```text
Zork                   - Play Zork 1, 2 or 3
```
