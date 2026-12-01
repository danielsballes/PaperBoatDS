#!/usr/bin/env bash
# Smoke test on a connected Android device (the AYN Thor), since CI has no device.
#
#   tools/thor-smoke.sh [path/to/Paperboat.apk] [seconds]
#
# Optionally installs the APK over the current one (same signing key, so saves
# survive), launches the app, waits, takes screenshots, and collects logcat plus
# the engine's Paperboat.log into build/thor-smoke/<timestamp>/. It then prints
# what the logs say about the problems we have already hit on the device and
# exits non-zero if the app died or the engine stalled. Look at the screenshots
# yourself: garbage textures don't show up in any log.
#
# Needs the game data already generated on the device (pick a ROM once in the
# app). Never copies a ROM anywhere.
set -euo pipefail

PACKAGE="dev.net64.paperboat"
ACTIVITY="$PACKAGE/.LauncherActivity"
DATA_DIR="/sdcard/Android/data/$PACKAGE/files"
ADB="${ADB:-adb}"
if ! command -v "$ADB" > /dev/null 2>&1 && [ -x "$HOME/Android/platform-tools/adb" ]; then
    ADB="$HOME/Android/platform-tools/adb"
fi

# Git Bash on Windows rewrites arguments that look like POSIX paths, turning
# /sdcard/... into C:/Program Files/Git/sdcard/... before adb.exe sees it. Turn
# that off, and hand adb.exe Windows paths for local files instead.
host_path() { printf '%s' "$1"; }
if command -v cygpath > /dev/null 2>&1; then
    export MSYS_NO_PATHCONV=1
    host_path() { cygpath -w "$1"; }
fi

APK="${1:-}"
SECONDS_TO_RUN="${2:-45}"

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out="$root/build/thor-smoke/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$out"

if [ "$("$ADB" get-state 2> /dev/null || true)" != "device" ]; then
    echo "error: no device. Connect the Thor with USB debugging on, and check 'adb devices'." >&2
    exit 2
fi
echo "Device: $("$ADB" shell getprop ro.product.model | tr -d '\r'), Android $("$ADB" shell getprop ro.build.version.release | tr -d '\r')"

if [ -n "$APK" ]; then
    echo "Installing $APK"
    "$ADB" install -r "$(host_path "$APK")" | tail -n 1
fi

# With the screen off, Android pauses the app before the engine starts: the
# screenshots come out black and the engine logs nothing. Wake the device, and
# stop if it is still asleep or locked.
if "$ADB" shell dumpsys power | grep -q "mWakefulness=Asleep"; then
    echo "Waking the screen"
    "$ADB" shell input keyevent KEYCODE_WAKEUP
    sleep 2
fi
if ! "$ADB" shell dumpsys power | grep -q "mWakefulness=Awake"; then
    echo "error: the screen is still off; turn it on and run again." >&2
    exit 2
fi
if "$ADB" shell dumpsys window | grep -q "isKeyguardShowing=true"; then
    echo "error: the device is locked; unlock it and run again." >&2
    exit 2
fi

"$ADB" shell am force-stop "$PACKAGE"
# Paperboat.log keeps earlier sessions; only judge what this run appends.
log_lines_before="$("$ADB" shell "wc -l < $DATA_DIR/logs/Paperboat.log 2> /dev/null || echo 0" | tr -d '\r ')"
"$ADB" logcat -c
"$ADB" logcat -v threadtime > "$out/logcat.txt" 2>&1 &
logcat_pid=$!
trap 'kill "$logcat_pid" 2> /dev/null || true' EXIT

echo "Launching and running for ${SECONDS_TO_RUN}s; screenshots go to $out"
"$ADB" shell am start -n "$ACTIVITY" > /dev/null
shots=4
for i in $(seq 1 "$shots"); do
    sleep $((SECONDS_TO_RUN / shots))
    "$ADB" exec-out screencap -p > "$out/screen-$i.png"
done

pid="$("$ADB" shell pidof "$PACKAGE" 2> /dev/null | tr -d '\r' || true)"
if ! "$ADB" pull "$DATA_DIR/logs/Paperboat.log" "$(host_path "$out/Paperboat-full.log")" > /dev/null 2>&1; then
    echo "warning: could not pull Paperboat.log; the engine checks below have nothing to read" >&2
    : > "$out/Paperboat-full.log"
fi
kill "$logcat_pid" 2> /dev/null || true

engine_log="$out/Paperboat.log"
tail -n +"$((${log_lines_before:-0} + 1))" "$out/Paperboat-full.log" > "$engine_log"
status=0

echo
echo "== Report"
if [ -n "$pid" ]; then
    echo "OK    app still running (pid $pid)"
else
    echo "FAIL  app is not running: it crashed or exited"
    status=1
fi

if [ ! -s "$engine_log" ]; then
    echo "FAIL  the engine wrote nothing to Paperboat.log in this run: the game didn't start"
    status=1
fi

driver="$(grep -oE 'SDL driver: [^)]+' "$engine_log" | tail -n 1 || true)"
case "$driver" in
    *AAudio*) echo "OK    audio: $driver" ;;
    "") echo "WARN  audio: no driver line in Paperboat.log" ;;
    *) echo "WARN  audio: $driver (OpenSL ES was silent on the Thor; expected AAudio)" ;;
esac

if grep -q "not recognized as gamepad" "$engine_log"; then
    echo "WARN  controller: $(grep -oE 'GUID: [0-9a-f]+' "$engine_log" | tail -n 1) not mapped in gamecontrollerdb.txt"
fi

if grep -q "STALL DETECTED" "$engine_log"; then
    echo "FAIL  engine watchdog reported a stall (see Paperboat.log)"
    status=1
fi

# Only our process counts: Android's own services crash now and then too
# (dex2oat aborted while optimising another app during a run on 2026-12-01).
# Native crashes name the process in "Fatal signal ... pid N (name)" and in
# debuggerd's ">>> name <<<"; Java ones in "Process: name"; hangs in "ANR in name".
crash_pattern="Fatal signal .*\($PACKAGE\)|>>> $PACKAGE <<<|Process: $PACKAGE|ANR in $PACKAGE"
if grep -qE "$crash_pattern" "$out/logcat.txt"; then
    echo "FAIL  the app crashed or hung (logcat)"
    grep -E "$crash_pattern" "$out/logcat.txt" | head -n 3
    status=1
fi

echo
echo "Screenshots: $out/screen-*.png (check the title logo, the intro and the text)"
echo "Logs:        $out/logcat.txt, $out/Paperboat.log (this run only; Paperboat-full.log has it all)"
exit "$status"
