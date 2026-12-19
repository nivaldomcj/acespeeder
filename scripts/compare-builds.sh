#!/usr/bin/env bash
# Checks that the simulation gives the same results, down to the last bit, on
# another processor and another system: plays the same games in this Mac's
# debug build, in an optimized build for Intel, which Rosetta runs, and in
# one for the iPhone simulator, and compares their fingerprints. It runs the
# simulation's tests in the last two as well.
#
#   scripts/compare-builds.sh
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

for preset in dev x86 simulator; do
  cmake --preset "$preset" >/dev/null
  cmake --build --preset "$preset" --target ace_game_tests
done

# Runs a build's tests with these arguments.
run() {
  local build=$1
  shift
  if [[ $build == simulator ]]; then
    xcrun simctl spawn -s "$phone" "$PWD/build/simulator/ace_game_tests" "$@"
  else
    "build/$build/ace_game_tests" "$@"
  fi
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

# The tests of both other builds side by side, each with its own log.
logs=$(mktemp -d)
trap 'rm -rf "$logs"' EXIT
run x86 >"$logs/x86" 2>&1 &
intelTests=$!
run simulator >"$logs/simulator" 2>&1 &
phoneTests=$!
passed=true
wait "$intelTests" || passed=false
wait "$phoneTests" || passed=false
cat "$logs/x86" "$logs/simulator"
if ! $passed; then
  echo "compare-builds: the simulation's tests FAILED" >&2
  exit 1
fi

arm=$(fingerprints dev)
intel=$(fingerprints x86)
simulated=$(fingerprints simulator)
echo "== Apple processor, debug build"
echo "$arm"
echo "== Intel processor, optimized build"
echo "$intel"
echo "== iPhone simulator, optimized build"
echo "$simulated"
if [[ $arm == "$intel" && $arm == "$simulated" ]]; then
  echo "compare-builds: the same"
else
  echo "compare-builds: the builds DIFFER" >&2
  exit 1
fi
