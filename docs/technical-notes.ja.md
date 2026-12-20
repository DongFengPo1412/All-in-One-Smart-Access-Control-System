# Three-Mode Access Control Prototype — 技術ノート

[简体中文](technical-notes.zh-CN.md) · [English](technical-notes.en.md) · **日本語** · [概要](../README_JA.md)

<a id="source-map"></a>

## ソースと版の根拠

| 部分 | ソース・役割 |
| :--- | :--- |
| 主処理 | [main.c](../STM32_Project/Core/Src/main.c)：初期化、6ページ、3経路、登録削除。 |
| UART | [usart.c](../STM32_Project/Core/Src/usart.c)、[割込み](../STM32_Project/Core/Src/stm32f1xx_it.c)：指紋受信・顔認識イベント。 |
| 機器 | [AS608.c](../STM32_Project/Core/Src/AS608.c)、[RC522.c](../STM32_Project/Core/Src/RC522.c)：パケット・レジスタ。 |
| UI・実行 | [OLED.c](../STM32_Project/Core/Src/OLED.c)、[key.c](../STM32_Project/Core/Src/key.c)、[Servo.c](../STM32_Project/Core/Src/Servo.c)、[tim.c](../STM32_Project/Core/Src/tim.c)。 |
| 保存 | [myflash.c](../STM32_Project/Core/Src/myflash.c)、[定数](../STM32_Project/Core/Inc/myflash.h)。 |
| 視覚 | [boot.py](../K210_Project/boot.py)、[モデル制約](../K210_Project/redme.md)。 |
| 工程 | [ioc](../STM32_Project/SmartAccessControlSystem.ioc)、[リンク](../STM32_Project/STM32F103C8TX_FLASH.ld)、`.cproject`。 |

授業 `7Project` を基に保守修正したため、現在は保存版とバイト一致しません。写真とモデルは保持し、異なる過去版の機能は混在させていません。

<a id="authentication"></a>

## 3つの判定

**カード：** 主ループは`PcdRequest/PcdAnticoll`とUID比較です。レベル1衝突防止で4バイトとXOR BCCを確認します。選択・CRC・セクタ認証・読書き関数もありますが、解錠経路で暗号認証や完全な複数カード二分木探索を実行する根拠にはなりません。

**指紋：** MCUはEF01・アドレス・種別・長さ・命令・加算チェックサムを構成します。特徴・検索はAS608内部で、想像上の特徴点グラフ式をMCU独自アルゴリズムとはしません。2回採取でbuffer1/2、Match、RegModel、StoreCharを実行し、UIは0–3です。0から300項目を検索し、成功かつ`mathscore>100`で解錠します。百分率ではありません。

**顔：** KPU YOLO2、ランドマーク、5点アフィン、特徴ネット、`face_encode/face_compare`です。コメントは196次元としますが構造・学習・出力形状の検証はなく、独自学習や特定の正規化コサイン式は断定しません。SDKスコア`>80`はコサイン0.72や認識率80%ではありません。ライブネス・写真攻撃・FAR/FRRは未評価です。

K210の現地登録・読込は名前に対応する10件に制限し、消去関数のグローバル更新を修正しました。遠隔A/B/C入力は無効のままです。顔イベントはASCII `1`とベストエフォートの確認送信であり、ID・連番・リプレイ防止はありません。製品用の認証済み錠ではありません。

<a id="storage-actuation"></a>

## 保存とサーボ

UIDは従来の `0x08009000/04/08/0C`、各4バイトを維持します。プログラム領域を36 KiBに制限してUIDページを予約し、超過はリンクエラーにします。物理Flashは64 KiBで、ページ以降はプログラムに割り当てません。書き込みは UID ページ内のアラインメントを満たす範囲に限ります。書き込みのたびに 4 スロットを読み直し、HAL の戻り値と対象スロットの内容を確認します。カードの削除結果は OLED とシリアル出力で共通です。トランザクションと停電復旧はなく、登録を保持する際は書込器の全消去を避ける必要があります。



タイマ72 MHz、PSC719、ARR1999の場合：

```math
T=\frac{(719+1)(1999+1)}{72\times10^6}=0.020\,s,\qquad t_{high}=CCR\times10\,\mu s
```

CCR50/175は0.5/1.75 msで、旧CCR500/1500や校正済み0°/90°ではありません。`ControlServo`は3 s待って戻り、扉・錠・角度のフィードバックはありません。

<a id="state"></a>

## 主ループと設計上の制約

画面 0 では最新の顔認証通知、KEY1、カードの順に確認し、カードがない場合に指紋モジュールをポーリングします。KEY1 は押下と解放の両方で 20 ms のチャタリング対策を行い、解錠処理を止めずに、キーを離したときにメニューを開きます。画面 1 は 4 項目の管理メニュー、画面 2～5 はカードと指紋の登録・削除用です。管理画面ではキーを離すまで待機し、結果表示には固定の待ち時間があります。

解錠画面では受信から 1 秒未満の顔認識イベントを一度だけ処理し、画面を離れると保留分を破棄します。指紋削除は AS608 の応答が `0x00` のときだけ成功と表示し、拒否と応答不成立を区別します。

指紋ACKに対し長さ、アドレス、加算検査符号を有界に検査します。指紋フレームの区切りを検出する USART1 のみで IDLE 割り込みを有効にし、ISR が受信データのコピーと 16 ビットの長さを渡します。USART2 は K210 から 1 バイト受信するたびに次の受信を設定し、確認応答のノンブロッキング送信を試みます。AS608起動は最大5回で、未接続時は指紋操作を無効にしてカード・顔経路を維持します。

OLEDはPB6/7ソフト時序、書込0x78、ACK無検査で、ハードI2Cではありません。RC522もGPIO SPIです。2チップへの分担は電気的絶縁や安全境界の証明ではありません。

<a id="implementation-status"></a>

## 検証と未完成部分

STM32 ファームウェアを ARM GCC 13.3（`-Os`）でコンパイルし、リンクしました（text 20,344 B、data 128 B、bss 4,776 B）。WebAssembly で ACK 解析 8 件、イベント・登録・削除処理 15 件、UART のアイドル期間を挟む再受信、AS608 メモ帳の全 16 ページの書き込みチェックサムを確認しました。K210 スクリプトは構文を確認しました。 [access_events_test.c](../tests/access_events_test.c) · [uart_idle_test.c](../tests/uart_idle_test.c) · [as608_notepad_test.c](../tests/as608_notepad_test.c) · [as608_unlock_test.c](../tests/as608_unlock_test.c)

解錠画面では、キーを長押ししてもカード、顔認証の通知、AS608 の応答を引き続き確認します。2 秒の期限を過ぎてから有効な応答を読み出した場合は、その応答を破棄し、撮像から一度だけやり直します。有効な応答がない場合や再試行もタイムアウトした場合は、再起動まで指紋機能を停止します。GCC ビルドでは `printf` の出力を `__io_putchar` 経由で USART3 に送ります。

`.ioc` は基本RCC/NVICのみで、手書き72 MHz・周辺設定と一致しません。再生成は検証済みの復元手順ではなく、ビルド成功だけで実機UARTタイミングは確認できません。

授業 `7Project` を基に保守修正したため、現在は保存版とバイト一致しません。写真とモデルは保持し、異なる過去版の機能は混在させていません。
