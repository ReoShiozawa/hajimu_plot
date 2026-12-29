"""Exercise the real DataFrame plugin, without writing to its repository."""
import pathlib
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

root = pathlib.Path(__file__).resolve().parents[1]
runtime = pathlib.Path(sys.argv[1]).resolve()
frame = pathlib.Path(sys.argv[2]).resolve()
plot = root / "hajimu_plot.hjp"
ns = {"s": "http://www.w3.org/2000/svg"}

with tempfile.TemporaryDirectory() as tmp:
    d = pathlib.Path(tmp)
    program = d / "frame.jp"
    program.write_text(f'''取り込む "{frame.as_posix()}" として D
取り込む "{plot.as_posix()}" として G
変数 source = D["結果表"]([["地域","日","測定値"],[["東京",1,12],["大阪",2,19],["京都",5,16]],0])
変数 t = D["compute_column"](source,"補正値","測定値","+",3)
変数 filtered = D["名前抽出"](t,"補正値",">",15)
print(G["表グラフ"](filtered,"棒","地域",["補正値","測定値"],[["フォント","Hiragino Sans"],["文字サイズ",15]],"regions.svg"))
print(G["chart_frame"](t,"scatter","日","補正値",[["yrange",[10,25]]],"xy.svg"))
print(G["chart_frame"](t,"heatmap","地域",["測定値","補正値"],[],"heat.svg"))
print(G["chart_frame"](t,"boxplot","",["測定値","補正値"],[],"box.svg"))
print(G["chart_frame"](t,"line","日","測定値",[],"line.png"))
print(t[1][3])
print(len(source[0]))
変数 empty = D["filter_named"](t,"日",">",10)
G["chart_frame"](empty,"line","日","測定値",[],"xy.svg")
print(G["last_error"]() != "")
''', encoding="utf8")
    result = subprocess.run([runtime, program], cwd=d, capture_output=True, encoding="utf8", timeout=60)
    assert not result.returncode and result.stdout.splitlines()==["真"]*5+["15","3","真"], result
    bars = ET.parse(d/"regions.svg").getroot()
    assert bars.get("font-family")=="Hiragino Sans" and bars.get("font-size")=="15"
    texts = [t.text for t in bars.findall("s:text",ns)]
    assert "大阪" in texts and "京都" in texts and "東京" not in texts
    assert [t.text for t in bars.findall("s:rect/s:title",ns)]==["1: 22","2: 19","1: 19","2: 16"]
    dots = ET.parse(d/"xy.svg").findall("s:circle",ns)
    assert [float(p.get("cx")) for p in dots]==[95,285,855]
    assert [p.find("s:title",ns).text for p in dots]==["1: 15","2: 22","5: 19"]
    assert len(ET.parse(d/"heat.svg").findall("s:rect[@class='cell']",ns))==6
    assert len(ET.parse(d/"box.svg").findall("s:rect[@class='box']",ns))==2
    assert (d/"line.png").read_bytes().startswith(b"\x89PNG")
    assert not list(d.glob(".hjp-*"))
print("PASS DataFrame -> plot")
