#!/bin/bash
# run.sh <output> [scenes]: on this branch, it records the system's own applications with apps/Apps.swift, in light and dark. The scenes are those of its list,
# separated by commas. Needs a Mac whose terminal may control the mouse and record the screen: GitHub's.
set -euo pipefail
output=$1
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$output"
samples=$HOME/Pictures/Trip
mkdir -p "$samples"
for name in Aurora Dunes Foam Lake Mist Sandbar Snow; do
    curl -fsSL -o "$samples/$name.jpg" "https://raw.githubusercontent.com/Niiihuel/Dewmorph/main/Wallpapers/$name.jpg"
done
curl -fsSL -o "$samples/film.mp4" https://github.com/Niiihuel/Dewmorph/releases/download/v0.0.1-13/menus.mp4
printf '# Weekend trip\n\n- Take the early train\n- Pack the camera\n- Book the cabin by the lake\n\n## Photos to take\n\n1. The fog over the water\n2. The first light on the peaks\n' > "$samples/trip.txt"
defaults write com.apple.finder ShowPathbar -bool true
defaults write com.apple.finder ShowStatusBar -bool false
defaults write com.apple.TextEdit NSShowAppCentricOpenPanelInsteadOfUntitledFile -bool false
defaults write -g NSQuitAlwaysKeepsWindows -bool false
# GitHub's machines reduce motion and transparency, which hides the glass.
for setting in reduceMotion reduceTransparency increaseContrast; do defaults write com.apple.universalaccess $setting -bool false || true; done
killall cfprefsd universalaccessd Finder 2>/dev/null || true
sleep 3
sw_vers
build=$(mktemp -d)
xcrun swiftc -O -swift-version 5 -parse-as-library -target arm64-apple-macos26.0 -import-objc-header "$here/apps/Display.h" "$here/apps/Apps.swift" -o "$build/Apps"
perl -e 'alarm shift; exec @ARGV or die "$!"' 1150 "$build/Apps" "$output" "$samples" ${2:+"$2"} || echo "ended early"
find "$output" -type f | wc -l
