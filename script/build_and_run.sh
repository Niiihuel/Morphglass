#!/usr/bin/env bash
# Created by ktiays on 2026/9/19.
# Copyright (c) 2026 ktiays. All rights reserved.
set -euo pipefail
MORPHGLASS_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MORPHGLASS_MODE="${1:-run}"
if [[ "$MORPHGLASS_MODE" == --web ]]; then
    shift
    exec "$MORPHGLASS_ROOT/script/run_web.sh" "$@"
fi
MORPHGLASS_DERIVED_DATA="${MORPHGLASS_BUILD_DIR:-$MORPHGLASS_ROOT/.build/KitGallery}"
MORPHGLASS_BUILD_TYPE="${MORPHGLASS_BUILD_TYPE:-Release}"
pkill -x KitGallery >/dev/null 2>&1 || true
MORPHGLASS_XCODE_ARGS=()
if [[ -n "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR:-}" ]]; then
    MORPHGLASS_XCODE_ARGS+=("MORPHGLASS_LIGHTMORPH_SOURCE_DIR=$MORPHGLASS_LIGHTMORPH_SOURCE_DIR")
fi
xcodebuild -project "$MORPHGLASS_ROOT/KitGallery/Darwin/KitGallery.xcodeproj" -scheme KitGallery \
    -configuration "$MORPHGLASS_BUILD_TYPE" -derivedDataPath "$MORPHGLASS_DERIVED_DATA" \
    ${MORPHGLASS_XCODE_ARGS[@]+"${MORPHGLASS_XCODE_ARGS[@]}"} CODE_SIGNING_ALLOWED=NO build
MORPHGLASS_APP="$MORPHGLASS_DERIVED_DATA/Build/Products/$MORPHGLASS_BUILD_TYPE/KitGallery.app"
case "$MORPHGLASS_MODE" in
    run) /usr/bin/open -n "$MORPHGLASS_APP" ;;
    --verify) /usr/bin/open -n "$MORPHGLASS_APP"; sleep 1; pgrep -x KitGallery >/dev/null ;;
    --debug) lldb -- "$MORPHGLASS_APP/Contents/MacOS/KitGallery" ;;
    --logs|--telemetry) /usr/bin/open -n "$MORPHGLASS_APP"; /usr/bin/log stream --info --style compact --predicate 'process == "KitGallery"' ;;
    *) echo "usage: $0 [run|--web|--verify|--debug|--logs|--telemetry]" >&2; exit 2 ;;
esac
