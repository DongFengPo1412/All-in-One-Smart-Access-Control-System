# Three-Mode Access Control Prototype — 導入と操作

[简体中文](setup.zh-CN.md) · [English](setup.en.md) · **日本語** · [概要](../README_JA.md)

<a id="hardware"></a>

## 実際の接続

| 部品 | ソース設定 |
| :--- | :--- |
| MCU | STM32F103C8T6、HSE×9／想定72 MHz。物理Flash64 KiB、リンクするコード36 KiB、RAM20 KiB。 |
| AS608 | USART1 PA9 TX／PA10 RX、57600 8N1。 |
| K210 | UART1 IO9 TX／IO10 RX→STM32 USART2 PA3 RX／PA2 TX、115200 8N1。 |
| デバッグ | USART3 PB10 TX／PB11 RX、115200、printf出力。 |
| RC522 | MISO PA5、RST PA6、SCK PA7、CS/SDA PB0、MOSI PB1、ソフトSPI。 |
| OLED | PB6 SCL／PB7 SDA、ソフトI2C式。 |
| サーボ | PB9 TIM4_CH4。 |
| 4キー | PB12–15、プルアップ、Low有効。 |
| K210登録 | IO16下降入力、QVGA RGB565、LCDとSD。 |

実物の電源・レベル・サーボ電流を確認します。定格電源や一点接地はコードから証明できません。旧図のUSART1/3逆転を接続根拠にしません。

<a id="structure"></a>

## 構成とツール

```text
.
├── STM32_Project/   # CubeIDE、Core、HAL/CMSIS、リンク、ioc
├── K210_Project/    # boot.py、3つの.smodel、機器制約
├── Face_recognitio_images/   # 過去の画像
├── Instructions.pdf
└── docs/           # ガイドと写真
```

STM32はCubeIDE・ARMツール・書込み機器、K210は旧MaixPy KPU API互換ファームウェアが必要です。PCのpipで代替しません。[モデル注意](../K210_Project/redme.md)は個別機器コードに対応する暗号モデルを要求します。

<a id="deployment"></a>

## 別々の導入

1. `STM32_Project/.project`の工程を取り込み、手書きファイルを保ち、iocから上書き生成しません。
2. HSE・周辺・printf・USART1・UIDページとmapを確認します。ARM GCC全体リンクは検証済みですが、CubeIDE再生成や実機書込みの成功を保証しません。
3. 実際の書込み機器でSTM32をビルド・導入します。環境を問わない成功保証付き1コマンドはありません。
4. K210機器コード対応モデルをSDルートの`FaceDetection.smodel`、`FaceLandmarkDetection.smodel`、`FeatureExtraction.smodel`へ置きます。
5. `/sd/data.txt`を用意します。初回は空でもよいですが、コードは読込で開き自動作成しません。`boot.py`とLCD・カメラ・IO9/10/16を確認します。
6. 両機器・UARTを個別確認し、サーボ模擬機構へ接続します。真偽イベントを安全な認証通信とは扱いません。

本機の`K210_Project/data.txt`はGit対象外です。顔テンプレートや個人情報をコミットしません。

<a id="operation"></a>

## 操作と過去の写真

解錠画面で Key1 を押すとメニューが開きます。Key1 で項目を切り替え、Key2 で選択します。カード・指紋の登録画面では Key1 でスロット 0～3 を選び、再度 Key2 で上書きを許可してから、表示に従ってカードまたは指をかざします。スロット変更時には再確認が必要です。Key3 でメニュー、Key4 でホームへ戻ると選択は解除されます。指紋保存の応答が無効な場合は、スロットを確認してから再度確定してください。顔登録は画面内に 1 人だけいる状態で K210 基板のキーを押します。保存エラー時は SD 上のファイルを確認して再起動してください。STM32 からの遠隔登録・削除には対応していません。

| 過去カード | 過去指紋 | 過去顔 |
| :---: | :---: | :---: |
| ![カード](images/demo_live_rfid_card_test.jpg) | ![指紋](images/demo_live_fingerprint_test.jpg) | ![顔](images/demo_live_k210_face_test.jpg) |

授業試作の写真で、今回の試験・安全認証ではありません。[説明PDF](../Instructions.pdf)は補助資料で、接続・引数の相違はソースを優先します。

<a id="checks"></a>

## 検査と切り分け

STM32 ファームウェアを ARM GCC 13.3（`-Os`）でコンパイルし、リンクしました（text 20,256 B、data 112 B、bss 4,800 B）。WebAssembly で RFID スロットの有効性と読み戻しエラー、ACK 解析 8 件、イベント・登録・削除処理 18 件、UART のアイドル期間を挟む再受信、AS608 メモ帳の全 16 ページの書き込みチェックサムを確認しました。K210 スクリプトは構文チェックと、登録・SD 入出力に関するホストテスト 5 件に合格しました。

指紋登録時は指を置くまで待機します。保存前に応答がタイムアウトすると、`AS608 TIMEOUT` を表示して登録を中止し、再起動まで指紋機能を停止します。テンプレートの保存・削除・登録件数の取得でタイムアウトした場合も、遅れて届いた応答を次の操作の結果と取り違えないよう、再起動まで指紋機能を停止します。カード認証と顔認証は引き続き利用できます。

解錠画面では、キーを長押ししてもカード、顔認証の通知、AS608 の応答を引き続き確認します。2 秒の期限を過ぎてから有効な応答を読み出した場合は、その応答を破棄し、撮像から一度だけやり直します。有効な応答がない場合や再試行もタイムアウトした場合は、再起動まで指紋機能を停止します。GCC ビルドでは `printf` の出力を `__io_putchar` 経由で USART3 に送ります。

| 現象 | 確認 |
| :--- | :--- |
| loadingから進まない | AS608電源、USART1、握手を確認。最大5回後に指紋をオフラインとし、カード・顔を維持します。 |
| K210起動失敗 | 機器コード・モデル、Maix、SD/data.txt、カメラ/LCD。 |
| 顔認識後に動作しない | ASCII `1`、115200 bps、TX/RX の交差配線、解錠画面と 1 秒の有効期限を確認します。 |
| 登録消失・異常 | 別々の保存先、Flash map、SD書込、モジュール応答。 |
| サーボ角度差 | CCR50/175、実クロック、機構・電源。0°/90°を仮定しません。 |
| 再生成後に周辺が消える | iocは現ソースを表さないため保存版から構成を照合します。 |
