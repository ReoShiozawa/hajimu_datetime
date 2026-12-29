# hajimu_datetime

## 公式パッケージの導入

v0.1.1 の対象は macOS arm64、Linux x64（Ubuntu 24.04）、Windows x64（MSYS2 UCRT64）です。はじむ v1.6.0 を使用します。
新しいプロジェクトでは最初に `nihongo pkg init` を実行します。

```sh
brew install icu4c@78
nihongo pkg add hajimu_datetime
```

はじむからは `取り込む "hajimu_datetime" として P` で使用できます。
以下のビルド手順はソースから開発する場合のものです。

Unix時刻（整数ミリ秒）を共通値にして、同じ瞬間を異なるタイムゾーンで扱います。

```jp
取り込む "hajimu_datetime" として P
変数 t = P["ISO解析"]("2024-03-09T12:00:00-05:00")
表示(P["書式"](t, "yyyy年M月d日(E) HH:mm", "Asia/Tokyo"))
表示(P["iso"](P["加算"](t, 1, "日", "America/New_York"), "America/New_York"))
```

## ビルド依存

- macOS: Homebrew の ICU4C。別の配置なら `make ICU_PREFIX=/path/to/icu`。
- Ubuntu 24.04: `g++ make libicu-dev`。実行時は `libicu74`。
- MSYS2 UCRT64: `make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-icu`。配布時は対応する ICU DLL（icuin、icuuc、icudt）と依存DLLを実行環境の検索パスに置きます。ICUは動的リンクで、ビルド時と同じメジャー版が必要です。
- Python 3 はテスト専用。Windows は `mingw-w64-ucrt-x86_64-python` を使用し、例：`make test HAJIMU=C:/path/hajimu.exe PYTHON=/ucrt64/bin/python3.exe`。

```sh
make
../../../jp/nihongo examples/quickstart.jp
make test HAJIMU=../../../jp/nihongo
```

引数は位置指定。失敗は原則 `null`。直後に `P["エラー"]()` / `last_error()` で理由、`エラー情報()` / `error_info()` で詳細配列を取得できます。次の通常API呼び出しでリセットします。

## API

|日本語 / English|引数と結果|
|---|---|
|現在 / now|() → 現在のミリ秒|
|解析 / parse|(文字列, 書式, 地域) → ミリ秒。欠落・重複時刻は失敗|
|重複解析 / parse_fold|(文字列, 書式, 地域, 方針) → 重複時に earlier / later / reject を選択。欠落は常に失敗|
|書式 / format|(ミリ秒, 書式, 地域) → 文字列|
|ISO解析 / parse_iso|(文字列) → ミリ秒。例 2024-02-29T15:00:00.123Z|
|ISO表記 / iso|(ミリ秒, 地域) → 小数3桁、Z または ±HH:mm 付き|
|分解 / parts|(ミリ秒, 地域) → [年,月,日,時,分,秒,ミリ秒,曜日(月=1),年内通算日(1始まり)]|
|日範囲 / day_bounds|(ミリ秒, 地域) → 指定した瞬間を含む現地日の [開始ミリ秒, 終了ミリ秒)。終了は含みません|
|加算 / add|(ミリ秒, 整数, 単位, 地域) → ミリ秒。負数で減算|
|差分 / diff|(終了, 開始) → 経過ミリ秒（符号付き）|
|時差秒 / offset_seconds|(ミリ秒, 地域) → 夏時間込みのUTCとの差（東が正）|
|夏時間 / is_dst|(ミリ秒, 地域) → 真偽|
|次の遷移 / next_transition|(ミリ秒, 地域) → 指定時刻より後の最初の遷移。なしは null かつエラーなし|
|時間帯一覧 / zones|() → ICU登録ID配列。UTC、Asia/Tokyo など|

## 規則

- 日別集計では `範囲 = P["日範囲"](t, "America/New_York")` とし、開始以上・終了未満を抽出します。深夜が欠落すると次の有効時刻、重複すると早い方を採用します。DSTで23時間や25時間の日もあります。両端をUTCの対応範囲で表せない場合は失敗します。
- 解析文字列は1〜4096バイト、地域IDは1〜256バイト。日時フィールドのないリテラルだけの書式は出力専用です。

- ICU の日本語ロケール、先発グレゴリオ暦。UTC・現地の暦表現は西暦1～9999年。タイムゾーンの歴史・将来の規則は実行環境の ICU データに依存します。
- 解析は書式に戻して一致する入力のみ。年は yyyy を推奨。月 M、日 d、曜日 E、午前午後 a、時 H/h、分 m、秒 s、小数 SSS。省略欄は UTC 1970-01-01 00:00:00.000 を基準に補完。英字リテラルは単引用符で囲みます。書式は最大256バイト。出力では XXX（時差）や z（地域名）も使用可能。
- ISO入力は yyyy-MM-dd'T'HH:mm:ss に任意の小数1～3桁と必須の Z または ±HH:mm。うるう秒、秒単位の歴史的時差のISO表記は非対応。
- 年/year、月/month、週/week、日/day は現地の時計を維持し、月末を補正。加算先が欠落・重複なら失敗。時/hour、分/minute、秒/second、ミリ秒/ms は経過時間。春のNYでは翌日同時刻まで23時間になることがあります。加算量は絶対値2147483647以内、暦単位は400万以内。
