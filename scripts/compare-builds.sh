#!/usr/bin/env bash
# Checks that the simulation gives the same results, down to the last bit, on
# another processor: plays the same games in this Mac's debug build and in
# an optimized build for Intel, which Rosetta runs, and compares their
# fingerprints. It runs the simulation's tests in the Intel build too.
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

cmake --preset dev >/dev/null
cmake --build --preset dev --target ace_game_tests
cmake --preset x86 >/dev/null
cmake --build --preset x86

build/x86/ace_game_tests

# Without the player's copy, only the made-up course is played. Each line
# ends with a fingerprint.
fingerprints() {
  local output
  # In a fixed order: Catch2 shuffles the tests otherwise.
  if ! output=$("build/$1/ace_game_tests" "[.fingerprints]" --order decl); then
    echo "$output" >&2
    echo "compare-builds: the $1 build could not play its games" >&2
    return 1
  fi
  grep -E 'course.*: [0-9a-f]+$' <<<"$output"
}
arm=$(fingerprints dev)
intel=$(fingerprints x86)
echo "== Apple processor, debug build"
echo "$arm"
echo "== Intel processor, optimized build"
echo "$intel"
if [[ $arm != "$intel" ]]; then
  echo "compare-builds: the builds DIFFER" >&2
  exit 1
fi
echo "compare-builds: the same"
