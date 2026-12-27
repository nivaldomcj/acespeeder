#!/usr/bin/env bash
# Virtual Android phones on this computer, without a window and without a
# way to the internet: starts them, runs a program or the game there.
#
#   scripts/run/android.sh start [10 | 17]      both when none is named
#   scripts/run/android.sh run 10 | 17 <program> [its arguments]
#   scripts/run/android.sh test 10 | 17 <AceSpeederTests.apk> [its arguments]
#   scripts/run/android.sh install 10 | 17 <game.apk>
#   scripts/run/android.sh picture 10 | 17 <file.png>
#   scripts/run/android.sh adb 10 | 17 <arguments for adb>
#   scripts/run/android.sh stop [10 | 17]       both when none is named
#
# ANDROID_HOME is a folder with Google's emulator, platform-tools and the
# system images (docs/dev.md). When a phone starts, ACE_ANDROID_RATE is how
# many pictures a second its screen shows (60), and ACE_ANDROID_GPU what
# draws them: host, this computer's graphics processor, or swiftshader, none.
# With ACE_ANDROID_WINDOW=yes it has a window and sound, to play on it: the
# mouse is a finger, and the keyboard is the phone's.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
readonly FOLDER=/data/local/tmp/acespeeder

fail() {
  echo "android.sh: $1" >&2
  exit 2
}
[[ -x ${ANDROID_HOME:-}/emulator/emulator ]] ||
  fail "set ANDROID_HOME to a folder with Google's emulator (docs/dev.md)"
export ANDROID_HOME ANDROID_SDK_ROOT=$ANDROID_HOME
# The phones and their settings stay in there, and out of the person's own.
export ANDROID_USER_HOME=$ANDROID_HOME/user ANDROID_AVD_HOME=$ANDROID_HOME/avd
readonly ADB=$ANDROID_HOME/platform-tools/adb

# Android 10 is the oldest the game runs on, 17 the newest there is.
choose() {
  case ${1:-} in
    10) image=android-29 port=5556 height=2340 ;;
    17) image=android-37.2 port=5554 height=2400 ;;
    *) fail "which Android, 10 or 17?" ;;
  esac
  phone=ace-$1
  adb=("$ADB" -s "emulator-$port")
}

isUp() {
  [[ $("${adb[@]}" shell getprop sys.boot_completed 2>/dev/null) == 1* ]]
}

start() {
  choose "$1"
  ! isUp || return 0
  local avd=$ANDROID_AVD_HOME/$phone.avd
  mkdir -p "$avd" "$ANDROID_HOME/platforms" "$ANDROID_USER_HOME"
  printf 'path=%s\ntarget=%s\n' "$avd" "$image" >"$ANDROID_AVD_HOME/$phone.ini"
  cat >"$avd/config.ini" <<END
AvdId=$phone
PlayStore.enabled=no
abi.type=arm64-v8a
disk.dataPartition.size=4G
hw.cpu.arch=arm64
hw.cpu.ncore=4
hw.gpu.enabled=yes
hw.gpu.mode=${ACE_ANDROID_GPU:-host}
hw.keyboard=yes
hw.lcd.density=420
hw.lcd.height=$height
hw.lcd.vsync=${ACE_ANDROID_RATE:-60}
hw.lcd.width=1080
hw.mainKeys=no
hw.ramSize=3072
image.sysdir.1=system-images/$image/default/arm64-v8a/
tag.id=default
END
  local hidden=(-no-window -no-audio)
  [[ ${ACE_ANDROID_WINDOW:-} != yes ]] || hidden=()
  # Nothing is kept from one start to the next but what is on the phone.
  # What it sends to the internet ends at an address nobody has.
  (cd "$ANDROID_HOME" && exec nohup emulator/emulator -avd "$phone" \
    -port "$port" ${hidden[@]+"${hidden[@]}"} -no-snapshot -no-boot-anim \
    -no-metrics -gpu "${ACE_ANDROID_GPU:-host}" -http-proxy 127.0.0.1:9 \
    >"$ANDROID_HOME/$phone.log" 2>&1 </dev/null) &
  local i
  for ((i = 0; i < 120; i++)); do
    if isUp; then
      # Never dark, never locked, and no word about the whole screen.
      "${adb[@]}" shell "svc power stayon true
        locksettings set-disabled true
        settings put secure immersive_mode_confirmations confirmed" >/dev/null
      return
    fi
    sleep 1
  done
  fail "$phone doesn't start; $ANDROID_HOME/$phone.log says more"
}

# The files that the tests read, the player's copy, our notes from it and the
# music's sounds, as far as they are there: in an archive, without a Mac's own.
packFiles() {
  local file files=()
  for file in originals analysis/phase2 analysis/text-calls.tsv \
    analysis/remix/car analysis/remix/courses \
    .cache/downloads/GeneralUser-GS-2.0.3.sf2; do
    [[ ! -e $root/$file ]] || files+=("$file")
  done
  # Without any it is an empty archive.
  COPYFILE_DISABLE=1 tar -C "$root" --exclude .DS_Store --exclude '._*' \
    -cf - -T <(printf '%s\n' "${files[@]+"${files[@]}"}" | sed '/^$/d')
}

command=${1:-}
[[ -z $command ]] || shift
case $command in
  start)
    if (($# > 0)); then
      start "$1"
    else
      start 10 &
      other=$!
      start 17
      wait "$other"
    fi
    ;;
  run)
    choose "${1:-}"
    isUp || start "$1"
    program=${2:?which program?}
    shift 2
    # With the owner of what arrives, not the number of ours.
    packFiles | "${adb[@]}" shell \
      "mkdir -p $FOLDER && tar -xof - -C $FOLDER"
    # Always, not with --sync: that looks at the file's date alone, and a phone
    # that was stopped too soon can have kept an empty file with it.
    "${adb[@]}" push "$program" "$FOLDER/" >/dev/null
    # adb gives what follows to a shell.
    printf -v line ' %q' "./$(basename "$program")" "$@"
    "${adb[@]}" shell "cd $FOLDER && TMPDIR=/data/local/tmp$line"
    ;;
  test)
    # The tests as an app, which can draw.
    choose "${1:-}"
    isUp || start "$1"
    "${adb[@]}" install -r "${2:?which .apk?}" >/dev/null
    shift 2
    readonly TESTS=com.nivaldomcj.acespeeder.tests
    packFiles | "${adb[@]}" shell \
      "run-as $TESTS sh -c 'mkdir -p files; tar -xof - -C files'"
    "${adb[@]}" shell "run-as $TESTS rm -f files/out.txt files/result.txt"
    arguments=--out,/data/data/$TESTS/files/out.txt
    for argument in "$@"; do
      # am takes a comma for the end of an argument.
      arguments+=,${argument//,/\\,}
    done
    printf -v line '%q' "$arguments"
    # Not with -W: am would wait forever for tests that are over at once.
    "${adb[@]}" shell "am start -n $TESTS/.TestActivity \
      --esa arguments $line" >/dev/null
    "${adb[@]}" shell "i=0
      while [ \$i -lt 20 ] && [ -z \"\$(pidof $TESTS)\" ] &&
        ! run-as $TESTS ls files/result.txt >/dev/null 2>&1; do
        i=\$((i + 1)); sleep 0.5
      done
      while [ -n \"\$(pidof $TESTS)\" ]; do sleep 0.5; done"
    "${adb[@]}" shell "run-as $TESTS cat files/out.txt" || true
    # None where they broke off.
    result=$("${adb[@]}" shell "run-as $TESTS cat files/result.txt" \
      2>/dev/null) ||
      fail "the tests did not come to their end"
    exit "$result"
    ;;
  install)
    choose "${1:-}"
    isUp || start "$1"
    "${adb[@]}" install -r "${2:?which .apk?}"
    ;;
  picture)
    choose "${1:-}"
    "${adb[@]}" exec-out screencap -p >"${2:?which file?}"
    ;;
  adb)
    choose "${1:-}"
    shift
    "${adb[@]}" "$@"
    ;;
  stop)
    for version in "${1:-10}" "${1:-17}"; do
      choose "$version"
      "${adb[@]}" emu kill >/dev/null 2>&1 || true
    done
    ;;
  *)
    sed -n '2,18s/^# \{0,1\}//p' "${BASH_SOURCE[0]}" >&2
    exit 2
    ;;
esac
