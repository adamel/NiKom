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

# DatoCfg/Möten.dat (handle both ISO-8859-1 0xF6/0xD6 and UTF-8 casing variants)
if [ -d "$ROOT/DatoCfg" ]; then
  moten_utf8=$(printf 'M\303\266ten.dat')
  moten_utf8_nfd=$(printf 'Mo\314\210ten.dat')
  moten_l1_up=$(printf 'M\366ten.dat')
  moten_l1_lo=$(printf 'm\366ten.dat')
  moten_l1_cap=$(printf 'M\326TEN.DAT')
  moten_utf8_lo=$(printf 'm\303\266ten.dat')
  moten_utf8_lo_nfd=$(printf 'mo\314\210ten.dat')
  moten_utf8_cap=$(printf 'M\303\226TEN.DAT')
  moten_utf8_cap_nfd=$(printf 'MO\314\210TEN.DAT')
  moten_matches=0
  moten_found=""
  moten_has_exact=0
  for path in "$ROOT/DatoCfg"/*; do
    [ -e "$path" ] || [ -L "$path" ] || continue
    base=${path##*/}
    if [ "$base" = "$moten_utf8" ] || [ "$base" = "$moten_utf8_nfd" ]; then
      moten_has_exact=1
      moten_matches=$((moten_matches + 1))
      continue
    fi
    base_low=$(to_lower "$base")
    if [ "$base" = "$moten_l1_up" ] || [ "$base" = "$moten_l1_lo" ] || \
       [ "$base_low" = "$(to_lower "$moten_l1_cap")" ] || \
       [ "$base" = "$moten_utf8_lo" ] || [ "$base" = "$moten_utf8_lo_nfd" ] || \
       [ "$base_low" = "$(to_lower "$moten_utf8_cap")" ] || \
       [ "$base_low" = "$(to_lower "$moten_utf8_cap_nfd")" ] || \
       [ "$base_low" = "$(to_lower "$moten_utf8")" ]; then
      moten_matches=$((moten_matches + 1))
      moten_found="$base"
    fi
  done
  if [ "$moten_has_exact" -eq 0 ] && [ "$moten_matches" -eq 1 ]; then
    src="$ROOT/DatoCfg/$moten_found"
    dst="$ROOT/DatoCfg/$moten_utf8"
    if [ "$DRY_RUN" -eq 1 ]; then
      printf 'WOULD RENAME: %s -> %s\n' "$src" "$dst"
    else
      tmp="$dst.casetmp.$$"
      mv "$src" "$tmp" && mv "$tmp" "$dst"
      printf 'RENAMED: %s -> %s\n' "$src" "$dst"
    fi
  elif [ "$moten_matches" -gt 1 ]; then
    printf 'SKIP (multiple casings): %s/%s\n' "$ROOT/DatoCfg" "$moten_utf8" >&2
  fi
fi

# Moten/{Head,Text,Extensions}<N>.dat
if [ -d "$ROOT/Moten" ]; then
  for path in "$ROOT/Moten"/*; do
    [ -e "$path" ] || [ -L "$path" ] || continue
    base=${path##*/}
    base_low=$(to_lower "$base")
    want=""
    case "$base_low" in
      head*.dat) want="Head${base_low#head}" ;;
      text*.dat) want="Text${base_low#text}" ;;
      extensions*.dat) want="Extensions${base_low#extensions}" ;;
    esac
    if [ -n "$want" ] && [ "$base" != "$want" ]; then
      fix_entry "$ROOT/Moten" "$want"
    fi
  done
fi

# Users/<d>/<u>/{Data,UnreadTexts,Bitmap0,Notifications,Lapp}
if [ -d "$ROOT/Users" ]; then
  for ddir in "$ROOT/Users"/*; do
    [ -d "$ddir" ] || continue
    for udir in "$ddir"/*; do
      [ -d "$udir" ] || continue
      for uf in Data UnreadTexts Bitmap0 Notifications Lapp; do
        fix_entry "$udir" "$uf"
      done
    done
  done
fi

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
