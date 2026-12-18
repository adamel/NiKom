#!/bin/sh
# Normalize directory and file casing in an existing NiKom installation
# to match the canonical casing expected on case-sensitive filesystems.
#
# Usage: normalize-case.sh [-n] [nikom-root]
#   -n          Dry run (print planned renames without modifying files)
#   nikom-root  Path to NiKom directory (default: $NIKOM_ROOT or .)

set -eu

DRY_RUN=0
if [ "${1:-}" = "-n" ]; then
  DRY_RUN=1
  shift
fi

if [ $# -gt 1 ]; then
  printf 'Usage: %s [-n] [nikom-root]\n' "$0" >&2
  exit 2
fi

ROOT="${1:-${NIKOM_ROOT:-.}}"
if [ ! -d "$ROOT" ]; then
  printf 'Error: directory not found: %s\n' "$ROOT" >&2
  exit 1
fi

to_lower() {
  printf '%s' "$1" | LC_ALL=C tr 'A-Z' 'a-z'
}

# Rename a single entry inside $1 matching $2 (case-insensitively) to $2.
fix_entry() {
  dir="$1"
  want="$2"
  [ -d "$dir" ] || return 0

  want_low=$(to_lower "$want")
  matches=0
  found=""

  for path in "$dir"/* "$dir"/.*; do
    [ -e "$path" ] || [ -L "$path" ] || continue
    base=${path##*/}
    [ "$base" = "." ] || [ "$base" = ".." ] && continue
    base_low=$(to_lower "$base")
    if [ "$base_low" = "$want_low" ]; then
      matches=$((matches + 1))
      found="$base"
    fi
  done

  if [ "$matches" -eq 0 ] || [ "$found" = "$want" ]; then
    return 0
  fi

  if [ "$matches" -gt 1 ]; then
    printf 'SKIP (multiple casings): %s/%s\n' "$dir" "$want" >&2
    return 0
  fi

  src="$dir/$found"
  dst="$dir/$want"
  if [ "$DRY_RUN" -eq 1 ]; then
    printf 'WOULD RENAME: %s -> %s\n' "$src" "$dst"
    return 0
  fi

  # Two-step rename handles case-insensitive filesystems (e.g. macOS APFS).
  tmp="$dst.casetmp.$$"
  mv "$src" "$tmp" && mv "$tmp" "$dst"
  printf 'RENAMED: %s -> %s\n' "$src" "$dst"
}

# Top-level directories
for d in Catalogs DatoCfg FidoComments Lappar Log Manualer Moten Privat \
         RexxTools Texter Tools Users bin libs rexx; do
  fix_entry "$ROOT" "$d"
done

# DatoCfg/
for f in Areor Commands.cfg ConNode.cfg NiKomFido.cfg NodeTypes.cfg \
         Nycklar.cfg SerNode.cfg Status.cfg StyleSheets.cfg System.cfg \
         Areor.dat ConferenceTexts.dat Grupper.dat LegacyConversion.dat \
         Senaste.dat Sysinfo.dat Textmot.dat; do
  fix_entry "$ROOT/DatoCfg" "$f"
done

# Catalogs/
fix_entry "$ROOT/Catalogs" "svenska"
fix_entry "$ROOT/Catalogs/svenska" "NiKom.catalog"

# Log/
for f in Fido.log System.log Usage.log; do
  fix_entry "$ROOT/Log" "$f"
done

# Texter/
for f in Login.txt english svenska; do
  fix_entry "$ROOT/Texter" "$f"
done
for lang in english svenska; do
  for f in 2Errors.txt Bulletin.txt EditorHelp.txt FileKeyHelp.txt Help.txt \
           Info.txt ListCommands.txt Logout.txt NewUser.txt OutOfTime.txt \
           Tips.txt; do
    fix_entry "$ROOT/Texter/$lang" "$f"
  done
done

# rexx/ExtKom*.nik
if [ -d "$ROOT/rexx" ]; then
  for path in "$ROOT/rexx"/*; do
    [ -e "$path" ] || [ -L "$path" ] || continue
    base=${path##*/}
    base_low=$(to_lower "$base")
    case "$base_low" in
      extkom*.nik)
        rest=${base_low#extkom}
        want="ExtKom$rest"
        if [ "$base" != "$want" ]; then
          fix_entry "$ROOT/rexx" "$want"
        fi
        ;;
    esac
  done
fi
