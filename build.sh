#!/usr/bin/env bash
# Builds the game for this Mac or Linux PC from your copy of its installer:
# compiles our program, takes the game's files out of the installer and puts
# both in an app, build/AceSpeeder.app, or on Linux in a folder,
# build/AceSpeeder.
#
#   ./build.sh [--font <arialb32.exe>] [--bank <file.dls or file.sf2>]
#     [--ios [--team <Apple team ID>] | --android] [acespeeder.exe]
#
# The installer is originals/acespeeder.exe unless you name another place.
# The game draws its text with Microsoft's Arial Black: the script downloads
# its free package, or takes yours (from --font or originals/arialb32.exe),
# and shows you its license first. The music plays with the instruments of
# your own system's sound bank, as in the original, or with those of the bank
# you name; without either, as on Linux, the script downloads a free one.
#
# On Linux it needs some packages of your system and tells you which are
# missing; it installs nothing itself.
#
# With --ios it makes the app for your iPhone and iPad instead and puts it on
# those that are connected. Xcode signs it with your Apple account
# (README.md).
#
# With --android it makes the app for Android phones and tablets instead,
# build/AceSpeeder.apk, and puts it on those that are connected. Google's
# tools for that are about 1.1 GB to download; the script shows you their
# license first.
set -euo pipefail
readonly START=$PWD
cd "$(dirname "${BASH_SOURCE[0]}")"

# The game's files, which go into the app. They stay, with the font you said
# yes to, so that the next run doesn't ask again.
readonly DATA=build/data
case $(uname) in
  Darwin)
    readonly PRESET=release ICON=build/AppIcon.icon RESULT=build/AceSpeeder.app
    ;;
  Linux)
    readonly PRESET=linux-release ICON=build/AceSpeeder.png
    readonly RESULT=build/AceSpeeder
    ;;
  *)
    echo "build: this script builds on macOS and Linux; on Windows there is build.cmd" >&2
    exit 1
    ;;
esac
readonly FONT_URL=https://downloads.sourceforge.net/corefonts/arialb32.exe
readonly FONT_CACHE=.cache/downloads/arialb32.exe
readonly SYSTEM_BANK=/System/Library/Components/CoreAudio.component/Contents/Resources/gs_instruments.dls
# GeneralUser GS 2.0.3, whose license allows its use in software.
readonly BANK_URL=https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/97049183643d5fc5a9322a69c5b09efb667c6c3a/GeneralUser-GS.sf2
readonly BANK_SHA256=9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe
readonly BANK_CACHE=.cache/downloads/GeneralUser-GS-2.0.3.sf2
# For a Linux whose own is older than CMakeLists.txt asks for.
readonly CMAKE_NEEDED=3.30
readonly CMAKE_VERSION=4.5.2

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
android=false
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
    --android)
      android=true
      shift
      ;;
    --team)
      (($# >= 2)) || fail "--team needs the ID of your Apple team"
      team=$2
      shift 2
      ;;
    -*) fail "usage: ./build.sh [--font <arialb32.exe>] [--bank <file>] [--ios [--team <ID>] | --android] [acespeeder.exe]" ;;
    *)
      installer=$(fromStart "$1")
      shift
      ;;
  esac
done

! $ios || ! $android || fail "--ios and --android are two apps: one at a time"

# Whether a file has this SHA-256.
hasSum() {
  if command -v sha256sum >/dev/null; then
    sha256sum -c - >/dev/null 2>&1 <<<"$2  $1"
  else
    shasum -a 256 -c - >/dev/null 2>&1 <<<"$2  $1"
  fi
}

checkMac() {
  xcrun --find clang++ >/dev/null 2>&1 || fail "install Xcode first"
  local tool
  for tool in cmake ninja; do
    command -v "$tool" >/dev/null ||
      fail "install $tool first (brew install cmake ninja)"
  done
}

# The packages that are not installed yet, on the systems whose names for
# them we know.
missingPackages() {
  local package
  case $1 in
    apt)
      for package in $(scripts/linux-packages.sh apt); do
        [[ $(dpkg-query -W -f='${Status}' "$package" 2>/dev/null) == *" installed" ]] ||
          echo "$package"
      done
      ;;
    dnf)
      for package in $(scripts/linux-packages.sh dnf); do
        rpm -q --whatprovides "$package" >/dev/null 2>&1 || echo "$package"
      done
      ;;
    pacman)
      # shellcheck disable=SC2046 # One argument for each package.
      pacman -T $(scripts/linux-packages.sh pacman) || true
      ;;
  esac
}

checkLinux() {
  ! $ios || fail "only a Mac can make the app for iPhones and iPads"
  local manager="" install="" missing="" tool
  if command -v apt-get >/dev/null; then
    # A new system's list of packages is too old to install from.
    manager=apt install="sudo apt update && sudo apt install"
  elif command -v dnf >/dev/null; then
    manager=dnf install="sudo dnf install"
  elif command -v pacman >/dev/null; then
    manager=pacman install="sudo pacman -S --needed"
  fi
  if [[ -n $manager ]]; then
    missing=$(missingPackages "$manager" | tr '\n' ' ')
    [[ -z $missing ]] ||
      fail "your system still needs some packages. Install them with this command, then run this again:"$'\n\n'"  $install ${missing% }"$'\n'
  fi
  # On other systems SDL says what it misses.
  for tool in clang++ cmake ninja curl; do
    command -v "$tool" >/dev/null || fail "install $tool first"
  done
  clang++ -std=c++20 -fsyntax-only -x c++ - 2>/dev/null <<<'#include <format>' ||
    fail "your system's C++ is too old. The game needs one as new as in Ubuntu 24.04 or Debian 13"
  bringCmake
}

# Puts CMake's own release into .cache/tools, for this run only, when the
# system's is too old.
bringCmake() {
  local have
  have=$(cmake --version | sed -n '1s/[^0-9]*\([0-9.]*\).*/\1/p')
  if [[ $(printf '%s\n' "$CMAKE_NEEDED" "$have" | sort -V | head -1) == "$CMAKE_NEEDED" ]]; then
    return
  fi
  local sum
  case $(uname -m) in
    x86_64) sum=0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a ;;
    aarch64) sum=293b43e1be5c99147cdbe5eac3b217991df9da70657f45f04bf017d809faf553 ;;
    *) fail "your CMake $have is too old: the game needs $CMAKE_NEEDED or newer" ;;
  esac
  local name
  name=cmake-$CMAKE_VERSION-linux-$(uname -m)
  if [[ ! -x .cache/tools/$name/bin/cmake ]]; then
    echo "== Getting CMake $CMAKE_VERSION: your system's $have is too old"
    mkdir -p .cache/tools
    local archive=.cache/tools/$name.tar.gz
    curl -fsSL --proto '=https' --connect-timeout 20 -o "$archive" \
      "https://github.com/Kitware/CMake/releases/download/v$CMAKE_VERSION/$name.tar.gz" ||
      fail "CMake could not be downloaded; run this again later"
    hasSum "$archive" "$sum" || {
      rm -f "$archive"
      fail "the download of CMake is damaged; run this again"
    }
    # Into its place only when it is whole.
    rm -rf .cache/tools/new
    mkdir .cache/tools/new
    tar -xzf "$archive" -C .cache/tools/new
    rm -rf ".cache/tools/$name"
    mv ".cache/tools/new/$name" .cache/tools
    rm -rf "$archive" .cache/tools/new
  fi
  PATH=$PWD/.cache/tools/$name/bin:$PATH
}

if [[ $(uname) == Darwin ]]; then
  checkMac
else
  checkLinux
fi
[[ -f $installer ]] ||
  fail "put your copy of the game's installer at $installer"

# Google's tools stay for the next run, and so does the yes to their license,
# which is between the player and Google.
addAndroidTools() {
  local accepted=.cache/tools/android/license-accepted license answer=""
  if [[ ! -f $accepted ]]; then
    license=$(cmake -P cmake/ShowAndroidLicense.cmake) ||
      fail "Google's license could not be shown; run this again later"
    echo "$license"
    echo
    echo "It is also at https://developer.android.com/studio/terms."
    read -r -p "Do you accept this license? Type yes to get Google's tools: " answer ||
      true
    [[ $answer == yes ]] ||
      fail "the app for Android can't be made without Google's tools"
    mkdir -p "$(dirname "$accepted")"
    touch "$accepted"
  fi
  cmake -P cmake/AndroidTools.cmake ||
    fail "what Android needs could not be brought in"
}
if $android; then
  echo "== What the Android app needs"
  addAndroidTools
fi

echo "== Building the game"
cmake --preset "$PRESET" >/dev/null
targets=(ace_extract)
$ios || $android || targets+=(acespeeder)
cmake --build --preset "$PRESET" --target "${targets[@]}"
readonly EXTRACT=build/$PRESET/ace_extract

echo "== Taking the game's files out of your installer"
"$EXTRACT" "$installer" "$DATA"
if $android; then
  "$EXTRACT" --icon "$installer" build/AndroidIcon/res
else
  "$EXTRACT" --icon "$installer" "$ICON"
fi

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
if [[ $(uname) == Linux && ! -f $DATA/fonts/AriBlk.TTF ]]; then
  fail "Linux has no Arial Black of its own: run this again and accept its license"
fi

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
  if ! hasSum "$BANK_CACHE" "$BANK_SHA256"; then
    mkdir -p "$(dirname "$BANK_CACHE")"
    if ! curl -fsSL --proto '=https' --connect-timeout 20 -o "$BANK_CACHE" "$BANK_URL" ||
      ! hasSum "$BANK_CACHE" "$BANK_SHA256"; then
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
  local new=$RESULT.new
  rm -rf "$new"
  mkdir -p "$new/Contents/MacOS" "$new/Contents/Resources"
  cp cmake/Info-macOS.plist "$new/Contents/Info.plist"
  cp "build/$PRESET/acespeeder" "$new/Contents/MacOS/AceSpeeder"
  scripts/fill-app.sh "$new/Contents/Resources" macosx
  # Signed last: the signature covers the game's files too.
  local log
  if ! log=$(codesign --force --sign - "$new" 2>&1); then
    echo "$log" >&2
    fail "the app could not be signed"
  fi
  rm -rf "$RESULT"
  mv "$new" "$RESULT"
}

# A folder that can be moved anywhere.
makeFolder() {
  local new=$RESULT.new
  rm -rf "$new"
  mkdir -p "$new"
  cp "build/$PRESET/acespeeder" "$new/AceSpeeder"
  cp -R "$DATA" "$new/data"
  cp "$ICON" scripts/add-to-menu.sh "$new"
  rm -rf "$RESULT"
  mv "$new" "$RESULT"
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

makeAndroidApp() {
  [[ -f $DATA/fonts/AriBlk.TTF ]] ||
    fail "Android has no Arial Black of its own: run this again and accept its license"
  cmake --preset android-release >/dev/null
  cmake --build --preset android-release --target AceSpeeder
  cp build/android-release/AceSpeeder.apk build/AceSpeeder.apk
  echo
  echo "Done: build/AceSpeeder.apk."
  cmake -DAPP=build/AceSpeeder.apk -P cmake/PutOnPhones.cmake
}

if $ios; then
  echo "== The iPhone and iPad app"
  makeIosApp
  exit
fi
if $android; then
  echo "== The Android app"
  makeAndroidApp
  exit
fi

echo "== The game"
if [[ $(uname) == Darwin ]]; then
  makeApp
  echo
  echo "Done: $RESULT. Open it here, or move it to your Applications folder first."
else
  makeFolder
  echo
  echo "Done: $RESULT/AceSpeeder. You can move the folder wherever you like."
  echo "To have the game in your desktop's list of programs, run add-to-menu.sh in it."
fi
