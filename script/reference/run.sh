#!/bin/bash
# run.sh <output> [scenes]: builds the Swift files beside it, runs it in the simulator in light and dark and collects its
# hierarchies, screenshots and videos. Needs a Mac; .github/workflows/reference.yml runs it on GitHub's.
set -euo pipefail
output=$1 scenes=${2:-}
here=$(cd "$(dirname "$0")" && pwd)
bundle=me.niihuel.reference

# within <seconds> <command>: the simulator's tools may wait forever, and macOS has no timeout(1).
within() {
    perl -e 'alarm shift; exec @ARGV or die "$!"' "$@"
}

app=$(mktemp -d)/Reference.app
mkdir -p "$app" "$output"

sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
# The simulator may be older than the SDK by a minor version.
version=$(xcrun --sdk iphonesimulator --show-sdk-version | cut -d. -f1).0
xcrun swiftc -parse-as-library -O -module-name Reference -sdk "$sdk" -target "arm64-apple-ios$version-simulator" \
    "$here"/*.swift -o "$app/Reference"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>$bundle</string>
<key>CFBundleExecutable</key><string>Reference</string>
<key>CFBundleName</key><string>Reference</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>MinimumOSVersion</key><string>$version</string>
<key>LSRequiresIPhoneOS</key><true/>
<key>UILaunchScreen</key><dict/>
<key>UIApplicationSceneManifest</key><dict><key>UIApplicationSupportsMultipleScenes</key><false/></dict>
</dict></plist>
PLIST
codesign --force --sign - "$app"

device=$(xcrun simctl list devices available | grep -m1 'iPhone 17 (' | grep -oE '[0-9A-F-]{36}')
echo "booting $device"
within 600 xcrun simctl bootstatus "$device" -b
xcrun simctl status_bar "$device" override --time 9:41 --batteryState charged --batteryLevel 100 || true
for style in light dark; do
    xcrun simctl ui "$device" appearance "$style"
    xcrun simctl uninstall "$device" "$bundle" 2>/dev/null || true
    xcrun simctl install "$device" "$app"
    files=$(xcrun simctl get_app_container "$device" "$bundle" data)/Documents
    mkdir -p "$output/$style"
    xcrun simctl launch "$device" "$bundle" -scenes "$scenes" -AppleLocale en_US -AppleLanguages '(en)'
    last='' recorder='' idle=0
    while [ "$last" != finish ]; do
        request=$(cat "$files/ask" 2>/dev/null || true)
        if [ "$request" = "$last" ]; then
            sleep 0.05
            idle=$((idle + 1))
            # A scene that crashed asks for nothing more.
            [ $idle -lt 600 ] || { echo "no answer after: $last" >&2; break; }
            continue
        fi
        last=$request idle=0
        echo "$(date +%T) $style $request"
        name=${request#* }
        case $request in
            shot\ *) within 30 xcrun simctl io "$device" screenshot "$output/$style/$name.png" >/dev/null 2>&1 || echo "no screenshot: $name" >&2 ;;
            start\ *)
                # Videos in light only: the motion is the same in dark.
                if [ $style = light ]; then
                    xcrun simctl io "$device" recordVideo --codec h264 --force "$output/$style/$name.mp4" 2>"$output/recorder" &
                    recorder=$!
                    for _ in $(seq 60); do grep -q 'Recording started' "$output/recorder" && break; sleep 0.05; done
                fi ;;
            stop\ *)
                if [ -n "$recorder" ]; then
                    kill -INT "$recorder" || true
                    # It writes the end of the video, unless it does not listen.
                    for _ in $(seq 100); do kill -0 "$recorder" 2>/dev/null || break; sleep 0.1; done
                    kill -KILL "$recorder" 2>/dev/null && echo "recorder killed: $name" >&2
                    wait "$recorder" || true
                    recorder=''
                fi ;;
        esac
        touch "$files/done-${request// /-}"
    done
    cp "$files"/*.json "$output/$style/" || true
    echo "$style: $(ls "$output/$style" | wc -l) files, last request: $last"
done
rm -f "$output/recorder"
