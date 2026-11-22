#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
export SPRESENSE_HOME="$workspace/camera_apps"
export PATH="$HOME/spresenseenv/usr/bin:$PATH"

cd "$workspace/spresense/sdk"
python3 tools/config.py default livecamera/usbjpeg
make -j4
