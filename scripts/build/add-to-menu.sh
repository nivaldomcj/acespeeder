#!/usr/bin/env bash
# Adds the game to the desktop's list of programs, or takes it out again with
# --remove. build.sh puts this script next to the game. Run it again after
# moving the folder.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

# The name the game gives its window (src/app/Main.cpp): so the desktop knows
# that they belong together.
readonly NAME=com.nivaldomcj.acespeeder
readonly PLACE=${XDG_DATA_HOME:-$HOME/.local/share}/applications
readonly ENTRY=$PLACE/$NAME.desktop

case ${1:-} in
  "") ;;
  --remove)
    rm -f "$ENTRY"
    echo "AceSpeeder! is no longer in the list of programs."
    exit
    ;;
  *)
    echo "usage: $0 [--remove]" >&2
    exit 2
    ;;
esac

if [[ ! -x AceSpeeder ]]; then
  echo "add-to-menu: there is no AceSpeeder in $PWD" >&2
  exit 1
fi
# GNOME doesn't find a program in such a folder.
if [[ $PWD == *%* ]]; then
  echo "add-to-menu: move the game to a folder without a % in its name: $PWD" >&2
  exit 1
fi
# A desktop entry reads some signs in a path in its own way, twice in Exec.
text=${PWD//\\/\\\\}
command=$(sed 's/[\\"$`]/\\&/g; s/\\/\\\\/g' <<<"$PWD")
mkdir -p "$PLACE"
cat >"$ENTRY" <<END
[Desktop Entry]
Type=Application
Name=AceSpeeder!
Exec="$command/AceSpeeder"
Icon=$text/AceSpeeder.png
Categories=Game;ArcadeGame;
StartupWMClass=$NAME
END
echo "AceSpeeder! is in the list of programs now."
