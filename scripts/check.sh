#!/usr/bin/env bash
# Runs every check the project has; a task is done only when it passes.
#
#   scripts/check.sh            everything
#   scripts/check.sh --lint     only the guard, formatters and linters (fast)
#   scripts/check.sh --staged   the same on the staged files only; the
#                               pre-commit hook runs this
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"

readonly TOOLS=.venv/bin
# Half the processors, so that the computer stays usable.
JOBS=$(($(getconf _NPROCESSORS_ONLN) / 2))
readonly JOBS
if [[ ! -x $TOOLS/clang-format ]]; then
  echo "check: run scripts/setup.sh first" >&2
  exit 1
fi

mode=full
case "${1:-}" in
  "") ;;
  --lint) mode=lint ;;
  --staged) mode=staged ;;
  *)
    echo "usage: $0 [--lint | --staged]" >&2
    exit 2
    ;;
esac

failed=()
step() {
  local name=$1
  shift
  echo "== $name"
  if ! "$@"; then
    failed+=("$name")
  fi
}

# The files to check that match the patterns, NUL-separated: the staged ones
# in --staged mode, otherwise every file git tracks or would add.
listFiles() {
  if [[ $mode == staged ]]; then
    git diff --cached --name-only -z --diff-filter=ACMR -- "$@"
  else
    git ls-files -z --cached --others --exclude-standard -- "$@"
  fi
}

# Runs a tool on the files to check that match the patterns; skips the tool
# when there are none.
onFiles() {
  local patterns=()
  while [[ $1 != -- ]]; do
    patterns+=("$1")
    shift
  done
  shift
  listFiles "${patterns[@]}" | xargs -0 -r "$@"
}

# The linters read files from the working tree, so in --staged mode a staged
# file must have no unstaged edits on top: then what was checked is exactly
# what gets committed.
fullyStaged() {
  local file ok=0
  while IFS= read -r -d '' file; do
    if ! git diff --quiet -- "$file"; then
      echo "check: $file has unstaged changes; stage or stash them" >&2
      ok=1
    fi
  done < <(git diff --cached --name-only -z --diff-filter=ACMR)
  return $ok
}

# Configures and builds one preset: build <configure preset> [build preset].
build() {
  cmake --preset "$1" >/dev/null && cmake --build --preset "${2:-$1}"
}

# clang-tidy on our sources, with the flags of the dev build. CMake does not
# put the SDK path in the compile commands on macOS, so it is passed here.
tidy() {
  local extra=()
  if [[ $(uname) == Darwin ]]; then
    extra=("--extra-arg=-isysroot$(xcrun --show-sdk-path)")
  fi
  # A few files at a time, several at once.
  onFiles 'src/*.cpp' 'tests/*.cpp' 'tools/*.cpp' -- -P "$JOBS" -n 4 \
    $TOOLS/clang-tidy -p build/dev --quiet ${extra[@]+"${extra[@]}"}
}

readonly CPP=('*.cpp' '*.hpp' '*.h' '*.mm')
readonly SHELL_FILES=('*.sh' 'scripts/hooks/*')

if [[ $mode == staged ]]; then
  step "staged files only" fullyStaged
  step "guard" scripts/guard.sh --staged
else
  step "guard" scripts/guard.sh --all
fi
step "clang-format" onFiles "${CPP[@]}" -- \
  $TOOLS/clang-format --dry-run --Werror
step "ruff format" onFiles '*.py' -- $TOOLS/ruff format --check
step "ruff check" onFiles '*.py' -- $TOOLS/ruff check
step "shfmt" onFiles "${SHELL_FILES[@]}" -- $TOOLS/shfmt -d
step "shellcheck" onFiles "${SHELL_FILES[@]}" -- $TOOLS/shellcheck
if [[ $mode == staged ]]; then
  step "shaders" scripts/dev/shaders.sh --check-staged
else
  step "shaders" scripts/dev/shaders.sh --check
fi
step "rumdl" onFiles '*.md' -- $TOOLS/rumdl check --no-cache

if [[ $mode == full ]]; then
  step "build (dev)" build dev
  step "tests (dev)" ctest --preset dev -j "$JOBS"
  if [[ $(uname -sm) == "Darwin arm64" ]] &&
    arch -x86_64 /usr/bin/true 2>/dev/null; then
    step "the same on other systems" scripts/dev/compare-builds.sh
  fi
  if [[ $(uname) == Darwin ]]; then
    step "build (Windows)" build windows
  fi
  step "clang-tidy" tidy
  step "build (asan)" build asan
  step "tests (asan)" ctest --preset asan -j "$JOBS"
  if [[ $(uname) == Darwin ]]; then
    step "build (iOS simulator)" build ios ios-simulator
  fi
fi

if ((${#failed[@]})); then
  echo "check: FAILED: ${failed[*]}" >&2
  exit 1
fi
echo "check: all passed"
