#!/usr/bin/env bash
# Checks that the simulation gives the same results, down to the last bit, on
# another processor and another system: plays the same games in this Mac's
# debug build and in optimized ones: for Intel, which Rosetta runs, for the
# iPhone simulator, for Windows, which Wine runs if it is there, and for
# Linux, in Docker if that is running, and for Android, on a virtual phone if
# there is one; then it compares their fingerprints.
# It runs the simulation's tests in all the optimized ones as well.
#
#   scripts/dev/compare-builds.sh
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"

if [[ $(uname -sm) != "Darwin arm64" ]]; then
  echo "compare-builds: needs a Mac with an Apple processor" >&2
  exit 2
fi
if ! arch -x86_64 /usr/bin/true 2>/dev/null; then
  echo "compare-builds: install Rosetta: softwareupdate --install-rosetta" >&2
  exit 2
fi
# Any iPhone Xcode can simulate: the last it lists. It doesn't have to be
# running.
phone=$(xcrun simctl list devices available |
  sed -n 's/.*iPhone.*(\([0-9A-F-]\{36\}\)).*/\1/p' | tail -1)
if [[ -z $phone ]]; then
  echo "compare-builds: install an iOS simulator: Xcode, Settings, Components" >&2
  exit 2
fi

others=(x86 simulator)
if command -v wine >/dev/null; then
  others+=(windows)
else
  echo "compare-builds: without Wine, Windows is left out"
fi
if docker info >/dev/null 2>&1; then
  others+=(linux)
else
  echo "compare-builds: without Docker, Linux is left out"
fi
startsPhone=false
if [[ -x ${ANDROID_HOME:-}/emulator/emulator &&
  -d $ANDROID_HOME/system-images/android-37.2/default/arm64-v8a &&
  -f .cache/tools/android/license-accepted ]]; then
  others+=(android)
  scripts/run/android.sh adb 17 shell true >/dev/null 2>&1 || startsPhone=true
else
  echo "compare-builds: without a virtual phone (docs/dev.md), Android is left out"
fi

for preset in dev "${others[@]}"; do
  from=()
  if [[ $preset == linux ]]; then
    from=(scripts/run/linux.sh)
  fi
  ${from[@]+"${from[@]}"} cmake --preset "$preset" >/dev/null
  ${from[@]+"${from[@]}"} cmake --build --preset "$preset" \
    --target ace_game_tests
done

# Runs a build's tests with these arguments.
run() {
  local build=$1
  shift
  case $build in
    simulator)
      xcrun simctl spawn -s "$phone" "$PWD/build/simulator/ace_game_tests" "$@"
      ;;
    windows)
      # Windows ends its lines in another way.
      scripts/run/wine.sh build/windows/ace_game_tests.exe "$@" | tr -d '\r'
      ;;
    linux) scripts/run/linux.sh build/linux/ace_game_tests "$@" ;;
    android) scripts/run/android.sh run 17 build/android/ace_game_tests "$@" ;;
    *) "build/$build/ace_game_tests" "$@" ;;
  esac
}

# Without the player's copy, only the made-up course is played. Each line
# ends with a fingerprint.
fingerprints() {
  local output
  # In a fixed order: Catch2 shuffles the tests otherwise.
  if ! output=$(run "$1" "[.fingerprints]" --order decl); then
    echo "$output" >&2
    echo "compare-builds: the $1 build could not play its games" >&2
    return 1
  fi
  grep -E 'course.*: [0-9a-f]+$' <<<"$output"
}

# The tests of the other builds side by side, each with its own log.
logs=$(mktemp -d)
tidyUp() {
  rm -rf "$logs"
  ! $startsPhone || scripts/run/android.sh stop 17
}
trap tidyUp EXIT
running=()
for build in "${others[@]}"; do
  run "$build" >"$logs/$build" 2>&1 &
  running+=($!)
done
passed=true
for one in "${running[@]}"; do
  wait "$one" || passed=false
done
for build in "${others[@]}"; do
  echo "== The simulation's tests, $build"
  cat "$logs/$build"
done
if ! $passed; then
  echo "compare-builds: the simulation's tests FAILED" >&2
  exit 1
fi

ours=$(fingerprints dev)
echo "== The games in this Mac's debug build"
echo "$ours"
different=()
for build in "${others[@]}"; do
  theirs=$(fingerprints "$build")
  if [[ $theirs != "$ours" ]]; then
    echo "== The games in the $build build"
    echo "$theirs"
    different+=("$build")
  fi
done
if ((${#different[@]})); then
  echo "compare-builds: the builds DIFFER: ${different[*]}" >&2
  exit 1
fi
echo "compare-builds: the same in dev ${others[*]}"
