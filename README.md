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
