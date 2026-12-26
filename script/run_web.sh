#!/usr/bin/env bash
# Created by ktiays on 2026/11/11.
# Copyright (c) 2026 ktiays. All rights reserved.
set -euo pipefail
MORPHGLASS_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MORPHGLASS_WEB_ARGS=(--serve --watch)
if [[ "${MORPHGLASS_BUILD_TYPE:-Release}" == "Debug" ]]; then
    MORPHGLASS_WEB_ARGS+=(--debug)
fi
if [[ -n "${MORPHGLASS_BUILD_DIR:-}" ]]; then
    MORPHGLASS_WEB_ARGS+=(--build-dir "$MORPHGLASS_BUILD_DIR")
fi
if [[ -n "${MORPHGLASS_LIGHTMORPH_SOURCE_DIR:-}" ]]; then
    MORPHGLASS_WEB_ARGS+=(--lightmorph "$MORPHGLASS_LIGHTMORPH_SOURCE_DIR")
fi
if [[ -n "${MORPHGLASS_WEB_PORT:-}" ]]; then
    MORPHGLASS_WEB_ARGS+=(--port "$MORPHGLASS_WEB_PORT")
fi
exec python3 "$MORPHGLASS_ROOT/script/web/build.py" "${MORPHGLASS_WEB_ARGS[@]}" "$@"
