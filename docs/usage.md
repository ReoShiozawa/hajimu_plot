# hajimu_plot の仕様と使用例

[READMEに戻る](../README.md)

棒/bar(配列,path)、折れ線/line(配列,path)、散布図/scatter(X,Y,path)、度数分布/histogram(配列,区間数,path)、複数系列/series([[系列名,配列],...],タイトル,path)。SVG形式。系列は6組、1系列10万点、区間数は256まで。同じパスに保存すると置換します。

0.3.1: 出力先を .png にするとPNG保存（920×460）。ImageMagickのMagickWandとSVG対応・フォントが必要です。軸付き散布図/scatter_axes(X,Y,表題,X軸名,Y軸名,保存先) はY軸の範囲をデータに合わせます。

Windows の PNG 保存には MSYS2 UCRT64 の imagemagick と librsvg をインストールしてください。

拡張子は .png / .PNG のどちらでも PNG です。軸の値が近いときは目盛りの桁数を自動調整します。同じ値だけの度数分布は、無意味な空の階級を作らず1本の棒で表示します。
