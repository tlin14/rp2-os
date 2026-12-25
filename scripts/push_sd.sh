#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 2 ]; then
  echo "Usage: $0 <local-file> <sd-relative-path>"
  exit 1
fi

LOCAL_FILE="$1"
SD_DEST="/mnt/sd/${2#/}"
SD_DIR="$(dirname "$SD_DEST")"
FILE_SZ="$(stat -f%z "$LOCAL_FILE" 2>/dev/null || stat -c%s "$LOCAL_FILE")"
CHUNK_MAX=$((200 * 1024 * 1024))

adb get-state >/dev/null
adb exec-out "/usr/bin/rp2-su mkdir -p '$SD_DIR'"

if [ "$FILE_SZ" -le "$CHUNK_MAX" ]; then
  TMP_PATH="/tmp/$(basename "$LOCAL_FILE")"
  adb push "$LOCAL_FILE" "$TMP_PATH"
  adb exec-out "/usr/bin/rp2-su sh -c \"cp -f '$TMP_PATH' '$SD_DEST' && rm -f '$TMP_PATH' && sync\""
else
  TMP_DIR="$(mktemp -d)"
  trap 'rm -rf "$TMP_DIR"' EXIT
  split -b 200m "$LOCAL_FILE" "$TMP_DIR/part_"
  adb exec-out "/usr/bin/rp2-su rm -f '${SD_DEST}.part' /tmp/rp2_push_chunk"
  for part in "$TMP_DIR"/part_*; do
    adb push "$part" /tmp/rp2_push_chunk
    adb exec-out "/usr/bin/rp2-su sh -c \"cat /tmp/rp2_push_chunk >> '${SD_DEST}.part' && rm -f /tmp/rp2_push_chunk\""
  done
  adb exec-out "/usr/bin/rp2-su sh -c \"mv -f '${SD_DEST}.part' '$SD_DEST' || cp -f '${SD_DEST}.part' '$SD_DEST'; rm -f '${SD_DEST}.part'; sync\""
fi

REMOTE_SZ="$(adb exec-out "/usr/bin/rp2-su stat -c%s '$SD_DEST' 2>/dev/null" | tr -d '\r\n')"
if [ "$REMOTE_SZ" != "$FILE_SZ" ]; then
  echo "ERROR: Size mismatch on $SD_DEST (got ${REMOTE_SZ:-0}, expected $FILE_SZ)"
  exit 1
fi

echo "Copied $LOCAL_FILE -> $SD_DEST ($REMOTE_SZ bytes verified)"
