#!/usr/bin/env bash
# Builds the game for this Mac from your copy of its installer: compiles our
# program, takes the game's files out of the installer and puts both in
# build/AceSpeeder.
#
#   ./build.sh [--font <arialb32.exe>] [--bank <file.dls or file.sf2>]
#     [acespeeder.exe]
#
# The installer is originals/acespeeder.exe unless you name another place.
# The game draws its text with Microsoft's Arial Black: the script downloads
# its free package, or takes yours (from --font or originals/arialb32.exe),
# and shows you its license first. The music plays with the instruments of
# your own system's sound bank, as in the original, or with those of the bank
# you name; without either, the script downloads a free one.
set -euo pipefail
readonly START=$PWD
cd "$(dirname "${BASH_SOURCE[0]}")"

readonly OUTPUT=build/AceSpeeder
readonly FONT_URL=https://downloads.sourceforge.net/corefonts/arialb32.exe
readonly FONT_CACHE=.cache/downloads/arialb32.exe
readonly SYSTEM_BANK=/System/Library/Components/CoreAudio.component/Contents/Resources/gs_instruments.dls
# GeneralUser GS 2.0.3, whose license allows its use in software.
readonly BANK_URL=https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/97049183643d5fc5a9322a69c5b09efb667c6c3a/GeneralUser-GS.sf2
readonly BANK_SHA256=9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe
readonly BANK_CACHE=.cache/downloads/GeneralUser-GS-2.0.3.sf2

fail() {
  echo "build: $1" >&2
  exit 1
}

# A path as the player typed it, from the folder they were in.
fromStart() {
  case $1 in
    /*) echo "$1" ;;
    *) echo "$START/$1" ;;
  esac
}

installer=$PWD/originals/acespeeder.exe
font=""
bank=""
while (($#)); do
  case $1 in
    --font)
      (($# >= 2)) || fail "--font needs the path of arialb32.exe"
      font=$(fromStart "$2")
      shift 2
      ;;
    --bank)
      (($# >= 2)) || fail "--bank needs the path of a .dls or .sf2 file"
      bank=$(fromStart "$2")
      [[ -f $bank ]] || fail "there is no sound bank at $bank"
      shift 2
      ;;
    -*) fail "usage: ./build.sh [--font <arialb32.exe>] [--bank <file>] [acespeeder.exe]" ;;
    *)
      installer=$(fromStart "$1")
      shift
      ;;
  esac
done

[[ $(uname) == Darwin ]] || fail "this script builds on macOS only"
xcrun --find clang++ >/dev/null 2>&1 || fail "install Xcode first"
for tool in cmake ninja; do
  command -v "$tool" >/dev/null ||
    fail "install $tool first (brew install cmake ninja)"
done
[[ -f $installer ]] ||
  fail "put your copy of the game's installer at $installer"

echo "== Building the game"
cmake --preset release >/dev/null
cmake --build --preset release --target acespeeder ace_extract
readonly EXTRACT=build/release/ace_extract

echo "== Taking the game's files out of your installer"
mkdir -p "$OUTPUT"
"$EXTRACT" "$installer" "$OUTPUT/data"
# A new file, not the old one rewritten: macOS can refuse to start a signed
# program whose file was changed in place.
cp build/release/acespeeder "$OUTPUT/acespeeder.new"
mv -f "$OUTPUT/acespeeder.new" "$OUTPUT/acespeeder"

# The font's license is between the player and Microsoft, so the player has
# to say yes to it; nothing is assumed.
addFont() {
  if [[ -f $OUTPUT/data/fonts/AriBlk.TTF ]]; then
    echo "The font is already there; you accepted its license before."
    return
  fi
  if [[ -z $font && -f originals/arialb32.exe ]]; then
    font=originals/arialb32.exe
  elif [[ -z $font ]]; then
    font=$FONT_CACHE
    if [[ ! -f $font ]]; then
      mkdir -p "$(dirname "$font")"
      if ! curl -fsSL --proto '=https' --connect-timeout 20 -o "$font.part" "$FONT_URL"; then
        echo "build: the font could not be downloaded; run this again later" >&2
        return
      fi
      mv "$font.part" "$font"
    fi
  fi
  local license answer=""
  if ! license=$("$EXTRACT" --font-license "$font"); then
    # A damaged download must not stay in the way of the next run.
    [[ $font != "$FONT_CACHE" ]] || rm -f "$font"
    return
  fi
  echo "$license"
  read -r -p "Do you accept this license? Type yes to add the font: " answer ||
    true
  if [[ $answer == yes ]]; then
    "$EXTRACT" --font "$font" "$OUTPUT/data"
    echo "The font was added."
  else
    echo "The font was not added. Run this again if you change your mind."
  fi
}
echo "== The font"
addFont

# Without any the game has no music, so it is worth another run.
addBank() {
  if [[ -n $bank ]]; then
    "$EXTRACT" --bank "$bank" "$OUTPUT/data"
    echo "The music plays with the sounds of $bank."
    return
  fi
  if [[ -f $SYSTEM_BANK ]]; then
    "$EXTRACT" --bank "$SYSTEM_BANK" "$OUTPUT/data"
    echo "The music plays with this Mac's own sounds."
    return
  fi
  if ! echo "$BANK_SHA256  $BANK_CACHE" | shasum -a 256 -c - >/dev/null 2>&1; then
    mkdir -p "$(dirname "$BANK_CACHE")"
    if ! curl -fsSL --proto '=https' --connect-timeout 20 -o "$BANK_CACHE" "$BANK_URL" ||
      ! echo "$BANK_SHA256  $BANK_CACHE" | shasum -a 256 -c - >/dev/null; then
      rm -f "$BANK_CACHE"
      echo "build: the free sound bank for the music could not be downloaded; run this again later" >&2
      return
    fi
  fi
  "$EXTRACT" --bank "$BANK_CACHE" "$OUTPUT/data"
  echo "The music plays with a free set of sounds, GeneralUser GS: your system has none of its own."
}
echo "== The music's sounds"
addBank

echo
echo "Done: $OUTPUT/acespeeder"
