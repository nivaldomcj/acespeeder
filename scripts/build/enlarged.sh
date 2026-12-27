#!/usr/bin/env bash
# Puts the textures that were enlarged from the player's own copy into a data
# folder, for the settings' new look, if there are any (docs/dev.md). The game
# has the original's for all that aren't there.
#
#   scripts/build/enlarged.sh <data folder>
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

readonly FROM=game-files/enlarged/textures

if (($# != 1)); then
  echo "usage: $0 <data folder>" >&2
  exit 2
fi
readonly TO=$1/enlarged

rm -rf "$TO"
shopt -s nullglob nocaseglob
textures=("$FROM"/*.bmp)
if ((${#textures[@]} == 0)); then
  echo "== No enlarged textures: the new look has the original's"
  exit 0
fi
echo "== Taking ${#textures[@]} enlarged textures along"
mkdir -p "$TO"
for texture in "${textures[@]}"; do
  # Only what is in it: a cloud's folder adds notes to its files that an
  # app's signature refuses.
  cat "$texture" >"$TO/$(basename "$texture")"
done
