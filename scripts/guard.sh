#!/usr/bin/env bash
# Refuses game material in git: files from the player's copy, anything
# extracted or made from it, and big binaries. The folders and file types
# below follow the "game material" part of .gitignore: change both together.
#
#   scripts/guard.sh --staged   files staged for the next commit (the hook)
#   scripts/guard.sh --all      every file git tracks or would add
#
# The only exceptions, each by its path, are the README's two pictures of the
# port.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"

readonly MAX_BYTES=$((1024 * 1024))
# The folders, and links that go by their names.
readonly BLOCKED_DIRS='^(originals|extracted|analysis|captures|game-files|private|\.vm)(/|$)'
# The last one is any name as a CD's file system writes it (README.TXT;1).
readonly BLOCKED_TYPES='(\.(exe|ex_|dll|cab|x|bmp|png|jpe?g|gif|webp|ico|wav|mid|midi|dat|sav)|\.rea-bundle\.json|;[0-9]+)$'

readonly EXCEPTIONS='^docs/pictures/(before-after|touch)\.webp$'

case "${1:-}" in
  --staged) mode=staged ;;
  --all) mode=all ;;
  *)
    echo "usage: $0 --staged | --all" >&2
    exit 2
    ;;
esac

# NUL-separated: git would otherwise quote paths with non-ASCII characters
# ("\343\202..."), and the patterns below would never match them.
listFiles() {
  if [[ $mode == staged ]]; then
    git diff --cached --name-only -z --diff-filter=ACMR
  else
    git ls-files -z --cached --others --exclude-standard
  fi
}

# Prints the file's size in bytes; fails when git cannot read it.
fileSize() {
  if [[ $mode == staged ]]; then
    git cat-file -s ":$1"
  elif [[ -f $1 ]]; then
    wc -c <"$1" | tr -d ' '
  else
    echo 0 # tracked but deleted from the working tree
  fi
}

# The list goes through a file so that a failing git command stops the guard
# here; a process substitution would hide its exit status.
list=$(mktemp)
trap 'rm -f "$list"' EXIT
listFiles >"$list"

problems=0
while IFS= read -r -d '' file; do
  reason=""
  # An exception is the very name, but what is refused, in any case.
  shopt -u nocasematch
  [[ ! $file =~ $EXCEPTIONS ]] || continue
  shopt -s nocasematch
  if [[ $file =~ $BLOCKED_DIRS ]]; then
    reason="folder for game material"
  elif [[ $file =~ $BLOCKED_TYPES ]]; then
    reason="file type of game material"
  elif ! size=$(fileSize "$file"); then
    reason="cannot read its size"
  elif ((size > MAX_BYTES)); then
    reason="larger than 1 MiB"
  fi
  if [[ -n $reason ]]; then
    echo "guard: $file: $reason" >&2
    problems=1
  fi
done <"$list"

if ((problems)); then
  echo "guard: refused; game material never goes into git (AGENTS.md)." >&2
  exit 1
fi
