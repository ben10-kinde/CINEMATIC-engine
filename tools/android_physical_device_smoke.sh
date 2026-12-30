#!/usr/bin/env bash
set -euo pipefail

APK_PATH="${1:-app/build/outputs/apk/debug/app-debug.apk}"
if ! command -v adb >/dev/null 2>&1; then
    echo "adb is required on the host computer." >&2
    exit 2
fi
if [[ ! -f "$APK_PATH" ]]; then
    echo "APK not found: $APK_PATH" >&2
    exit 2
fi

mapfile -t DEVICES < <(adb devices | awk 'NR > 1 && $2 == "device" { print $1 }')
if [[ -n "${ANDROID_SERIAL:-}" ]]; then
    SERIAL="$ANDROID_SERIAL"
elif [[ ${#DEVICES[@]} -eq 1 ]]; then
    SERIAL="${DEVICES[0]}"
else
    echo "Connect exactly one Android device, or set ANDROID_SERIAL." >&2
    adb devices -l
    exit 2
fi

ADB=(adb -s "$SERIAL")
ABI="$("${ADB[@]}" shell getprop ro.product.cpu.abi | tr -d '\r')"
case "$ABI" in
    armeabi-v7a|arm64-v8a|x86_64) ;;
    *) echo "Unsupported/unknown test ABI: $ABI" >&2; exit 2 ;;
esac

echo "Installing on $SERIAL ($ABI)"
"${ADB[@]}" install -r "$APK_PATH"
"${ADB[@]}" shell am force-stop com.cinematic.engine
"${ADB[@]}" shell am start -n com.cinematic.engine/.MainActivity
sleep 8

PID="$("${ADB[@]}" shell pidof com.cinematic.engine | tr -d '\r')"
if [[ -z "$PID" ]]; then
    echo "CINEMATIC did not remain running after launch." >&2
    "${ADB[@]}" logcat -d -t 5000 | tail -n 200
    exit 1
fi
if "${ADB[@]}" logcat -d -t 5000 | grep -E 'FATAL EXCEPTION|Fatal signal'; then
    echo "Android runtime crash detected." >&2
    exit 1
fi

echo "Launch smoke passed. PID=$PID ABI=$ABI"
echo "Manual checks still required: touch input, mesh editing, memory/thermal behavior, long sessions and VFX."
