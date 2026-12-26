#!/usr/bin/env bash
# Installs the APK on a running emulator, uses it, and fails if it crashes.
set -eu
mkdir -p android-shots
shot() { adb exec-out screencap -p > "android-shots/$1.png"; }
adb install -r LYRIX.apk
adb logcat -c
adb shell monkey -p com.messanayah.lyrix -c android.intent.category.LAUNCHER 1 >/dev/null
sleep 12; shot 1-open
read -r W H < <(adb shell wm size | tail -1 | sed 's/.*: //; s/x/ /')
echo "screen ${W}x${H}"
# Each tap is given as a share of the screen.
tapat() { adb shell input tap $((W * $1 / 1000)) $((H * $2 / 1000)); }
tapat 180 915; sleep 9; shot 2-playing
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 1; sleep 5; shot 3-landscape
adb shell settings put system user_rotation 0; sleep 4
adb shell input keyevent KEYCODE_HOME; sleep 2
adb shell monkey -p com.messanayah.lyrix -c android.intent.category.LAUNCHER 1 >/dev/null; sleep 5; shot 4-back-again
adb logcat -d > android-shots/log.txt
if grep -E "FATAL EXCEPTION|Fatal signal" android-shots/log.txt; then echo "LYRIX crashed"; exit 1; fi
adb shell pidof com.messanayah.lyrix
/usr/bin/python3 Tests/check_screens.py android-shots
