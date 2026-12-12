# Raspberry Pi Zero WH ベアメタル 落ち物パズルゲーム

Raspberry Pi Zero WH（BCM2835 / ARM1176JZF-S）を **OS なし（ベアメタル）** で動かす
落ち物パズルゲームです。HDMI に画面を描画し、UART（シリアル端末）で操作します
（USB キーボードにも対応可能）。起動・デバッグのログも UART に出力します。

## 機能

- **HDMI による画面描画**: VideoCore のメールボックス（レガシー FB、チャネル 1）で
  640x480 / 32bpp のフレームバッファを確保し、ピクセルを直接描画。
- **UART 入出力**: PL011 UART0（GPIO14/15）115200 8N1。シリアル端末からゲームを
  操作でき、起動ログもここに出力します。
- **USB キーボード入力（オプション）**: 成熟した C の USB ホストドライバ
  [USPi](https://github.com/rsta2/uspi) を統合（raw HID レポート方式）。

## リポジトリ構成

```
boot/                  SDカードのブートパーティション内容
  bootcode.bin         ファームウェア（raspberrypi/firmware）
  start.elf            〃
  fixup.dat            〃
  config.txt           起動設定
  kernel.img           ビルド生成物（ここへ出力）
include/               自作カーネルのヘッダ
src/                   自作カーネルのソース
  boot.S               エントリ・例外ベクタ・IRQ スタブ
  kernel.c             メインループ / 起動順序
  uart.c               PL011 UART0
  timer.c              システムタイマ・HZ カーネルタイマ
  interrupts.c         BCM2835 割り込みコントローラ
  mailbox.c            メールボックス（チャネル 1 / 8）
  framebuffer.c        フレームバッファ取得
  gfx.c / font.h       描画プリミティブ / 8x8 フォント
  libc.c               最小 mem/str/printf
  malloc.c             簡易ヒープ（バケット・フリーリスト）
  uspios.c             USPi が要求する環境関数（グルー）
  keyboard.c           USPi raw キーボードのラップ
  game.c               ゲーム本体（盤面・回転・消去・描画）
third_party/uspi/      ベンダリングした USPi（lib + include）
link.ld                リンカスクリプト（0x8000 起点）
Makefile               ビルドスクリプト
tools/deploy.ps1       SD カードへ boot/ をコピーするヘルパ
```

## 必要なもの

- Windows / MSYS2（または Linux）と `mingw32-make`
- ARM クロスコンパイラ `arm-none-eabi-gcc`（README 執筆時は
  Arm GNU Toolchain 15.3 で確認）
- Raspberry Pi Zero WH 本体、HDMI ケーブル、microSD
- （任意）操作・ログ確認用の 3.3V USB-シリアル変換器
- （任意）USB キーボード + OTG 変換 or ハブ（`ENABLE_USB_KEYBOARD=1` 時）

## ビルド

```bash
mingw32-make          # -> boot/kernel.img を生成
mingw32-make clean
```

成功すると `boot/kernel.img` ができます。

## SD カード準備と起動

1. microSD を **FAT32** にフォーマットします（先頭に単一の FAT32 パーティション）。
2. `boot/` の中身（`bootcode.bin`, `start.elf`, `fixup.dat`, `config.txt`,
   `kernel.img`）を **SD のルート** にコピーします。

   ```powershell
   # 例: SD が D: ドライブの場合
   .\tools\deploy.ps1 D:
   ```

   あるいは手動で `boot/` の 5 ファイルをコピーしても同じです。

3. SD を Raspberry Pi Zero WH に挿し、HDMI と（必要なら）USB-シリアル変換器を接続して電源を入れます。

> Pi Zero（ARMv6）は `kernel.img` を 0x8000 にロードして実行します
> （`kernel7.img` などは不要）。

## UART ログ

3.3V レベルの USB-シリアル変換アダプタを接続すると、起動メッセージと
USPi のログを確認できます。**5V は絶対に接続しないでください。**

| アダプタ側 | Raspberry Pi 側 |
|---|---|
| GND | GND（例: ピン 6） |
| TXD | GPIO15 / UART0 RXD（ピン 10） |
| RXD | GPIO14 / UART0 TXD（ピン 8） |

設定: **115200 baud, 8N1**。

## 起動確認（ACT LED）

本体の ACT LED（GPIO47、アクティブ Low）をブートステージ表示に使っています。
HDMI や UART をまだ確認していない段階でも、LED だけで起動状況と途中経過を判定できます。

| LED の様子 | 意味 |
|---|---|
| 電源投入直後に約 0.1 秒点灯 | カーネル実行開始 |
| 1 回明滅 | UART 初期化完了 |
| 2 回明滅 | フレームバッファ確保完了（HDMI 準備 OK） |
| 3 回明滅 | 初期化完了（ゲーム起動直前） |
| 4 / 5 回明滅 | USB キーボード有効時のみ: USB 初期化完了 / 失敗 |
| 高速点滅し続ける | 致命的エラー（例: フレームバッファ取得失敗） |
| 点灯しっぱなし | ゲーム起動完了・正常動作中 |

## 操作

| キー | 動作 |
|---|---|
| ← / → | 左右に移動（長押しでリピート） |
| ↓ | ソフトドロップ（長押しでリピート） |
| ↑ / X | 時計回りに回転 |
| Z | 反時計回りに回転 |
| Space | ハードドロップ |
| P | ポーズ / 再開 |
| R | リスタート |

### UART での操作（既定の入力）

シリアル端末（115200 8N1）から次のキーでそのまま操作できます。

| キー | 動作 |
|---|---|
| a / d | 左右に移動（j/l、h/k でも可） |
| s | ソフトドロップ |
| w / x | 時計回りに回転 |
| z | 反時計回りに回転 |
| space | ハードドロップ |
| p / r | ポーズ / リスタート |

> **USB キーボードを使う場合**: USB にキーボードを接続した上で
> `src/kernel.c` の `#define ENABLE_USB_KEYBOARD` を `1` にして再ビルドします。
> (USB 未接続時は、未給電の DWC レジスタ読み出しで CPU が止まるため、既定では
> 無効化しています。有効化時は初期化前に USB 電源を投入します。)


## ライセンス

- 自作コード（`src/`, `include/`, `Makefile`, `link.ld` など）: **MIT License**
- `third_party/uspi/`: **GPL v3**（Copyright (C) R. Stange）
  - USPi をリンクした `kernel.img` 全体は GPL v3 の支配下になります。再配布の際は
    USPi のソース（本リポジトリに同梱）を合わせて提供してください。
  - ソース取得元: https://github.com/rsta2/uspi （commit
    `80146e0c434d6a2111924af31dff3cfccdded20e`）
- `boot/` のファームウェア: Raspberry Pi ファームウェア
  （https://github.com/raspberrypi/firmware）
- `include/font.h` の 8x8 フォント: パブリックドメイン
  （https://github.com/dhepper/font8x8）
