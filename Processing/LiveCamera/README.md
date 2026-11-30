# LiveCamera - Spresense HDR Camera Viewer

Spresense 拡張ボードのUSB CDCから JPEG画像データを受信し、PCでリアルタイム表示するProcessing ビューアアプリケーションです。

## 概要

このアプリケーションは、Spresense HDRカメラ（ISX019）から連続送信されるJPEG画像をUSB経由で受信し、Processing のウィンドウにリアルタイムで表示します。

- **通信形式**: `"SPRS" + JPEGバイト数（4バイト、ビッグエンディアン） + JPEG本体 + "END\n"`
- **解像度**: 1280 x 720
- **通信速度**: 921600 bps（USB CDCの設定値）
- **必要環境**: Processing 3.0以上（Javaモード）、Spresense拡張ボード

## 前提条件

### ハードウェア
- Spresense メインボード
- Spresense 拡張ボード（USB CDC対応）
- ISX019 HDRカメラ
- USB ケーブル（2本：メインボード用、拡張ボード用）

### ソフトウェア
- Processing 3.0 以上
- Serialライブラリ（Processing IDE に統合済み）
- 該当するシステムのシリアルポート対応

## 環境構築

### Processing のインストール

1. [Processing 公式サイト](https://processing.org/download) から、ご使用のOSに対応したバージョンをダウンロード・インストールします。

### シリアルライブラリの確認

通常、Processing IDE に Serialライブラリは統合されています。IDE の起動時にライブラリが自動的に読み込まれます。

```
Sketch > Import Library > Serial
```

上記でSerialライブラリが表示されれば、インストール済みです。

## ビルドと実行

### 1. ファームウェアの準備

Spresense SDKとlivecameraアプリケーションがビルド済みであることを前提とします。ビルド方法は [camera_apps/README.md](../camera_apps/README.md) を参照してください。

### 2. ハードウェア接続

1. 電源を切った状態でISX019カメラをメインボードに接続します。
2. メインボード側のUSBをPCに接続します（書き込み・NSH コンソール用）。
3. 拡張ボード側のUSBもPCに接続します（画像転送専用）。
   - メインボード側のコンソールポート: 通常 `/dev/ttyUSB0`（Linux）
   - 拡張ボード側のデータポート: アプリ起動後 `/dev/ttyACM0`（Linux）
   - ※PCの接続状態により番号は変わります

4. ファームウェアをメインボード側へ書き込みます：

   ```bash
   bash spresense/sdk/tools/flash.sh -c /dev/ttyUSB0 spresense/sdk/nuttx.spk
   ```

5. 電源を入れます。カメラアプリは自動起動し、PC接続を待ちます。

### 3. Processing での実行

#### 方法1: Processing IDE から実行

1. Processing IDE を起動します。
2. `File > Open` から `Processing/LiveCamera/LiveCamera.pde` を開きます。
3. スケッチ内の `SERIAL_PORTNAME` を、拡張ボード側のシリアルポート名に変更します：
   - **Linux 例**: `"/dev/ttyACM0"`
   - **Windows 例**: `"COM3"`（またはほかのポート番号）
   - **macOS 例**: `"/dev/tty.usbmodem14101"`

4. Processing IDE の `Sketch > Run` をクリック、または `Ctrl+R`（`Cmd+R` on Mac）を押します。

5. 利用可能なシリアルポート一覧がコンソールに出力されるので、正しいポート が選択されていることを確認してください。

#### 方法2: コマンラインから実行

Processing に付属する `processing-java` を使用して、コマンドラインから起動できます。

プロジェクトルート（`spresense-workspace2/`）から実行してください：

```bash
processing-java --sketch="$(pwd)/Processing/LiveCamera" --run COM3
```

- `COM3` は実装環境に合わせて変更してください（例：`/dev/ttyACM0`）
- 引数を省略するとスケッチ内の `SERIAL_PORTNAME` が使用されます

**WSLの場合**: Windows版 Processing を起動する場合は、パスを Windows形式に変換してください：

```bash
processing-java --sketch="$(wslpath -w "$(pwd)/Processing/LiveCamera")" --run COM3
```

#### 方法3: Processing付属のバイナリから実行

```bash
# Linux / macOS
<Processing install path>/processing

# Windows
<Processing install path>\processing.exe
```

IDE から LiveCamera.pde を開き、ボタンをクリックして実行します。

### 4. 実行結果の確認

- Processing ウィンドウが開き、撮影した画像がリアルタイムで表示されます。
- ウィンドウタイトルに `Spresense LiveCamera - 1280x720 - frame <番号>` のように表示されます。
- 受信フレームが増えていれば、通信が正常に行われています。

## トラブルシューティング

### シリアルポートが見つからない

1. Processing のコンソール出力でポート一覧を確認します。
2. 以下の手順でポート状態を確認します：

   **Linux の場合:**
   ```bash
   ls -la /dev/ttyACM* /dev/ttyUSB*
   ```

   **Windows の場合:** デバイスマネージャーで確認します。

3. ファームウェアが正しく起動しているか、メインボード側のコンソール（`/dev/ttyUSB0`）で確認します。

### シリアルポートへのアクセス権限エラー（Linux）

Linux でシリアルポート接続時に権限エラーが発生する場合：

```bash
# dialout グループに現在のユーザーを追加
sudo usermod -aG dialout $USER

# グループ変更を反映させるため、ログアウト後にログインします
# または新しいシェルセッションを開始します
su - $USER
```

### USB ポートを開けない

1. 同じポートが別のアプリケーション（シリアル端末など）で開かれていないか確認します。
2. 拡張ボード側のUSBケーブルが正しく接続されているか確認します。
3. ファームウェア側でUSB CDCが正しく登録されているか、メインボード側のコンソールログで確認します。

### 画像が表示されない

1. ファームウェアが正常に起動しているか、メインボード側のコンソール（`/dev/ttyUSB0`）で確認します。
   - `livecamera` コマンドが実行中である。
   - USBポートが `/dev/ttyACM0` として認識されている。

2. Processing ウィンドウが `waiting for JPEG` と表示している場合は、カメラがフレームを送信中です。受信待機状態は正常です。

3. **タイムアウトメッセージが表示される場合**: 接続が不安定な可能性があります。
   - Processing を閉じて再起動します。
   - ファームウェア側で livecamera を停止し、再度起動します。
   - USBケーブルを再接続してから実行します。

## スケッチの設定

### ポート名の変更

スケッチ冒頭の以下の部分でシリアルポート名を指定します：

```java
final String SERIAL_PORTNAME = "/dev/ttyACM0";
```

変更後は `Sketch > Run` で再実行します。

### 通信速度の変更

通信速度（ボーレート）は以下で指定されています。通常は変更不要です：

```java
final int SERIAL_BAUDRATE = 921600;
```

### バッファサイズの変更

受信バッファの最大サイズは以下で設定されています：

```java
final int MAX_JPEG_SIZE = 512 * 1024;  // 512 KiB
```

## 通信形式（詳細）

Spresense ファームウェアから送信されるデータフレーム形式：

```
+--------+---+---+---+---+-----------+-------+---+---+---+
| "SPRS" | B3| B2| B1| B0| JPEG Body | "END" | CR| LF|
+--------+---+---+---+---+-----------+-------+---+---+---+
 (同期)   (JPEGサイズ、ビッグエンディアン)  (終端マーカー)
```

- **SYNC**: `"SPRS"` (4 bytes)
- **Size**: JPEGボディの長さ（4 bytes、ビッグエンディアン、ネットワークバイト順）
- **JPEG Body**: JPEG画像データ（variable length）
- **END**: `"END\n"` (4 bytes)

Processing ビューアはこのフレーム形式を解析し、受信状態機械で不正なフレームを検出・再同期します。

## テスト

Spresense ファームウェアとProcessing ビューアの通信形式を検証するテストが用意されています。プロジェクトルート（tests/ フォルダがある場所）で実行します：

```bash
# Processing ビューアの受信状態機械をテストします
python3 tests/test_receiver.py
```

詳細は [camera_apps/README.md](../camera_apps/README.md) を参照してください。

## パフォーマンス

実効フレームレート（FPS）は以下の要因に依存します：

- Spresense カメラの撮影処理
- JPEG圧縮・エンコード
- USBの転送速度と遅延
- PC側のシリアル受信・画像デコード・表示処理

ネットワーク遅延やPC負荷が高い場合、フレームレートが低下する可能性があります。

## 仕様

| 項目 | 仕様 |
|------|------|
| カメラセンサ | Sony ISX019（HDR対応） |
| 解像度 | 1280 x 720 |
| フォーマット | JPEG |
| ホワイトバランス | DAYLIGHT（固定） |
| バッファサイズ | 512 KiB（1フレーム） |
| 通信規格 | USB CDC (仮想シリアルポート) |
| 通信速度設定値 | 921600 bps |
| 通信プロトコル | カスタム（SPRS + サイズ + データ + END） |
| ウィンドウ表示サイズ | 1280 x 720（アスペクト比は保持） |

## 既知の制限

- アスペクト比は保持されますが、画面サイズに自動縮小されます。
- 受信エラーが発生した場合、次のフレームまで待機します。
- PC未接続時やビューアがデータを読み込まないと、ファームウェア側のUSB バッファが満杯になり、5秒のタイムアウト後にアプリが終了します。

## ライセンス

このプロジェクトはSpresense SDK サンプルコードと Arduino版サンプル（[Spresense-Playground](https://github.com/TomonobuHayakawa/Spresense-Playground)）をベースにしています。

## 参考資料

- [Spresense Developer サイト](https://developer.sony.com/spresense/)
- [Processing 公式サイト](https://processing.org/)
- [Spresense SDK Documentation](https://sonydevworld.github.io/spresense-docs/)
- [Arduino版 LiveCamera](https://github.com/TomonobuHayakawa/Spresense-Playground/tree/master/IntegrationWithProcessing/LiveCamera/viaUSBSerial/JPEG)

## サポート

問題が発生した場合は、以下の情報を確認してください：

1. ファームウェア側のビルドが成功しているか（`nuttx.spk` が生成されたか）
2. メインボード側のコンソールにエラーメッセージがないか
3. 拡張ボード側のUSBがPCで認識されているか（デバイスマネージャーで確認）
4. Processing IDE のコンソールにエラーメッセージがないか
5. `SERIAL_PORTNAME` が正しく設定されているか

詳細なトラブルシューティングは [camera_apps/livecamera/README.md](../camera_apps/livecamera/README.md) を参照してください。
