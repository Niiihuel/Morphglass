#!/bin/bash
# Created by niihuel on 2026/12/27.
# Copyright (c) 2026 niihuel. All rights reserved.

# Makes KitGallery/Resources/Video/raw/landscapes.mp4, what the player's page of KitGallery plays, from the gallery's
# own photographs: a slow approach to each, chords made of sines, and subtitles in two languages. Needs FFmpeg.
set -euo pipefail
cd "$(dirname "$0")/../.."
photographs=KitGallery/Resources/KitGallery/Wallpapers
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
subtitles() {
    local index=0 start end
    for words in "$@"; do
        start=$((index * 6 + 1)) end=$((index * 6 + 5)) index=$((index + 1))
        printf '%d\n00:00:%02d,000 --> 00:00:%02d,000\n%s\n\n' "$index" "$start" "$end" "$words"
    done
}
subtitles "The coast" "The mountains" "The sunset" "The waves" > "$work/en.srt"
subtitles "La costa" "Las montañas" "El atardecer" "Las olas" > "$work/es.srt"
# Four pictures of seven seconds, the last one of each over the first one of the next.
approach="scale=3840:-2,crop=3840:2160,zoompan=z='1+0.0006*on':x='(iw-iw/zoom)/2':y='(ih-ih/zoom)/2':d=210:s=960x540:fps=30"
chord() { # <lowest note in hertz> <third> <fifth>
    printf "aevalsrc='0.05*(sin(2*PI*%s*t)+sin(2*PI*%s*t)+sin(2*PI*%s*t)+0.5*sin(4*PI*%s*t))':s=48000:d=7" "$1" "$2" "$3" "$1"
}
mkdir -p KitGallery/Resources/Video/raw
ffmpeg -v error -y -i $photographs/coast_light.jpg -i $photographs/mountains_light.jpg \
    -i $photographs/sunset_dark.jpg -i $photographs/waves_dark.jpg -i "$work/en.srt" -i "$work/es.srt" \
    -filter_complex "[0]${approach}[a];[1]${approach}[b];[2]${approach}[c];[3]${approach}[d];
        [a][b]xfade=duration=1:offset=6[ab];[ab][c]xfade=duration=1:offset=12[abc];
        [abc][d]xfade=duration=1:offset=18,format=yuv420p[video];
        $(chord 130.81 164.81 196.00)[e];$(chord 110.00 130.81 164.81)[f];
        $(chord 87.31 110.00 130.81)[g];$(chord 98.00 123.47 146.83)[h];
        [e][f]acrossfade=d=1[ef];[ef][g]acrossfade=d=1[efg];[efg][h]acrossfade=d=1,
        afade=t=in:d=2,afade=t=out:st=22:d=3,aformat=channel_layouts=stereo[sound]" \
    -map '[video]' -map '[sound]' -map 4 -map 5 -c:v libx264 -preset veryslow -crf 31 -g 60 \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 -c:a aac -b:a 64k -c:s mov_text \
    -metadata:s:a:0 language=und -metadata:s:s:0 language=eng -metadata:s:s:1 language=spa \
    -disposition:s:0 0 -disposition:s:1 0 -movflags +faststart -map_metadata -1 -fflags +bitexact \
    KitGallery/Resources/Video/raw/landscapes.mp4
