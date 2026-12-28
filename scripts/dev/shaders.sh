#!/usr/bin/env bash
# Compiles the shaders in src/render/shaders into Shaders.inc beside them,
# which is committed, so a build needs no shader tools. Run it after changing
# a shader; it needs glslangValidator, spirv-cross and Microsoft's dxc, or
# Wine to run the dxc it downloads (docs/dev.md).
#
#   scripts/dev/shaders.sh          compile
#   scripts/dev/shaders.sh --check  fail if a shader changed since
#   scripts/dev/shaders.sh --check-staged  the same for what is about to be
#                                          committed
set -euo pipefail
cd "$(dirname "$0")/../.."

readonly SOURCES=(src/render/shaders/*.hlsl)
readonly OUTPUT=src/render/shaders/Shaders.inc
readonly mode=${1:-}
# It can't be asked for its version. Before making the file with another one,
# change it here and in THIRD-PARTY-LICENSES.md.
readonly SPIRV_CROSS=1.4.370.0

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

# Not every Linux has shasum, and not every Mac sha256sum.
sha256() {
  if command -v sha256sum >/dev/null; then
    sha256sum "$@"
  else
    shasum -a 256 "$@"
  fi
}

# The sources and this script: what decides the output.
sourceHash() {
  local file
  {
    content scripts/dev/shaders.sh
    while IFS= read -r file; do
      content "$file"
    done < <(sources)
  } | sha256 | cut -d ' ' -f 1
}

if [[ $mode == --check* ]]; then
  if ! content "$OUTPUT" | grep "^// Sources: $(sourceHash)$" >/dev/null; then
    echo "shaders: $OUTPUT is out of date; run scripts/dev/shaders.sh and" \
      "stage what it changed" >&2
    exit 1
  fi
  exit 0
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# Microsoft's shader compiler, pinned; there is none for the Mac.
readonly DXC_URL=https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/dxc_2026_11_26.zip
readonly DXC_SHA256=c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113
readonly DXC=.cache/tools/dxc-1.10.2611

getDxc() {
  [[ ! -x $(command -v dxc) && ! -d $DXC ]] || return 0
  curl -fsSL --proto '=https' -o "$work/dxc.zip" "$DXC_URL"
  echo "$DXC_SHA256  $work/dxc.zip" | sha256 -c - >/dev/null
  mkdir -p "$DXC.new"
  tar -xf "$work/dxc.zip" -C "$DXC.new"
  mv "$DXC.new" "$DXC"
}

runDxc() {
  if command -v dxc >/dev/null; then
    dxc "$@"
  else
    scripts/run/wine.sh "$DXC/bin/x64/dxc.exe" "$@"
  fi
}

# A file as a list of numbers of four bytes each.
numbers() {
  od -An -v -tx4 "$1" | sed -E 's/ +([0-9a-f]+)/ 0x\1,/g; s/^ /    /'
}

getDxc

{
  echo "// Made by scripts/dev/shaders.sh from src/render/shaders. Do not edit."
  echo "// Sources: $(sourceHash)"
  echo "// What is named spv... is by SPIRV-Cross $SPIRV_CROSS, which wrote it here:"
  echo "// THIRD-PARTY-LICENSES.md has its license."
  for source in "${SOURCES[@]}"; do
    # Scene.vert.hlsl: stage vert, names SCENE_VERT_...
    name=$(basename "$source" .hlsl)
    stage=${name##*.}
    constant=$(tr '[:lower:].' '[:upper:]_' <<<"$name")
    glslangValidator -D -V -Os -e main -S "$stage" -Isrc/render/shaders \
      -o "$work/shader.spv" \
      "$source" >"$work/log" || {
        cat "$work/log" >&2
        exit 1
      }
    # Shader model 6.0, as SDL asks for; nothing in it but the program.
    profile=${stage/frag/ps}_6_0
    runDxc -nologo -T "${profile/vert/vs}" -E main -O3 -Qstrip_debug \
      -Qstrip_reflect -Fo "$work/shader.dxil" "$source" >"$work/log" 2>&1 || {
        cat "$work/log" >&2
        exit 1
      }
    echo
    echo "constexpr std::string_view ${constant}_MSL = R\"MSL("
    # With the numbers that the source gives its textures and uniforms: else
    # they are counted in the order in which the shader first uses them.
    spirv-cross "$work/shader.spv" --msl --msl-version 20100 \
      --msl-decoration-binding
    echo ")MSL\";"
    echo
    echo "constexpr auto ${constant}_SPIRV = std::to_array<std::uint32_t>({"
    numbers "$work/shader.spv"
    echo "});"
    echo
    echo "constexpr auto ${constant}_DXIL = std::to_array<std::uint32_t>({"
    numbers "$work/shader.dxil"
    echo "});"
  done
} >"$work/output"
mv "$work/output" "$OUTPUT"
echo "shaders: wrote $OUTPUT"
