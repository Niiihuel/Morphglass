#!/bin/bash
# run.sh <output> [scenes] [settings]: builds the Swift file beside it, with the charts of script/reference, and runs it, to record AppKit's own controls in light and dark. Needs a
# Mac whose terminal may control the mouse and record the screen; .github/workflows/reference-mac.yml runs it on GitHub's. The settings are what a person asks
# the system for, separated by commas: motion, transparency and contrast.
set -euo pipefail
output=$1
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$output"
app=$(mktemp -d)/Reference.app/Contents
mkdir -p "$app/MacOS"
xcrun swiftc -parse-as-library -O -swift-version 5 -target "arm64-apple-macos26.0" "$here/Reference.swift" "$here/../reference/ChartPages.swift" -o "$app/MacOS/Reference"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>me.niihuel.reference-mac</string>
<key>CFBundleExecutable</key><string>Reference</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
sw_vers
# GitHub's machines reduce motion and transparency, which hides the glass and most animations.
for setting in motion:reduceMotion transparency:reduceTransparency contrast:increaseContrast; do
    case ",${3:-}," in *",${setting%:*},"*) wanted=true ;; *) wanted=false ;; esac
    defaults write com.apple.universalaccess "${setting#*:}" -bool $wanted || echo "cannot turn $setting $wanted"
done
killall cfprefsd universalaccessd 2>/dev/null || true
sleep 3
# Not through open(1): it keeps the permissions of whoever runs it. macOS has no timeout(1).
perl -e 'alarm shift; exec @ARGV or die "$!"' 840 "$app/MacOS/Reference" "$output" ${2:+"$2"}
ls -R "$output" | head -80
