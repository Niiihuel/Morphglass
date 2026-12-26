#!/usr/bin/env bash
# Builds the gallery to release, on Linux: Clang, link-time optimization and a profile of the gallery in use, as
# "An app to release" in the README of Lightmorph tells. An app of your own takes the same two builds.
#
#   script/build_release.sh record    # then use .build/release-record/KitGallery for a while, and quit it
#   script/build_release.sh           # .build/release-profiled/KitGallery
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
profiles="$root/.build/release-profiles"
common=(-G Ninja -S "$root" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++ -DMORPHGLASS_BUILD_SDL=ON -DBUILD_TESTING=OFF)

if [[ "${1:-}" == record ]]; then
    mkdir -p "$profiles"
    # Wherever it is started from, it writes the profile there when it quits.
    cmake "${common[@]}" -B "$root/.build/release-record" \
        -DCMAKE_CXX_FLAGS="-fprofile-generate=$profiles" -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld"
    cmake --build "$root/.build/release-record" --target KitGallery
    echo "Use $root/.build/release-record/KitGallery for a while and quit it. Then run this again without 'record'."
    exit
fi

if ! compgen -G "$profiles/*.profraw" > /dev/null; then
    echo "There is no profile yet: run '$0 record' first." >&2
    exit 1
fi
llvm-profdata merge -o "$profiles/gallery.profdata" "$profiles"/*.profraw
# From nothing, so that no object keeps the profile of before.
cmake --fresh "${common[@]}" -B "$root/.build/release-profiled" \
    -DCMAKE_CXX_FLAGS="-fprofile-use=$profiles/gallery.profdata -flto=thin -ffunction-sections -fdata-sections" \
    -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld -flto=thin -Wl,--gc-sections -Wl,--icf=safe -Wl,-z,keep-text-section-prefix"
cmake --build "$root/.build/release-profiled" --clean-first --target KitGallery
