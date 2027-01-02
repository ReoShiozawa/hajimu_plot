# hajimu_plot

SVG and PNG charts for Hajimu · [v0.4.0](https://github.com/ReoShiozawa/hajimu_plot/releases/tag/v0.4.0) · [API](#api) · [技術資料](docs/usage.md) · [変更履歴](CHANGELOG.md)

数値配列を棒グラフ、折れ線、散布図、ヒストグラムにします。ブラウザで開けるSVGと、資料に貼り付けるPNGを選べます。

## 導入

[はじむ](https://github.com/ReoShiozawa/hajimu) v1.5.2 と最新の署名付き公式レジストリで確認しています。対象は macOS arm64、Ubuntu 24.04 x64、Windows x64 です。

```sh
# 新しいディレクトリでのみ初期化
hajimu pkg init
hajimu pkg add hajimu_plot
hajimu pkg audit
```

既存プロジェクトは初期化せず、更新時は `hajimu pkg update hajimu_plot` を実行します。名前が見つからない場合は[公式一覧の更新と実行環境の準備](https://github.com/ReoShiozawa/hajimu/blob/main/docs/PACKAGE_MANAGEMENT_V2.md)を確認してください。

| macOS | Ubuntu 24.04 | Windows・MSYS2 UCRT64 |
|---|---|---|
| `brew install imagemagick` | `apt install libmagickwand-dev fonts-dejavu-core` | `pacman -S --needed mingw-w64-ucrt-x86_64-imagemagick mingw-w64-ucrt-x86_64-librsvg` |

ソースビルド用の開発ファイルも含みます。WindowsではUCRT64のbinをPATHに含めてください。

## 最初のプログラム

growth.svg をブラウザで開きます。PNG生成にはSVGコーダーとフォントも必要です。出力先の拡張子で形式を選びます。

[examples/quickstart.jp](examples/quickstart.jp) をプロジェクト直下で `hajimu quickstart.jp` として実行します。

```jp
取り込む "hajimu_plot" として P
表示(P["軸付き散布図"]([1,2,3],[10,15,14],"Growth","Day","Height","growth.svg"))
```

出力例：

```text
真
```

## API

v0.4.0: [設定付きグラフ / Configurable charts](docs/usage.md#chart)

研究用 / Research: 軸範囲・対数軸・誤差棒・ヒートマップ・箱ひげ図 / axis limits, log scales, error bars, heatmaps and boxplots.

日本語名と英語名は同じ関数です。引数の順序も共通です。

| 日本語 | 英語と引数 |
|---|---|
| `棒` | `bar(values, path)` |
| `折れ線` | `line(values, path)` |
| `散布図` | `scatter(x, y, path)` |
| `度数分布` | `histogram(values, bins, path)` |
| `軸付き散布図` | `scatter_axes(x, y, title, xlabel, ylabel, path)` |
| `複数系列` | `series(series, title, path)` |
| `グラフ` | `chart(kind, series, options, path)` |
| [表グラフ](docs/usage.md#chart_frame) | `chart_frame(table, kind, xName, yNames, options, path)` |
| `エラー` | `last_error()` |

失敗時は次の操作の前に `P["エラー"]()` を確認してください。通常の戻り値が偽、空配列、0の場合と区別できます。制限とデータ形式は[技術資料](docs/usage.md)を参照してください。

## 開発とテスト

[DataFrame 連携例 / Named columns](examples/dataframe.jp): 表グラフは見出し付き表を直接描画します。Both chart APIs support `font` / フォント and `font_size` / 文字サイズ.

実プラグイン連携 / With a built DataFrame plugin: `make test-dataframe HAJIMU=/path/to/nihongo DATAFRAME=/path/to/hajimu_dataframe.hjp`.

C++17、make、Python 3を使います。リポジトリ直下で実行してください。 pkg-configも必要です。

```sh
make
python3 stress.py plot /path/to/nihongo
python3 tests/regression.py /path/to/nihongo
```

修正PRには、変更前に失敗して変更後に成功する最小の例を添えてください。[不具合報告](https://github.com/ReoShiozawa/hajimu_plot/issues/new)にはOS、はじむとパッケージの版、期待結果、実際の出力を記載し、認証情報や個人データは除いてください。

## ライセンス
[MIT License](LICENSE) © 2026 Reo Shiozawa。
[第三者の権利表示と再配布条件](THIRD_PARTY_NOTICES.txt)も参照してください。

### 欠損をつながず、追加分だけ描く

センサーや寸法測定の履歴には、数値と描画を分ける固定軸の系列 API があります。
```jp
取り込む "hajimu_plot" として 図
変数 線 = 図.計測系列を作成(["時間","秒",0,60],["変位","mm",-5,5])
図.計測系列に追加(線,0,[[0,0],[1,1.5],[2,null],[3,1]])
図.系列図を保存(線,0,4,"測定.svg")
図.系列を閉じる(線)
```

| API | 内容 |
|---|---|
| `series_create(xAxis,yAxis)` | 各軸は `[名, 単位, 最小, 最大]`。有限で昇順の固定線形軸なので、追加時に全体の座標が変わらない。自動単位換算はしない。 |
| `series_append(handle,次の行番号,行配列)` | [x,y] を追加し、新しい行数を返す。x は非減少で両軸の範囲内。y だけ null 可。古い末尾・不正値を含むバッチでは何も変わらない。 |
| `series_samples(handle,開始,件数)` | 描画座標に丸めていない元の数値・nullを読む。 |
| `series_summary(handle)` | [総数, 有効数, 欠損数, 最小y, 最大y, 合計y, x単位, y単位]。全欠損時は最小・最大・合計が null。合計は入力順の倍精度。 |
| `series_svg(handle,開始,件数)` / `series_save(handle,開始,件数,path)` | 同じ窓のSVG文字列、または .svg/.png 出力（既存保存と同じ上書き動作）。 |
| `series_layer(handle,開始,件数)` | 同じSVGに追加できる `<g>`。最初に `series_svg(handle,0,0)` を表示し、各バッチの層だけを順に1度ずつ足す。連続する有効点は前の層と接続、nullをまたぐ線は作らない。点には元の行番号・x・y属性を保持する。 |
| `series_close(handle)` | 保持した数値を解放。同時16系列、1系列10万行、1回4096行まで。 |

`tests/paged.py` は実際のはじむから作ったSVGの各座標・線・目盛・元データとPNGを独立に検証します。任意の視覚試験は `PLAYWRIGHT_CORE`（既存の playwright-core）と `CHROME_BIN` を指定して `node tests/paged-browser.cjs /path/to/nihongo`。分割描画と一括描画の画素が同じかをローカルの一時ブラウザで検査します。
