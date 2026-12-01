#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
export SPRESENSE_HOME="$workspace/.."
export PATH="$HOME/spresenseenv/usr/bin:$PATH"

# SDK パス: 環境変数で指定なければデフォルトのカレントを使用
sdk_path="${SPRESENSE_SDK_HOME:-$workspace/../../spresense}"

cd "$sdk_path/sdk"
python3 tools/config.py default livecamera/usbjpeg
make -j4
