#!/usr/bin/env bash
# Builds the game for this Mac from your copy of its installer: compiles our
# program, takes the game's files out of the installer and puts both in an
# app, build/AceSpeeder.app.
#
#   ./build.sh [--font <arialb32.exe>] [--bank <file.dls or file.sf2>]
#     [--ios [--team <Apple team ID>]] [acespeeder.exe]
#
# The installer is originals/acespeeder.exe unless you name another place.
# The game draws its text with Microsoft's Arial Black: the script downloads
# its free package, or takes yours (from --font or originals/arialb32.exe),
# and shows you its license first. The music plays with the instruments of
# your own system's sound bank, as in the original, or with those of the bank
# you name; without either, the script downloads a free one.
#
# With --ios it makes the app for your iPhone and iPad instead and puts it on
# those that are connected. Xcode signs it with your Apple account
# (README.md).
set -euo pipefail
readonly START=$PWD
cd "$(dirname "${BASH_SOURCE[0]}")"

# The game's files, which go into the app. They stay, with the font you said
# yes to, so that the next run doesn't ask again.
readonly DATA=build/data
readonly ICON=build/AppIcon.icon
readonly APP=build/AceSpeeder.app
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
ios=false
team=""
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
    --ios)
      ios=true
      shift
      ;;
    --team)
      (($# >= 2)) || fail "--team needs the ID of your Apple team"
      team=$2
      shift 2
      ;;
    -*) fail "usage: ./build.sh [--font <arialb32.exe>] [--bank <file>] [--ios [--team <ID>]] [acespeeder.exe]" ;;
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
targets=(ace_extract)
$ios || targets+=(acespeeder)
cmake --build --preset release --target "${targets[@]}"
readonly EXTRACT=build/release/ace_extract

echo "== Taking the game's files out of your installer"
"$EXTRACT" "$installer" "$DATA"
"$EXTRACT" --icon "$installer" "$ICON"

# The font's license is between the player and Microsoft, so the player has
# to say yes to it; nothing is assumed.
addFont() {
  if [[ -f $DATA/fonts/AriBlk.TTF ]]; then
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
    "$EXTRACT" --font "$font" "$DATA"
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
    "$EXTRACT" --bank "$bank" "$DATA"
    echo "The music plays with the sounds of $bank."
    return
  fi
  if [[ -f $SYSTEM_BANK ]]; then
    "$EXTRACT" --bank "$SYSTEM_BANK" "$DATA"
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
  "$EXTRACT" --bank "$BANK_CACHE" "$DATA"
  echo "The music plays with a free set of sounds, GeneralUser GS: your system has none of its own."
}
echo "== The music's sounds"
addBank

# A whole new app that then takes the old one's place: macOS can refuse to
# start a signed program that was changed where it is.
makeApp() {
  local new=$APP.new
  rm -rf "$new"
  mkdir -p "$new/Contents/MacOS" "$new/Contents/Resources"
  cp cmake/Info-macOS.plist "$new/Contents/Info.plist"
  cp build/release/acespeeder "$new/Contents/MacOS/AceSpeeder"
  scripts/fill-app.sh "$new/Contents/Resources" macosx
  # Signed last: the signature covers the game's files too.
  local log
  if ! log=$(codesign --force --sign - "$new" 2>&1); then
    echo "$log" >&2
    fail "the app could not be signed"
  fi
  rm -rf "$APP"
  mv "$new" "$APP"
}
# The iPhones and iPads that are connected, one a line: its ID and its name.
connectedDevices() {
  local list log
  list=$(mktemp)
  if ! log=$(xcrun devicectl list devices --json-output "$list" 2>&1); then
    echo "$log" >&2
    rm -f "$list"
    return 1
  fi
  # JavaScript for Automation comes with every Mac.
  osascript -l JavaScript - "$list" <<'EOF'
function run([file]) {
  const text = $.NSString.stringWithContentsOfFileEncodingError(file, 4, null);
  return JSON.parse(text.js).result.devices
    .map((device) => device.properties)
    .filter((device) =>
      device.hardware.fidelity === "physical" &&
      ["iPhone", "iPad"].includes(device.hardware.productFamily) &&
      device.connection.state !== "unavailable")
    .map((device) => `${device.hardware.udid}\t${device.state.name}`)
    .join("\n");
}
EOF
  rm -f "$list"
}

# The Apple teams that this Mac can sign apps for, one a line: each
# certificate names its own.
teamsHere() {
  security find-certificate -a -c "Apple Development" -p 2>/dev/null |
    awk '/BEGIN/ {n++} {print > (folder "/" n ".pem")}' folder="$1"
  local certificate
  for certificate in "$1"/*.pem; do
    [[ -f $certificate ]] || continue
    openssl x509 -in "$certificate" -noout -checkend 0 >/dev/null || continue
    openssl x509 -in "$certificate" -noout -subject -nameopt sep_multiline |
      sed -n 's/^ *OU=//p'
  done | sort -u
}

# Builds the app for one device and puts it there. Xcode makes it known to
# the player's Apple team, which an app from Xcode needs.
putOnDevice() {
  xcodebuild -quiet -project build/iphone/AceSpeeder.xcodeproj \
    -scheme acespeeder -configuration Release \
    -derivedDataPath build/iphone/DerivedData -destination "id=$1" \
    -allowProvisioningUpdates -allowProvisioningDeviceRegistration build &&
    xcrun devicectl device install app --device "$1" \
      build/iphone/Release/AceSpeeder.app
}

makeIosApp() {
  [[ -f $DATA/fonts/AriBlk.TTF ]] ||
    fail "iPhones and iPads have no Arial Black of their own: run this again and accept its license"
  local devices
  devices=$(connectedDevices) || fail "Xcode could not list your devices"
  [[ -n $devices ]] ||
    fail "no iPhone or iPad is connected: connect one, unlock it and run this again"

  if [[ -z $team ]]; then
    local folder
    folder=$(mktemp -d)
    team=$(teamsHere "$folder")
    rm -rf "$folder"
  fi
  [[ -n $team ]] ||
    fail "Xcode needs a certificate of your Apple account to sign the app (README.md)"
  [[ $team != *$'\n'* ]] ||
    fail "you have more than one Apple team: name one with --team <ID>:"$'\n'"$team"
  echo "The first time, Xcode needs some minutes to get ready."
  cmake --preset iphone "-DACE_DEVELOPMENT_TEAM=$team" >/dev/null

  local id name done=() failed=()
  while IFS=$'\t' read -r id name; do
    # Its own input: the next devices are not for Xcode to read.
    if putOnDevice "$id" </dev/null; then
      done+=("$name")
    else
      failed+=("$name")
    fi
  done <<<"$devices"
  echo
  for name in "${done[@]+"${done[@]}"}"; do
    echo "Done: AceSpeeder is on $name."
  done
  for name in "${failed[@]+"${failed[@]}"}"; do
    echo "build: $name did not take the game; Xcode says why above" >&2
  done
  ((${#failed[@]} == 0))
}

if $ios; then
  echo "== The iPhone and iPad app"
  makeIosApp
  exit
fi

echo "== The app"
makeApp

echo
echo "Done: $APP. Open it here, or move it to your Applications folder first."
