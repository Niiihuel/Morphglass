#!/bin/bash
# look.sh <KitGalleryIOS.app> <output> [device]: opens pages of the gallery in the simulator of a television, presses keys of
# the remote in one of them and collects the screenshots. Fails if the application ends. Needs a Mac;
# .github/workflows/build.yml runs it on GitHub's.
set -euo pipefail
app=$1 output=$2 model=${3:-Apple TV 4K (3rd generation)}
bundle=$(/usr/libexec/PlistBuddy -c 'Print CFBundleIdentifier' "$app/Info.plist")
mkdir -p "$output"

# within <seconds> <command>: the simulator's tools may wait forever, and macOS has no timeout(1).
within() {
    perl -e 'alarm shift; exec @ARGV or die "$!"' "$@"
}

find_device() { xcrun simctl list devices available | grep -F "$model (" | tail -1 | grep -oE '[0-9A-F-]{36}'; }
# A machine may have the SDK of the television and not its simulator.
device=$(find_device) || { xcodebuild -downloadPlatform tvOS
    device=$(find_device) || device=$(xcrun simctl create "$model" com.apple.CoreSimulator.SimDeviceType.Apple-TV-4K-3rd-generation-4K); }
within 600 xcrun simctl bootstatus "$device" -b >/dev/null
codesign --force --sign - "$app"
xcrun simctl install "$device" "$app"

shot() { within 60 xcrun simctl io "$device" screenshot "$output/$1.png" >/dev/null 2>&1 || echo "no screenshot: $1" >&2; }
runs() { xcrun simctl spawn "$device" launchctl list | grep -qF "$bundle" || { echo "The gallery ended at: $1" >&2; ended=1; }; }
# The simulator takes the arrows and Return of a keyboard as the remote's.
press() {
    osascript -e 'tell application "Simulator" to activate' -e "tell application \"System Events\" to key code $1" >/dev/null || return 1
    sleep 1
}

ended=0
for page in Button Form 'Search Controller' 'Posters & Cards' 'Tab Bar Controller' 'Video Player'; do
    within 60 xcrun simctl launch --terminate-running-process "$device" "$bundle" -component "$page" >/dev/null || true
    sleep 12
    shot "$page"
    runs "$page"
done
open -a Simulator --args -CurrentDeviceUDID "$device"
sleep 10
within 60 xcrun simctl launch --terminate-running-process "$device" "$bundle" -component Form >/dev/null || true
sleep 12
if press 125 && press 36; then
    shot 'Form, down and pressed'
    press 125 && press 125 && shot 'Form, two more down'
    runs 'the keys of the remote'
else
    echo "This machine does not let the simulator be used with keys" >&2
fi
exit $ended
