#!/bin/bash
# run.sh <output> [scenes] [device] [settings]: a device that ends in " landscape" is on its side. Builds the Swift files beside it, runs it in the simulator in light and dark and collects its
# hierarchies, screenshots and videos. Needs a Mac; .github/workflows/reference.yml runs it on GitHub's.
set -euo pipefail
output=$1 scenes=${2:-} model=${3:-iPhone 17} settings=${4:-}
# The system turns a scene that asks for it only when the application has no other way to be.
phone=Portrait
tablet='<string>UIInterfaceOrientationPortrait</string><string>UIInterfaceOrientationLandscapeRight</string>' whole=false
case $model in *' landscape') model=${model% landscape} phone=LandscapeRight tablet='<string>UIInterfaceOrientationLandscapeRight</string>' whole=true ;; esac
here=$(cd "$(dirname "$0")" && pwd)
platform=iphonesimulator target=ios sources=$here
case $model in 'Apple TV'*) platform=appletvsimulator target=tvos sources=$here/../reference-tv ;; esac
bundle=me.niihuel.reference

# within <seconds> <command>: the simulator's tools may wait forever, and macOS has no timeout(1).
within() {
    perl -e 'alarm shift; exec @ARGV or die "$!"' "$@"
}

app=$(mktemp -d)/Reference.app
mkdir -p "$app" "$output"
output=$(cd "$output" && pwd)

family='<integer>1</integer><integer>2</integer>'
[ $target = ios ] || family='<integer>3</integer>'
sdk=$(xcrun --sdk $platform --show-sdk-path)
# The simulator may be older than the SDK by a minor version.
version=$(xcrun --sdk $platform --show-sdk-version | cut -d. -f1).0
touches=$(mktemp -d)/Touches.o
xcrun clang -fobjc-arc -O -isysroot "$sdk" -target "arm64-apple-$target$version-simulator" -c "$here/Touches.m" -o "$touches"
xcrun swiftc -parse-as-library -O -module-name Reference -sdk "$sdk" -target "arm64-apple-$target$version-simulator" \
    -import-objc-header "$here/Touches.h" $([ "$sources" = "$here" ] || echo "$here/Recording.swift") "$sources"/*.swift "$touches" -o "$app/Reference"
# Each scene runs on its own, so that one that crashes does not take the rest with it.
[ -n "$scenes" ] || scenes=$(sed -n '/let scenes:/,/^        \]/p' "$sources/Reference.swift" | grep -oE '\("[a-z]+"' | tr -d '("' | paste -sd, -)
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
<key>UIDeviceFamily</key><array>$family</array>
<key>UILaunchScreen</key><dict/>
<key>UISupportedInterfaceOrientations</key><array><string>UIInterfaceOrientation$phone</string></array>
<key>UISupportedInterfaceOrientations~ipad</key><array>$tablet</array>
<key>UIRequiresFullScreen</key><$whole/>
<key>UIApplicationSceneManifest</key><dict><key>UIApplicationSupportsMultipleScenes</key><false/></dict>
</dict></plist>
PLIST
codesign --force --sign - "$app"

find_device() { xcrun simctl list devices available | grep "$model (" | tail -1 | grep -oE '[0-9A-F-]{36}'; }
# A machine may have the SDK of the TV and not its simulator.
device=$(find_device) || { xcrun simctl list runtimes; [ $target = tvos ] && xcodebuild -downloadPlatform tvOS
    device=$(find_device) || device=$(xcrun simctl create "$model" com.apple.CoreSimulator.SimDeviceType.Apple-TV-4K-3rd-generation-4K); }
echo "booting $device"
within 600 xcrun simctl bootstatus "$device" -b
xcrun simctl status_bar "$device" override --time 9:41 --batteryState charged --batteryLevel 100 || true
for style in light dark; do
    xcrun simctl ui "$device" appearance "$style" || echo "no appearance to set" >&2
    xcrun simctl uninstall "$device" "$bundle" 2>/dev/null || true
    xcrun simctl install "$device" "$app"
    files=$(xcrun simctl get_app_container "$device" "$bundle" data)/Documents
    mkdir -p "$output/$style"
    for scene in ${scenes//,/ }; do
        rm -f "$files"/ask "$files"/done-*
        xcrun simctl launch --terminate-running-process --stderr="$output/$style/$scene.log" --stdout="$output/$style/$scene.log" \
            "$device" "$bundle" -scenes "$scene" -style "$style" ${settings:+-settings "$settings"} -AppleLocale en_US -AppleLanguages '(en)' >/dev/null || continue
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
                copy) echo 'From elsewhere' | within 30 xcrun simctl pbcopy "$device" ;;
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
        [ -z "$recorder" ] || kill -KILL "$recorder" 2>/dev/null || true
    done
    cp "$files"/*.json "$output/$style/" || true
    find "$output/$style" -name '*.log' -empty -delete
    echo "$style: $(ls "$output/$style" | wc -l) files, last request: $last"
done
rm -f "$output/recorder"
