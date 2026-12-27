#!/usr/bin/env bash
# Puts what comes from the player's copy of the game into an app: its data
# and its icon, which build.sh has made in build/. The app is signed after
# this.
#
#   scripts/build/fill-app.sh <the app's folder for them> \
#     macosx | iphoneos | iphonesimulator
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

readonly DATA=build/data
readonly ICON=build/AppIcon.icon

if (($# != 2)); then
  echo "usage: $0 <folder> <platform>" >&2
  exit 2
fi
readonly FOLDER=$1
readonly PLATFORM=$2

for made in "$DATA/manifest.txt" "$ICON/icon.json"; do
  if [[ ! -f $made ]]; then
    echo "fill-app: there is no $made: run ./build.sh first" >&2
    exit 1
  fi
done

rm -rf "$FOLDER/data"
cp -R "$DATA" "$FOLDER/data"

if [[ $PLATFORM == macosx ]]; then
  options=(--minimum-deployment-target 11.0)
else
  options=(--minimum-deployment-target 17.0
    --target-device iphone --target-device ipad)
fi
if ! log=$(xcrun actool "$ICON" --compile "$FOLDER" --platform "$PLATFORM" \
  "${options[@]}" --app-icon AppIcon \
  --output-partial-info-plist "$ICON/partial.plist" 2>&1); then
  echo "$log" >&2
  echo "fill-app: the app's icon could not be made" >&2
  exit 1
fi
