# Camera Applications - Spresense SDK

Spresense 用カメラアプリケーションの集約フォルダです。

## 利用可能なアプリケーション

### LiveCamera

**パス**: `livecamera/`

Spresense の ISX019 HDR カメラから連続的に JPEG 画像をキャプチャし、USB CDC でPC上のビューアに送信するアプリケーション。

詳細は [livecamera/README.md](./livecamera/README.md) を参照してください。

**ビルド方法**:
```bash
cd livecamera
bash build.sh
```

## ビルドシステム

### 各アプリケーションの build.sh

各カメラアプリケーションは独自の `build.sh` を持ちます。

```bash
# LiveCamera をビルド
cd livecamera
bash build.sh
```

### SDK パスの構造

```
Spresense_examples/
├── camera_apps/
│   ├── livecamera/
│   │   └── build.sh       ← LiveCamera 用
│   ├── Makefile
│   └── Kconfig
└── spresense/             ← ../../spresense
    └── sdk/
```

## ディレクトリ構造

```
camera_apps/
├── README.md              (このファイル)
├── Makefile               (NuttX ビルド設定)
├── Kconfig                (NuttX コンフィグ定義)
├── .gitignore
│
└── livecamera/            (ISX019 カメラ ビューアアプリ)
    ├── README.md
    ├── build.sh           (livecamera 専用ビルドスクリプト)
    ├── livecamera_main.c
    └── configs/
        └── usbjpeg/
            └── defconfig
```

## 環境変数

- **SPRESENSE_HOME**: camera_apps ディレクトリのパス（各 build.sh で自動設定）
- **SPRESENSE_SDK_HOME**: SDK ディレクトリの完全パス（デフォルト: `../../spresense`）
- **PATH**: Spresense 環境 bin ディレクトリを追加（`$HOME/spresenseenv/usr/bin`）

## トラブルシューティング

### ビルド失敗

1. **SDK が見つからない**
   ```bash
   export SPRESENSE_SDK_HOME=/correct/path/to/spresense
   bash build.sh
   ```

2. **環境変数が設定されていない**
   - `$HOME/spresenseenv/usr/bin` が PATH に含まれているか確認
   - `python3` がインストールされているか確認

3. **設定が前回と異なる場合**
   ```bash
   cd ../../spresense/sdk
   rm -rf .config
   cd -
   bash build.sh
   ```

## 参考資料

- [LiveCamera アプリケーション詳細](./livecamera/README.md)
- [Processing PC ビューア](../Processing/README.md)
- Spresense 公式ドキュメント: https://developer.sony.com/file/download/spresense-sdk-docs-en
