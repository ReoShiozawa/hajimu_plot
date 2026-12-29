# hajimu_plot の仕様と使用例

`エラー情報 / error_info()` はエラーがなければ `[]`、あれば
`["hajimu_plot", 種別, コード, 説明]` を返します。種別は "operation"、個別コードのない場合は空文字列です。
通常のAPIを次に呼び出す前に取得してください。`last_error()` と同様、照会だけではエラーは消えません。

[READMEに戻る](../README.md)

棒/bar(配列,path)、折れ線/line(配列,path)、散布図/scatter(X,Y,path)、度数分布/histogram(配列,区間数,path)、複数系列/series([[系列名,配列],...],タイトル,path)。SVG形式。系列は6組、1系列10万点、区間数は256まで。同じパスに保存すると置換します。

0.3.1: 出力先を .png にするとPNG保存（920×460）。ImageMagickのMagickWandとSVG対応・フォントが必要です。軸付き散布図/scatter_axes(X,Y,表題,X軸名,Y軸名,保存先) はY軸の範囲をデータに合わせます。

Windows の PNG 保存には MSYS2 UCRT64 の imagemagick と librsvg をインストールしてください。

拡張子は .png / .PNG のどちらでも PNG です。軸の値が近いときは目盛りの桁数を自動調整します。同じ値だけの度数分布は、無意味な空の階級を作らず1本の棒で表示します。

## chart

v0.4.0: `グラフ / chart(kind, series, options, path)`.
同じ長さの数値配列を1〜6系列指定します。各系列は1〜100000点。設定なしは `[]`。
Use 1–6 named series of equal length, 1–100000 finite numbers each. Use an empty options array for defaults.

```jp
取り込む "./hajimu_plot.hjp" として G
変数 data = [["東",[2,-1,4]],["西",[3,-2,1]]]
表示(G["グラフ"]("積み上げ",data,[["表題","月別"],["項目",["1月","2月","3月"]]],"months.png"))
print(G["chart"]("line",data,[["x",[0,1,5]],["xlabel","Day"],["colors",["#206788","#AB4521"]]],"trend.svg"))
```

| 種類 / Kind | 描画 / Rendering |
|---|---|
| 棒 / bar | 集合棒 / grouped bars |
| 積み上げ / stacked | 正負別 / separate positive and negative stacks |
| 折れ線 / line | 入力順 / connected in input order |
| 散布図 / scatter | 点のみ / points only |

| 設定 / Option | 値 / Value |
|---|---|
| 表題 / title, 横軸 / xlabel, 縦軸 / ylabel | 文字列 / text |
| 幅 / width, 高さ / height | 整数 / integer px 640–4096, 360–4096 (default 920 × 460) |
| 配色 / colors | 系列順の色配列 / one #RRGGBB per series |
| 項目 / labels | 点数分の文字列、最大8目盛り / one string per point, up to eight ticks; not for scatter |
| 横座標 / x | 折れ線・散布図共通X配列、項目と併用不可 / shared numeric X per point for line or scatter, excludes labels |
| 線幅 / stroke | 折れ線 / line 1–12 px |
| 半径 / radius | 点 / markers 0–12 px; scatter requires 1–12 |

折れ線は301点以上で点を省略、単点は常に表示。長いラベルは短縮してください。
Line markers are omitted above 300 points; a single point stays visible. Shorten long labels to avoid overlap.
PNGはImageMagickのSVG対応と日本語フォントが必要。PNG needs ImageMagick SVG support and Japanese fonts (Hiragino Sans W4, Meiryo or Ubuntu fonts-noto-cjk). Other extensions produce SVG.
成功は真、失敗は無で元ファイルを保持。Returns true or null; check `last_error()` immediately. Failures preserve the destination.

検証 / Test: `make test HAJIMU=/path/to/nihongo` (macOS + magick: includes Japanese legend pixels).

### 研究向け可視化 / Research charts

```jp
取り込む "./hajimu_plot.hjp" として G
変数 opts = [["x",[1,10,100]],["横尺度","対数"],["縦尺度","対数"],["縦範囲",[1,1000]],["誤差",[[1,3,8]]]]
表示(G["グラフ"]("折れ線",[["平均",[3,10,100]]],opts,"log.png"))
print(G["chart"]("heatmap",[["A",[1,2]],["B",[3,4]]],[["labels",["May","June"]]],"heat.svg"))
print(G["chart"]("boxplot",[["A",[1,2,3,4,100]],["B",[2,3,4]]],[],"box.svg"))
```

- 横範囲 / `xrange`, 縦範囲 / `yrange`: `[min,max]`。昇順で誤差端を含む全データを収めます。棒・積み上げは0と累積値も必要。範囲外は切り捨てず失敗します。Strict increasing bounds must contain all values, error endpoints, and for bars zero and stack totals. No silent clipping.
- 横尺度 / `xscale`, 縦尺度 / `yscale`: 線形 / `linear` (default), 対数 / `log` (base 10). 横の範囲・対数は折れ線・散布図の数値軸のみ。横座標省略時は1始まり。縦の対数は折れ線・散布図・箱ひげ図のみ。Numeric X ranges/log scales require line or scatter without category labels (default X: 1…N). Log Y also supports boxplots. Log inputs, bounds and error endpoints must be strictly positive / 対数は全て正値のみ。
- 誤差 / `errors`: 集合棒・折れ線・散布図で各系列・各点に非負の誤差幅を指定。標準偏差等は呼び出し側で計算。One array per series, one nonnegative absolute Y delta per point. Draws value ± delta in original units before scaling; does not infer SD or confidence intervals.
- ヒートマップ / `heatmap`: 1〜256行×1〜256列、各系列が1行。全体の最小・最大で色を線形補間、定数は中間色。Named equal-length rows, optional column labels, automatic global color key. Constant data use the midpoint. No custom colors or numeric axis ranges. Dense layouts thin labels and hide cell numbers.
- 箱ひげ図 / `boxplot`: 1〜6群、群ごとに標本数が異なっても可。昇順の0始まり位置 (n−1)p を線形補間。ひげは四分位範囲の1.5倍以内の最遠観測値、外れ値は個別表示。Unequal sample sizes allowed. Quartiles use linear interpolation at (n−1)p in sorted data (type 7), on the original scale. Whiskers end at the outermost samples within [Q1−1.5 IQR, Q3+1.5 IQR]; outliers are dots. Series names label boxes.

SVG は点のツールチップを保持。PNG は静止画。SVG retains tooltips; PNG omits them. With ImageMagick CLI installed, tests also sample rendered line, marker and error bar pixels.

## chart_frame

`表グラフ / chart_frame(table, kind, xName, yNames, options, path)`

DataFrame の見出し付き表を直接渡します。先頭行は空でない一意の列名、以降は同じ幅のデータ行。列名は完全一致。元表は変更しません。
Pass the header-first table returned by DataFrame, not raw query_info. Headers must be unique nonempty strings. Rows must match the header width. Names are exact, case-sensitive; row order and the source are preserved. The plot plugin itself has no DataFrame binary dependency.

```jp
取り込む "../dataframe/hajimu_dataframe.hjp" として D
取り込む "./hajimu_plot.hjp" として G
変数 t = D["結果表"]([["月","日","売上"],[["1月",1,12],["2月",32,19]],0])
変数 f = D["compute_column"](t,"税込","売上","*",1.1)
表示(G["表グラフ"](f,"棒","月",["売上","税込"],[["文字サイズ",14]],"sales.svg"))
print(G["chart_frame"](f,"scatter","日","売上",[["font","Arial"]],"points.svg"))
```

- Y: 列名1つまたは重複のない列名配列。指定順で系列を作ります。One name or an ordered array of distinct names; selected Y values must be finite numbers. CSV strings require numeric conversion with DataFrame first. Missing values are not silently dropped.
- X: 数値は折れ線・散布図で実座標、棒・積み上げ・ヒートマップでは項目名。文字列は項目名で、散布図は不可。空文字なら行番号 (1開始)。Numeric X gives true coordinates for line/scatter, categories otherwise. String X gives categories, not valid for scatter. Use `""` for row numbers or for boxplots (required). Do not mix X types.
- 箱ひげ図はY列ごとに1箱。ヒートマップはY列ごとに1行、表の各データ行が横方向の1項目。One box per Y column. Heatmap rows are selected Y columns, cells run in input row order. Same limits as chart: 1–6 series and 1–100000 records, or up to 256 × 256 for heatmaps.
- `x` / `labels` は列指定と競合するため不可。Other chart options (including ranges, errors and colors) apply normally. Empty frames, unknown names and invalid options return null and preserve the output. 失敗時は直後に `エラー / last_error` を確認してください。

### フォント / Fonts

`chart` と `chart_frame` 共通 / Shared by both APIs:

- `["フォント","Hiragino Sans"]` / `["font","Arial"]`: ファミリー名、最大128 UTF-8バイト。パス不可。Use a family name, not a file path. ASCII characters are limited to letters, digits, spaces, underscores and hyphens; non-ASCII names are allowed.
- `["文字サイズ",14]` / `["font_size",14]`: 整数9〜16px、標準13px、表題は+7px。Integer 9–16 px, default 13, title adds 7 px.
- SVG は font-family を記録し、表示環境が代替フォントを選択できます。PNG はローカルの ImageMagick 登録名を検索し、見つからなければ失敗。SVG viewers may substitute fonts. For PNG, inspect `magick -list font`; spaces become hyphens, then exact, -Regular and -W4 names are tried. Use a font covering all labels; fonts are not embedded in SVG. Omit font to retain the platform default.

### 実表テスト / Integration

両プラグインをビルド済みの状態で plot 直下から実行。Run from plot with both plugins built. The example assumes sibling repositories and replaces regions.svg and daily.png.

```sh
make test-dataframe HAJIMU=/path/to/nihongo DATAFRAME=../dataframe/hajimu_dataframe.hjp
/path/to/nihongo examples/dataframe.jp
```
