#!/bin/bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Compiles the tool's small FFmpeg: just enough to read the intro and the music of the game, and the mp3 files of the added songs, under the
# LGPL 2.1 or later license.
#   bash fabrique/ffmpeg/compiler.sh ffmpeg-9.1.tar.xz [work folder]      -> fabrique/obj/ffmpeg.exe
# To be run in MSYS2 (MINGW64), after "pacman -S make mingw-w64-x86_64-gcc". The archive comes from https://ffmpeg.org/releases/;
# nothing in it is modified.
set -e
SOMME=1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433
arret() { echo "$1" >&2; exit 1; }
[ -f "$1" ] || arret "To do first: download https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz, then give its path: compiler.sh ffmpeg-9.1.tar.xz"
for x in make gcc; do command -v $x >/dev/null || arret "$x is missing. To do first, in MSYS2 (MINGW64): pacman -S make mingw-w64-x86_64-gcc"; done
ici=$(cd "$(dirname "$0")" && pwd)
archive=$(realpath "$(cygpath -u "$1")"); travail=$2      # cygpath: tar takes "C:" for the name of a computer
echo "$SOMME  $archive" | sha256sum -c - || arret "This is not the ffmpeg-9.1.tar.xz of ffmpeg.org: download it again"
[ -n "$travail" ] || { travail=$(mktemp -d); trap 'cd / && rm -rf "$travail"' EXIT; }     # ours: deleted at the end
mkdir -p "$travail" "$ici/../obj"; cd "$travail"
export TMP=$(cygpath -m "$PWD") TEMP=$(cygpath -m "$PWD")      # otherwise gcc aims at C:/WINDOWS
export SOURCE_DATE_EPOCH=1767225600      # the date that ld and strip write in the exe: always the same
[ -d ffmpeg-9.1 ] || tar -xJf "$archive"
mkdir -p construction; cd construction
liste() { local genre=$1; shift; for x in "$@"; do printf -- '--enable-%s=%s ' "$genre" "$x"; done; }
[ -f ffbuild/config.mak ] || ../ffmpeg-9.1/configure --arch=x86_64 --target-os=mingw64 \
    --disable-everything --disable-autodetect --disable-network --disable-doc --disable-debug --disable-x86asm \
    --disable-ffplay --disable-ffprobe --disable-avdevice --enable-static --disable-shared --enable-small \
    --disable-pthreads --enable-w32threads --extra-ldflags=-static \
    $(liste protocol file pipe fd) \
    $(liste demuxer mpegps h264 wav adx mp3) \
    $(liste parser h264 adx mpegaudio) \
    $(liste decoder h264 atrac3p adpcm_adx mp3float) \
    $(liste encoder mpeg2video mjpeg pcm_s16le) \
    $(liste muxer mpeg2video mjpeg pcm_s16le) \
    $(liste filter aresample aformat anull null format scale volume)
make -j"${TACHES:-$(nproc)}" ffmpeg.exe
strip -o "$ici/../obj/ffmpeg.exe" ffmpeg.exe
cp ffbuild/config.log "$ici/../obj/ffmpeg_config.log"
"$ici/../obj/ffmpeg.exe" -hide_banner -L | head -3
ls -la "$ici/../obj/ffmpeg.exe"
