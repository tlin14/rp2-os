#!/usr/bin/env bash
set -euo pipefail

echo "=== ADB Devices ==="
adb devices -l

echo ""
echo "=== Kernel & Architecture ==="
adb shell "uname -a"
adb shell "cat /proc/cmdline"

echo ""
echo "=== CPU & Memory ==="
adb shell "cat /proc/cpuinfo | grep -E 'Processor|model name|Features|Hardware'"
adb shell "cat /proc/meminfo | head -n 5"

echo ""
echo "=== Storage & Partitions ==="
adb shell "df -h"
adb shell "ls -la /dev/block/platform/*/by-name/ 2>/dev/null || cat /proc/dumchar_info 2>/dev/null || cat /proc/partitions"

echo ""
echo "=== Framebuffer & Input Devices ==="
adb shell "ls -la /dev/graphics/fb* /dev/fb* 2>/dev/null || true"
adb shell "cat /sys/class/graphics/fb0/virtual_size /sys/class/graphics/fb0/bits_per_pixel 2>/dev/null || true"
adb shell "cat /proc/bus/input/devices | grep -E 'Name=|Handlers='"
