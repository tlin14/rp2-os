#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

"$ROOT_DIR/scripts/build_os.sh"
"$ROOT_DIR/scripts/deploy_usb.sh" "$@"
