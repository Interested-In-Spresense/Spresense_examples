# LiveCamera - Spresense HDR Camera over USB CDC

Spresense のISX019 HDRカメラから連続的にJPEG画像をキャプチャし、拡張ボードのUSB CDCでPC上のビューアに送信するNuttXアプリケーションです。

## 概要

このアプリケーションはSpresense SDK内で実行され、以下の機能を提供します：

- **ISX019 HDRカメラ**からJPEG形式で連続撮影
- **1280x720** 解像度のHD動画ストリーミング
- **USB CDC (仮想シリアルポート)** を通じた PC ビューアへの転送
- **自動起動モード**: ファームウェア起動時に自動でカメラアプリを開始
- **手動起動**: NSHコマンドラインからの手動実行にも対応

## 参照元

このアプリケーションは NuttX SDK 付属の以下のサンプルコードをベースにしています：

```
spresense/sdk/apps/examples/camera/camera_main.c
spresense/sdk/apps/examples/usbserial/usbserial_main.c
```

これらのサンプルからの主な変更点：

- SD カード保存機能は不要なため削除
- LCD 表示機能は不要なため削除
- USB はバイナリデータ転送専用のrawモードで使用
- PC接続待機中は撮影を開始しない（DTR信号監視）
- Ctrl-C での正常終了に対応（nonblocking DQBUF）
- エラーハンドリング・部分書き込みに対応

## 処理フロー

```
電源投入
  ↓
USB CDC 登録・接続待機（自動起動の場合）
  ↓
PC側ビューアがUSBポート開放＆DTR有効化
  ↓
カメラ準備（S_FMT / REQBUFS / QBUF / STREAMON）
  ↓
連続撮影開始（VIDIOC_TAKEPICT_START）
  ↓
┌─→ JPEG画像を取得（VIDIOC_DQBUF）
│    ↓
│   JPEG検証・サイズチェック
│    ↓
│   USB経由でPC側へ送信
│    ↓
│   バッファ再投入（VIDIOC_QBUF）
│    ↓
│   フレームカウント更新
└─── 繰り返し（Ctrl-Cまたはフレーム数上限に達するまで）
  ↓
撮影停止（VIDIOC_TAKEPICT_STOP）
  ↓
リソース解放・クリーンアップ
  ↓
終了
```

## ビルド方法

詳細なビルド手順については、[README.md](../README.md) を参照してください。

### SDK の配置

このプロジェクトでは、Spresense SDK は以下の位置に配置することを想定しています：

```
Spresense_examples/
├── camera_apps/
│   ├── build.sh
│   └── livecamera/
└── spresense/                 ← SDK をここに配置
    └── sdk/
```

**デフォルト動作**: SDK が `../spresense/` にある場合、特に設定は不要です。

**カスタム位置**: SDK を別の場所に配置した場合は、`SPRESENSE_SDK_HOME` 環境変数で指定してください：

```bash
export SPRESENSE_SDK_HOME=/path/to/custom/spresense
bash build.sh
```

### クイックスタート

camera_apps フォルダで以下を実行します：

```bash
bash build.sh
```

このスクリプトは以下を実行します：
- 環境変数（`SPRESENSE_HOME`, `PATH`）の設定
- SDK 設定ツール実行（`python3 tools/config.py default livecamera/usbjpeg`）
- マルチプロセッサビルド（`make -j4`）

ビルド成功時は `spresense/sdk/nuttx.spk` が生成されます。

### 手動ビルド

別ターミナルでビルドを続ける場合は、先に以下を実行して環境を設定します：

```bash
export PATH="$HOME/spresenseenv/usr/bin:$PATH"
export SPRESENSE_HOME="$(pwd)/camera_apps"
cd spresense/sdk
make -j4
```

## 設定方法

### SDK 設定

このアプリケーションの設定は `configs/usbjpeg/defconfig` に定義されています。
以下の設定項目があります：

| 項目 | 設定値 | 説明 |
|------|--------|------|
| `VIDEO_STREAM` | y | ビデオストリーミングドライバ（必須） |
| `VIDEO_ISX019` | y | ISX019カメラセンサドライバ |
| `CXD56_CISIF` | y | CXD56 カメラインタフェース |
| `CXD56_I2C2` | y | I2C 2 ポート（カメラ制御用） |
| `CAMERA_APPS_LIVECAMERA` | y | このアプリケーション |
| `CAMERA_APPS_LIVECAMERA_AUTOSTART` | y | 自動起動を有効化 |
| `CDCACM` | y | CDC ACM（仮想シリアル）ドライバ |
| `CDCACM_CONSOLE` | n | CDC ACM をコンソールとして使わない |
| `SERIAL_TERMIOS` | y | POSIX termios サポート |
| `TTY_SIGINT` | y | Ctrl-C（SIGINT）サポート |

### 設定画面での変更

ビルド後に `make menuconfig` で対話的に設定を変更できます：

```bash
cd spresense/sdk
make menuconfig
```

変更を保存した場合は、以降 `build.sh` ではなく `make -j4` を使用してください（`build.sh` は毎回デフォルト設定に戻します）。

#### よくある変更

**自動起動を無効化する場合:**
```
Application Configuration
  → Spresense Camera Apps
    → JPEG camera over USB CDC
      → Start camera automatically at boot [OFF]
```

**スタックサイズを変更する場合:**
```
Application Configuration
  → Spresense Camera Apps
    → JPEG camera over USB CDC
      → livecamera stack size
```

## アプリケーション使用方法

### 自動起動モード（デフォルト）

ファームウェア書き込み後、電源投入時に自動的に `livecamera` が起動します：

```text
nsh> livecamera: autostarted as PID 95
nsh> 
```

PC側でビューアを開くと、DTR信号を受信して撮影を開始します。

### 手動起動モード

自動起動を無効化した場合、NSH プロンプトから手動で起動します：

```text
nsh> livecamera
```

### コマンドライン引数

#### フレーム数を指定して終了する場合

```text
nsh> livecamera 300
livecamera: streaming 1280x720 JPEG; Ctrl-C to stop
livecamera: stopped after 300 frame(s)
```

300フレーム撮影後に自動終了します。

#### 連続動作（無限撮影）

```text
nsh> livecamera 0
```

または

```text
nsh> livecamera
```

Ctrl-C が入力されるまで連続撮影します。

### 実行中の操作

#### バックグラウンド起動

自動起動中にリセットせずに再起動する場合：

```text
nsh> livecamera &
livecamera: autostarted as PID 95
nsh> 
```

#### 実行中のアプリケーション確認

```text
nsh> ps
  PID GROUP CPU TTICS   PRIVPAGES NPAGES VSIZE  RSS   COMMAND
------  -----  ---  -----  --------  ------  ------  -----  -----------
   95    95     0   38746   --       --      --     --     livecamera
```

#### 実行中のアプリケーション停止

```text
nsh> kill -2 95
```

再起動する場合：

```text
nsh> livecamera &
```

## 通信形式

PC 側ビューアとの通信フレーム形式：

```
+------+--------+--------+--------+--------+-----------+-----+----+
|  0   |   1    |   2    |   3    |   4-7  |  8 - N    | N+1-N+3 | N+4-N+7 |
+------+--------+--------+--------+--------+-----------+-----+----+
| 'S'  |  'P'   |  'R'   |  'S'   | Size (BE) | JPEG Body | 'E'  | 'N'  | 'D' | '\n' |
+------+--------+--------+--------+--------+-----------+-----+----+
 (同期マーカー) (JPEGサイズ、ビッグエンディアン)  (終了マーカー)
```

**詳細:**
- **SYNC**: `0x53505253` (`"SPRS"` = 4 bytes)
  - フレーム同期用マーカー
- **SIZE**: 4 bytes、ビッグエンディアン
  - JPEGボディのバイト数
- **JPEG Body**: variable length
  - JPEG画像データ（1280x720、JPEG形式）
- **END**: `0x454e440a` (`"END\n"` = 4 bytes)
  - フレーム終端マーカー

**通信速度:**
- 921600 bps（USB CDC、ホスト側設定値）
- 実際のUSB転送速度は「フルスピードUSB」の最大速度（12 Mbps）です。
  ボーレート設定はPC側との互換性のための設定値です。

**エラーハンドリング:**
- ビューアが接続されていない場合、`usbserial_connect()` は接続を待機
- PC側が接続を閉じた場合、エラーログを出力して終了
- USB バッファが満杯の場合、`poll()` で最大5秒待機。タイムアウト時は終了
- JPEG データの不正（先頭バイトが JPEG マーカー 0xFFD8 でない）はエラー扱い

## ソースコード構成

```
camera_apps/livecamera/
├── README.md                     このファイル
├── Kconfig                       NuttX Kconfig定義
├── Make.defs                     Make設定インクルード
├── Makefile                      ビルドルール
├── livecamera_main.c             メインアプリケーション
├── configs/
│   └── usbjpeg/
│       └── defconfig             SDK設定（usbjpeg構成）
└── tests/
    └── ...                       テストコード
```

**主要な関数:**

| 関数 | 説明 |
|------|------|
| `main()` | アプリケーションのメインルーチン |
| `camera_prepare()` | カメラを準備（S_FMT、REQBUFS、QBUF、STREAMON） |
| `get_camimage()` | JPEG画像を取得（VIDIOC_DQBUF） |
| `release_camimage()` | バッファを再投入（VIDIOC_QBUF） |
| `usbserial_connect()` | USB CDC登録・接続待機 |
| `usbserial_prepare()` | USB raw設定・DTR待機 |
| `send_jpeg()` | JPEG画像をフレーム形式で送信 |
| `write_all()` | 完全書き込み（エラーハンドリング含む） |

## 技術仕様

| 項目 | 仕様 |
|------|------|
| **カメラセンサ** | Sony ISX019（HDR対応） |
| **解像度** | 1280 x 720 |
| **フォーマット** | MJPEG（Motion JPEG） |
| **ホワイトバランス** | DAYLIGHT（固定） |
| **メモリバッファ** | 512 KiB、32バイト境界アライン |
| **バッファモード** | USERPTR（1フレーム用） |
| **キャプチャモード** | STILL_CAPTURE（静止画連続撮影） |
| **USB仕様** | CDC ACM（仮想シリアルポート） |
| **USB速度** | Full-Speed USB（12 Mbps実効） |
| **フレーム同期** | "SPRS" + サイズ + JPEG + "END\n" |
| **タスク優先度** | 100（デフォルト、設定可能） |
| **スタックサイズ** | 4096 bytes（デフォルト、設定可能） |

## 既知の制限と注意事項

### リソース管理
- カメラはビデオデバイス `/dev/video` 専用です。他のアプリケーションと同時実行はできません。
- USB CDC も排他制御されており、`sercon`、`usbserial`、他のカメラアプリと同時起動はできません。
- アプリケーション自身が USB CDC を登録・解除するため、手動で `sercon` を実行する必要はありません。

### パフォーマンス
- **実効フPS**: 撮影時間 + JPEG圧縮時間 + USB転送時間に依存します。
  実装上の最大FPSは測定していません。
- **USB バッファ**: PC側ビューアが読み込まないと、5秒でタイムアウトして終了します。
- **切断時の再接続**: PC側でビューアを閉じた後、ビューア再起動前に `livecamera` を再起動する必要があります
  （USBポートが再列挙されるため）。

### カメラ検出
- ISX019 カメラが接続されていない場合、`video_initialize` がエラーを返し、アプリは起動に失敗します。
- エラー時は NSH コンソール（メインボード側）にエラーログが出力されます。

### 信号処理
- Ctrl-C（SIGINT）での終了に対応しています。
- 自動起動タスクの停止は `kill -2 <PID>` で行います。

## トラブルシューティング

### ビルドエラー: arm-none-eabi-gcc が見つからない

```bash
# ツールチェーンのPATH確認
ls -la $HOME/spresenseenv/usr/bin/arm-none-eabi-gcc

# 存在する場合はPATH再設定
export PATH="$HOME/spresenseenv/usr/bin:$PATH"
```

### ビルドエラー: livecamera/usbjpeg が見つからない

```bash
# SPRESENSE_HOME の確認
echo $SPRESENSE_HOME

# 正しく設定されていない場合
export SPRESENSE_HOME="$(pwd)/camera_apps"
```

### 実行時エラー: "video_initialize failed"

- ISX019 カメラが接続されていないか、接続不良の可能性があります。
- コネクタを確認し、必要に応じて再接続してください（電源を切ってから）。

### 実行時エラー: "configure USB raw mode / wait for PC viewer (DTR)"

- USB CDC がPC側で認識されていない。
- PC側のデバイスマネージャーまたは `dmesg` で `/dev/ttyACM0` が登録されているか確認。

### PC側で画像が受信できない

1. **ポートの確認**: PC側のシリアルポートが正しく指定されているか確認
   - Linux: `/dev/ttyACM0` など
   - Windows: `COM3` など
2. **権限の確認**（Linux）: `sudo usermod -aG dialout $USER`
3. **別のアプリケーションがポートを占有していないか**: シリアル端末を閉じてから再試行
4. **USB ケーブル**: ケーブルが拡張ボード側に正しく接続されているか確認

## ライセンス

このアプリケーションは Apache License 2.0 の下で提供されています。
詳細は `livecamera_main.c` ヘッダーのコメントを参照してください。

## 参考資料

- [Spresense Developer サイト](https://developer.sony.com/spresense/)
- [NuttX Video Framework](http://nuttx.apache.org/doku.php?id=documentation:nuttxportingguide:video)
- [USB CDC ACM](http://www.usb.org/developers/defined_class)
- [Processing ビューア](../../Processing/LiveCamera/README.md)
- [プロジェクト全体README](../README.md)

## サポート

問題が発生した場合は、以下の情報を含めて報告してください：

1. **エラーメッセージ全文**: 標準出力・エラー出力の完全なテキスト
2. **ビルド環境**: `arm-none-eabi-gcc --version`、Python バージョン
3. **ハードウェア**: メインボード型番、拡張ボード型番、カメラ接続確認
4. **再現手順**: エラーが発生するまでの具体的な手順
5. **ファームウェアバージョン**: SDK commit hash（README.md参照）
