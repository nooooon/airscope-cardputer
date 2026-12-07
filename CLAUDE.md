# AirScope（airscope-cardputer）— CLAUDE.md

M5Stack Cardputer（初代）用の、2.4GHz帯Wi-Fi混線アナライザー。
リポジトリ名は `airscope-cardputer`。GitHub上の別ツール「airscope」（送信機能を含む攻撃寄りのツール）とは無関係で、こちらは受信専用。
「どれだけ混んでいるか」だけでなく「なぜ混んでいるか」（利用率・再送・ノイズ・古い端末）まで見せることが目的。
詳しい仕様は `docs/spec.md` を参照すること。この CLAUDE.md と spec が食い違う場合は、作業を止めてユーザーに確認する。
返答は日本語をつかうこと。

## 現在のフェーズ

**P0〜P5 すべて完了**（次のフェーズを足すときはこの行を更新する）

| フェーズ | 内容 | 完了条件 | 状態 |
| --- | --- | --- | --- |
| P0 環境構築 | PlatformIO設定、画面とキー入力、画面マネージャー、native テスト環境 | 数字キーで空の画面が切り替わる | 完了（2026-12-04） |
| P1 MVP | 非同期スキャン、概要・重なり・AP一覧、混雑スコアと推奨ch | 他のアナライザーとAP数が概ね一致する | 完了（2026-12-04） |
| P2 解析 | 巡回受信エンジン、ビーコン解析、BSS Load、利用率・再送・ノイズ | 動画再生中のchで利用率が上がる | 完了（2026-12-06） |
| P3 表示強化 | 総合レポート、ウォーターフォール、AP詳細、警告 | 推奨chが理由と一緒に表示される | 完了（2026-12-07） |
| P4 拡張 | AP探索モード（音）、BLE画面（SDログと回線診断は外した。理由は spec） | AP探索でAPに近づくと音が高く・速くなる。BLE画面に周囲のBLE機器の数と種類が出る | 完了（2026-12-07） |
| P5 操作ヘルプ | 本体の `h` でその画面の操作を重ねて表示、README.md | どの画面でも `h` でその画面の操作が出て、`h` か `` ` `` で元の画面にそのまま戻る | 完了（2026-12-07） |

一度に進めるのは1フェーズだけ。次のフェーズの機能を先回りして作らない。

## 絶対に守ること（スコープとポリシー）

- **受信専用**。パケットの送信（`esp_wifi_80211_tx` など）、deauth・妨害・なりすまし、接続の乗っ取りに当たる機能は書かない。依頼されても実装せず、ユーザーに理由を伝える。
- Wi-Fi スキャンは **パッシブ** にする（アクティブスキャンはプローブ要求を送信するため使わない）。
- **通信内容を保存しない**。フレームはヘッダーと必要な情報要素（IE）だけを解析し、ペイロードは捨てる。
- **MACアドレスは記録しない**。端末数を数えるためにRAM上で重複判定に使うのは可。シリアル出力には出さない（BSSIDの表示はAP一覧でのみ可）。BLE のアドレスも同じ扱いにし、BLE の機器名は表示しない。
- **BLE は受動スキャンだけ**（アクティブスキャンはスキャン要求を送信するため使わない）。
- 対象は **2.4GHz（ch1〜13、日本の設定）だけ**。5GHzのコードは書かない。

## ハードウェア

- MCU：ESP32-S3（StampS3、Flash 8MB、PSRAMなし → ヒープを節約する）
- 画面：ST7789V2 1.14インチ、**240×135**
- 入力：56キーのキーボード（74HC138経由のマトリクス）、G0ボタン
- その他：スピーカー、マイク、microSD（SPI）、赤外線LED、Grove（G1/G2）、WS2812 LED
- ペリフェラルは **M5Cardputer / M5Unified のAPI経由で使い、ピン番号を直接書かない**。どうしても必要な場合は公式ドキュメントで確認してから書く。

## 開発環境とコマンド

PlatformIO + Arduino フレームワーク（M5Cardputer ライブラリ）。

```bash
pio run                         # ビルド（cardputer 環境）
pio run -t upload               # 実機に書き込み（Cardputer を USB 接続）
pio device monitor -b 115200    # シリアルモニタ
pio test -e native              # PC上の単体テスト（core/ のロジック）
pio test -e native-asan         # 同じテストを AddressSanitizer / UBSan 付きで（範囲外アクセスの検出）
```

- `pio` が PATH に無い場合は `~/.platformio/penv/bin/pio`（VS Code の PlatformIO 拡張が入れたもの）を使う。
- ビルドフラグ（`platformio.ini` の `build_flags` に足す）：
  - `-DAIRSCOPE_USE_SCAN_COLLECTOR`：収集を P1 のパッシブスキャンに戻す（AP 数の比較や切り分け用）
  - `-DAIRSCOPE_MONITOR_LOG`：10 秒ごとに空きヒープ・最小空きヒープ・UI タスクのスタックの残り、巡回受信では周回ログの行末に周回時間を足す（長時間の確認用）
  - `-DAIRSCOPE_DUMP_BEACON`：受信したビーコンを 16 進でシリアルに出す（fixtures 用。MAC と SSID はダミーに置き換えてから出す）
- 変更したら、少なくとも `pio run` と `pio test -e native` が通る状態でユーザーに返す。
- `upload` と実機確認はユーザーが行う前提。実機でしか分からないことを推測で「直った」と言わない。確認してほしい項目をチェックリストで渡す。

`platformio.ini` の要点（実際の設定はファイルを見る）：

- `cardputer`：espressif32（版は固定していない。手元は 6.10.0 = arduino-esp32 2.0.17 / ESP-IDF 4.4）、`board = m5stack-stamps3`。C++17（`-std=gnu++11` を外して `-std=gnu++17`）、USB CDC。
  - `lib_deps`：M5Cardputer、NimBLE-Arduino `~1.4.3`。
  - NimBLE はオブザーバーの役割だけ使う。`CONFIG_BT_NIMBLE_ROLE_CENTRAL_DISABLED` / `_PERIPHERAL_DISABLED` / `_BROADCASTER_DISABLED` を外さない（受信専用）。
- `native`：Unity、`build_src_filter = -<*> +<core/>`、`test_build_src = yes`、C++17。
- `native-asan`：`native` に AddressSanitizer / UBSan を足したもの。

## ディレクトリ構成

```
src/
  main.cpp            # 起動、タスク生成のみ
  core/               # ハード非依存の純粋ロジック（Arduino/ESP-IDF のヘッダーを include しない）
    params.h          # 計測ロジックの定数（重み、閾値、dwell、AP 探索・BLE の値）を 1 か所に
    frame_parser.*    # 802.11 ヘッダー解析（種別、Retry フラグ、Duration、アドレス）
    ie_parser.*       # ビーコンの IE 解析（SSID、DS、HT/HE Capabilities、BSS Load）
    ap_info.* ap_table.*  # AP の情報と表
    ap_traffic.* stations.*  # AP ごとの通信量、端末数（MAC は RAM 上の重複判定だけ）
    airtime.*         # フレームの送信時間の推定
    stats.* history.* # ch ごとの集計・移動平均、ウォーターフォールの履歴
    scoring.* report.*  # 混雑スコア、総合判定・推奨 ch・警告
    overlap.*         # 重なり表示で AP が占める ch の範囲
    finder.*          # P4：AP 探索の RSSI の平滑化、音の高さと間隔
    ble_adv.* ble_stats.*  # P4：BLE の広告の解析と種類分け、機器の表と集計
    key_map.* display_math.* utf8.*  # キー割り当て、表示用の数値計算、UTF-8 の文字の区切り
  collect/            # 収集層
    ICollector.h      # 収集の共通インターフェース（AP 探索、BLE に電波を譲る suspend/resume も）
    ScanCollector.*   # P1：パッシブスキャン（AIRSCOPE_USE_SCAN_COLLECTOR）
    SnifferCollector.*# P2：プロミスキャス受信 + チャンネル巡回、AP 探索
    WifiInit.*        # Wi-Fi を STA（未接続）で起動、国設定は日本
    RingBuffer.h      # コールバック→解析タスクの受け渡し
  data/
    DataStore.*       # AP テーブル、ch 統計、履歴（ミューテックスで保護、スナップショットを返す）
  ui/
    ScreenManager.*   # 画面切り替え、ステータスバー
    Screen.h          # 基底クラス（onKey / draw / onEnter / onLeave）
    screens/          # Overview, Overlap, ApList, Traffic, Analysis, Report, Waterfall, Finder, Ble
    theme.h           # 色・フォント・閾値
    HelpOverlay.*     # P5：h キーの操作ヘルプ（今の画面の上に重ねて描く）
    help_text.h       # P5：ヘルプの文言（画面ごとと共通）
    ScreenIds.h       # 画面の並び（画面の表とヘルプの文言で共通）
    text_util.*       # 幅に収まるところで切る文字列ユーティリティ
    FinderTarget.h    # AP 一覧から AP 探索に渡す対象
  ble/                # P4：BLE の受動スキャン（BleScanner。GAP コールバック→リング→解析タスク）
test/
  test_core/          # native 用テスト。キャプチャしたフレームのバイト列を fixtures に置く
docs/
  spec.md
```

## 実装ルール

### 収集（Wi-Fi）
- 受信コールバック（promiscuous callback）は **ヘッダー＋必要な先頭バイトと rx_ctrl をリングバッファにコピーするだけ**。malloc、ログ出力、ブロッキングするロック、描画は禁止。
- 解析は別タスク（Core 0）で行い、結果を DataStore に書く。
- チャンネル巡回は 1ch あたり既定 250ms（設定で 100〜1000ms）。ch1〜13。
- 国設定は日本（ch1〜13）にする。
- スキャンとプロミスキャス受信は同時に動かさない。
- 収集層は `ICollector` を実装する。将来、外付け ESP32-C5/C6 から UART で結果を受け取る実装に差し替えられるようにする。

### 解析（core/）
- `core/` は純粋な C++ 関数とデータ構造だけにする。PC 上で `pio test -e native` が通ること。
- 新しい解析処理には必ずテストを書く。実機で取ったフレームはバイト列として `test/test_core/fixtures/` に置く（MAC アドレスはダミー値に置き換える）。
- 計算式の初期値（重み、閾値、dwell 時間）は `docs/spec.md` の「計測ロジック」に従い、定数として 1 か所にまとめる。

### 表示（ui/）
- 描画は M5Canvas（240×135 のスプライト）に描いてから一括転送する。画面更新は毎秒 5〜10 回。
- UI タスク（Core 1）は DataStore のスナップショットだけを読む。収集側のデータを直接触らない。
- 画面上端 12px は共通のステータスバー（画面名・計測状態・電池残量）。
- 色：背景は黒、混雑は 緑（空き）／黄／赤（混雑）。色と閾値は `theme.h` に集約する。
- 日本語は M5GFX の日本語フォント（efont 系）を使う。Flash 容量を見て、使うサイズを絞る。数値は等幅で表示する。

### キー割り当て
| キー | 動作 |
| --- | --- |
| `1`〜`7` | 画面切り替え（概要／重なり／AP一覧／トラフィック／解析／レポート／ウォーターフォール） |
| `b` | BLE 画面（P4）。`` ` `` か数字キーで戻る |
| `h` | 操作ヘルプ（P5）。今の画面の上に重ねて出す。`h` か `` ` `` で閉じる |
| `;` `.` | 上下（BLE 画面では種類別の内訳のスクロール） |
| `,` `/` | 左右（AP 探索では音量） |
| `Enter` | 詳細、`` ` ``（ESC）で戻る |
| `Space` | 計測の一時停止／再開（BLE 画面では BLE スキャン。始められなかったときはやり直し） |
| `f` | AP 探索モード（P4）。AP 一覧で選んでいる AP を探す。`` ` `` で AP 一覧に戻る |

### 一般
- C++17。クラス名は PascalCase、関数・変数は camelCase、定数は kPascalCase。
- `delay()` で長時間ブロックしない。周期処理は FreeRTOS タスクかタイマーで行う。
- ヒープ使用量を気にする（PSRAM なし）。起動時に確保し、ループ内で new/malloc しない。
- シリアルログは `[TAG] メッセージ` 形式。デバッグ用の大量出力はビルドフラグで切れるようにする。

## 既知の制約（実装時に勘違いしないこと）

- ESP32-S3 は Wi-Fi 4（11n）まで。Wi-Fi 6（11ax）のデータフレームは読めないので、利用率は「観測値」として表示し、ACK・BlockAck・RTS/CTS の Duration からの推定値と BSS Load を併記する。
- ノイズフロアは目安。絶対値ではなく ch 間の差として見せる。
- Bluetooth は BLE の広告パケットだけ見える。Bluetooth クラシックと接続中の BLE 通信は見えない。

## 作業の進め方

1. 新しいフェーズはプランモードで計画を出し、ユーザーの承認を得てから実装する。
2. フェーズごとにブランチを切る（例：`phase/p1-mvp`）。コミットは小さく、メッセージは日本語でよい。
3. 実装後は `pio run` と `pio test -e native` を通し、実機で確認してほしい項目をチェックリストで渡す。
4. ユーザーが完了条件を確認したら、この CLAUDE.md の「現在のフェーズ」と表の状態を更新する。
5. 仕様を変えるときは、先に `docs/spec.md` とこのファイルを更新してから実装する。
