#!/bin/bash
# test.sh <libraries> <resources> [device]: runs Tests/Platform/UIKit in the simulator, with the kit's libraries and the
# resources that an application of it carries. Needs a Mac; .github/workflows/build.yml runs it on GitHub's.
set -euo pipefail
cd "$(dirname "$0")/../.."
libraries=$1 resources=$2 model=${3:-iPhone 17}
bundle=io.github.niiihuel.morphglass.tests

# within <seconds> <command>: the simulator's tools may wait forever, and macOS has no timeout(1).
within() {
    perl -e 'alarm shift; exec @ARGV or die "$!"' "$@"
}

device=$(xcrun simctl list devices available | grep "$model (" | tail -1 | grep -oE '[0-9A-F-]{36}')
within 600 xcrun simctl bootstatus "$device" -b >/dev/null &
booting=$!

app=$(mktemp -d)/Tests.app
mkdir "$app"
cp "$resources/default.metallib" "$resources/Morphglass.resources" "$app/"
sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
frameworks=()
for name in Foundation CoreFoundation UIKit Metal QuartzCore CoreGraphics ImageIO CoreText IOSurface AVFoundation CoreMedia CoreVideo \
    PhotosUI UniformTypeIdentifiers; do
    frameworks+=(-framework $name)
done
xcrun clang -c -fobjc-arc -isysroot "$sdk" -target arm64-apple-ios15.0-simulator script/reference/Touches.m -o "$app/../Touches.o"
xcrun clang++ -std=c++20 -fobjc-arc -ObjC++ -isysroot "$sdk" -target arm64-apple-ios15.0-simulator \
    -I. -Iinclude -ITypeset/include -IExternal/Lightmorph/Source/Core -IExternal/Lightmorph/Source/Clipper2/include \
    Tests/Platform/UIKit/TextInputTests.mm -c -o "$app/../Tests.o"
xcrun clang++ -isysroot "$sdk" -target arm64-apple-ios15.0-simulator -ObjC "$app/../Tests.o" "$app/../Touches.o" \
    -L"$libraries" -lMorphglassUIKit -lMorphglass -lTypeset -lMorphglassLightmorphMetal -lLightmorphCore \
    -lLightmorphClipper2 -lobjc "${frameworks[@]}" -o "$app/Tests"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>$bundle</string>
<key>CFBundleExecutable</key><string>Tests</string>
<key>CFBundleName</key><string>Tests</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>MinimumOSVersion</key><string>15.0</string>
<key>LSRequiresIPhoneOS</key><true/>
<key>UIDeviceFamily</key><array><integer>1</integer></array>
<key>UILaunchScreen</key><dict/>
<key>UISupportedInterfaceOrientations</key><array><string>UIInterfaceOrientationPortrait</string></array>
<key>UIApplicationSceneManifest</key><dict><key>UIApplicationSupportsMultipleScenes</key><false/></dict>
</dict></plist>
PLIST
codesign --force --sign - "$app"

wait $booting
xcrun simctl install "$device" "$app"
log=$(mktemp)
started=$(mktemp)
# The application writes to the file itself: simctl may lose the last lines of one that ends.
SIMCTL_CHILD_MORPHGLASS_TEST_LOG=$log within 240 xcrun simctl launch --console --terminate-running-process \
    "$device" "$bundle" -AppleLocale en_US -AppleLanguages '(en)' >/dev/null 2>&1 || true
cat "$log"
grep -q '^passed' "$log" && exit
echo "It ended without passing. What the system reports of it:"
sleep 20
find ~/Library/Logs/DiagnosticReports -name 'Tests*.ips' -newer "$started" -exec head -c 30000 {} \;
exit 1
