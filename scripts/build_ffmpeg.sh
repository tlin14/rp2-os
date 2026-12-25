#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build"

if [ -x "$ROOT_DIR/build/ffmpeg" ] && [ "${1:-}" != "--force" ]; then
  ls -lh "$ROOT_DIR/build/ffmpeg"
  exit 0
fi

docker run --rm --platform=linux/arm/v7 \
  -v "$ROOT_DIR:/work" \
  rp2os-builder \
  sh -euc '
    apk add --no-cache openssl-dev perl make tar xz curl >/dev/null 2>&1
    if [ ! -d /work/build/ffmpeg-src ]; then
      mkdir -p /work/build/ffmpeg-src
      curl -sL https://ffmpeg.org/releases/ffmpeg-6.1.2.tar.xz | tar -xJ --strip-components=1 -C /work/build/ffmpeg-src
    fi
    cd /work/build/ffmpeg-src
    ./configure \
      --prefix=/tmp/ffout \
      --arch=armv7-a \
      --cpu=cortex-a7 \
      --enable-neon \
      --enable-small \
      --disable-debug \
      --disable-doc \
      --disable-ffplay \
      --disable-ffprobe \
      --disable-avdevice \
      --disable-postproc \
      --disable-network \
      --enable-network \
      --enable-openssl \
      --enable-nonfree \
      --disable-everything \
      --enable-protocol=file,pipe,http,https,tls,tcp \
      --enable-demuxer=mov,matroska,hls,mpegts,mp3,flac,ogg,wav,avi \
      --enable-decoder=h264,hevc,mpeg4,vp9,mjpeg,aac,mp3,flac,vorbis,opus,pcm_s16le,pcm_s24le,pcm_f32le \
      --enable-parser=h264,hevc,mpeg4video,aac,mpegaudio,opus,vorbis,flac \
      --enable-bsf=h264_mp4toannexb \
      --enable-muxer=rawvideo,pcm_s16le \
      --enable-encoder=rawvideo,pcm_s16le \
      --enable-filter=scale,pad,fps,format,aresample \
      --extra-cflags="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -O3"
    make -j"$(nproc)" ffmpeg
    cp ffmpeg /work/build/ffmpeg
    strip /work/build/ffmpeg
    ls -lh /work/build/ffmpeg
    ldd /work/build/ffmpeg
  '
