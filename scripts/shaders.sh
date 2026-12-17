#!/usr/bin/env bash
# Compiles the shaders in src/render/shaders into src/render/Shaders.inc,
# which is committed, so a build needs no shader tools. Run it after changing
# a shader; it needs glslangValidator and spirv-cross (docs/dev.md).
#
#   scripts/shaders.sh          compile
#   scripts/shaders.sh --check  fail if a shader changed since
#   scripts/shaders.sh --check-staged  the same for what is about to be
#                                      committed
set -euo pipefail
cd "$(dirname "$0")/.."

readonly SOURCES=(src/render/shaders/*.hlsl)
readonly OUTPUT=src/render/Shaders.inc
readonly mode=${1:-}

# One of our files: as it is on disk, or as it is staged.
content() {
  if [[ $mode == --check-staged ]]; then
    git show ":$1"
  else
    cat "$1"
  fi
}

sources() {
  if [[ $mode == --check-staged ]]; then
    git ls-files -- 'src/render/shaders/*.hlsl'
  else
    printf '%s\n' "${SOURCES[@]}"
  fi
}

# The sources and this script: what decides the output.
sourceHash() {
  local file
  {
    content scripts/shaders.sh
    while IFS= read -r file; do
      content "$file"
    done < <(sources)
  } | shasum -a 256 | cut -d ' ' -f 1
}

if [[ $mode == --check* ]]; then
  if ! content "$OUTPUT" | grep "^// Sources: $(sourceHash)$" >/dev/null; then
    echo "shaders: $OUTPUT is out of date; run scripts/shaders.sh and stage" \
      "what it changed" >&2
    exit 1
  fi
  exit 0
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

{
  echo "// Made by scripts/shaders.sh from src/render/shaders. Do not edit."
  echo "// Sources: $(sourceHash)"
  for source in "${SOURCES[@]}"; do
    # Scene.vert.hlsl: stage vert, names SCENE_VERT_...
    name=$(basename "$source" .hlsl)
    stage=${name##*.}
    constant=$(tr '[:lower:].' '[:upper:]_' <<<"$name")
    glslangValidator -D -V -Os -e main -S "$stage" -o "$work/shader.spv" \
      "$source" >"$work/log" || {
        cat "$work/log" >&2
        exit 1
      }
    echo
    echo "constexpr std::string_view ${constant}_MSL = R\"MSL("
    spirv-cross "$work/shader.spv" --msl --msl-version 20100
    echo ")MSL\";"
    echo
    echo "constexpr auto ${constant}_SPIRV = std::to_array<std::uint32_t>({"
    od -An -v -tx4 "$work/shader.spv" |
      sed -E 's/ +([0-9a-f]+)/ 0x\1,/g; s/^ /    /'
    echo "});"
  done
} >"$work/output"
mv "$work/output" "$OUTPUT"
echo "shaders: wrote $OUTPUT"
