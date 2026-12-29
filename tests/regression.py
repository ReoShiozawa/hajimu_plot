"""はじむ v1.5.2 の公開 API を一時ディレクトリでテストする。"""
import pathlib
import subprocess
import sys
import textwrap
import tempfile
ROOT = pathlib.Path(__file__).resolve().parents[1]
RUNTIME = pathlib.Path(sys.argv[1]).resolve()
PLUGIN = pathlib.Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else ROOT / "hajimu_plot.hjp"


def run(cwd, source, expected, *, env=None):
    program = cwd / "regression.jp"
    program.write_text(f'取り込む "{PLUGIN.as_posix()}" として P\n' + textwrap.dedent(source), encoding="utf-8")
    r = subprocess.run([RUNTIME, program], cwd=cwd, env=env,
                       capture_output=True, encoding="utf-8", timeout=60)
    assert not r.returncode and r.stdout.splitlines() == expected, (r.stdout, r.stderr, expected)


with tempfile.TemporaryDirectory() as tmp:
    d = pathlib.Path(tmp)
    import xml.etree.ElementTree as ET
    run(d, """
    print(P["scatter_axes"]([1000000,1000001],[2000000,2000001],"軸","x","y","axes.svg"))
    print(P["histogram"]([7,7,7],4,"constant.svg"))
    print(P["line"]([2,3],"line.PNG"))
    """, ["真"] * 3)
    ns = {"s": "http://www.w3.org/2000/svg"}
    axis = ET.parse(d / "axes.svg").getroot()
    all_text = axis.findall("s:text", ns)
    for key, value, first, last in [("y","426",1000000,1000001), ("x","88",2000000,2000001)]:
        ticks = [float(t.text) for t in all_text if t.get(key)==value]
        assert len(ticks)==6 and len(set(ticks))==6 and {first,last} <= set(ticks), ticks
    hist = ET.parse(d / "constant.svg").getroot()
    bars = [b for b in hist.findall("s:rect", ns) if b.find("s:title",ns) is not None]
    assert len(bars)==1 and bars[0].find("s:title",ns).text=="7: 3", bars
    assert (d / "line.PNG").read_bytes().startswith(bytes.fromhex("89504e470d0a1a0a"))
    run(d, """
    変数 data = [["A&B",[2,-3]],["B",[3,-1]]]
    print(P["グラフ"]("積み上げ",data,[["項目",["春","夏"]],["配色",["#112233","#ee3300"]]],"stack.svg"))
    print(P["chart"]("bar",data,[],"group.svg"))
    print(P["chart"]("line",[["C",[1,2,3]]],[["x",[0,1,10]],["stroke",4],["radius",0]],"xy.svg"))
    print(P["chart"]("scatter",data,[["width",800],["高さ",400]],"out.png"))
    """, ["真"]*4)
    def rectangles(name):
        return ET.parse(d / name).getroot().findall("s:rect", ns)[1:]

    a,b,c,e = rectangles("stack.svg")
    assert a.get("fill")=="#112233" and a.get("x")==c.get("x")
    assert abs(float(c.get("y"))+float(c.get("height"))-float(a.get("y")))<.001
    assert abs(float(b.get("y"))+float(b.get("height"))-float(e.get("y")))<.001
    assert "春" in (d/"stack.svg").read_text(encoding="utf8")
    a,b,c,e = rectangles("group.svg")
    assert float(a.get("x"))+float(a.get("width"))==float(c.get("x"))
    xy = ET.parse(d/"xy.svg").getroot()
    line = xy.find("s:polyline",ns)
    assert line.get("stroke-width")=="4" and xy.find("s:circle",ns) is None
    assert [float(p.split(",")[0]) for p in line.get("points").split()]==[95,171,855]
    import struct
    assert struct.unpack(">II",(d/"out.png").read_bytes()[16:24])==(800,400)
    import shutil
    if sys.platform=="darwin" and shutil.which("magick"):
        run(d, 'print(P["chart"]("bar",[["東京",[1,2]]],[],"jp.png"))', ["真"])
        pixels = subprocess.check_output(["magick",str(d/"jp.png"),"-crop","65x24+90+36",
                                          "-depth","8","rgb:-"])
        assert sum(g-r>20 for r,g in zip(pixels[::3],pixels[1::3]))>10, "missing Japanese legend"
    before = (d/"stack.svg").read_bytes()
    for opt in ['["colors",["url(x)"]]','["labels",["x"]]','["width",9999]','["x",[1,2]]','["bad",1]']:
        run(d, f'P["chart"]("bar",[["A",[1,2]]],[{opt}],"stack.svg")\nprint(P["last_error"]() != "")', ["真"])
        assert (d/"stack.svg").read_bytes()==before
    opts = '[["x",[1,10,100]],["横尺度","対数"],["yscale","log"],["横範囲",[1,100]],["yrange",[1,1000]],["誤差",[[1,2,3]]]]'
    run(d, f"""
    print(P["グラフ"]("折れ線",[["A",[2,10,100]]],{opts},"log.svg"))
    print(P["chart"]("line",[["A",[2,10,100]]],{opts},"log.png"))
    print(P["chart"]("boxplot",[["a",[1,2,3,4,100]],["b",[4]]],[],"box.svg"))
    print(P["グラフ"]("ヒートマップ",[["A",[1,2]],["B",[3,4]]],[],"heat.svg"))
    """, ["真"]*4)
    log = ET.parse(d/"log.svg")
    dots = log.findall("s:circle",ns)
    assert [float(dot.get("cx")) for dot in dots] == [95,475,855]
    assert abs(float(dots[1].get("cy"))-306.6667)<.001
    assert len(log.findall("s:path[@class='error']",ns))==3
    box = ET.parse(d/"box.svg")
    assert box.find("s:rect[@class='box']/s:title",ns).text=="1 / 2 / 3 / 4 / 4"
    assert box.find("s:circle[@class='outlier']/s:title",ns).text=="100"
    cells = ET.parse(d/"heat.svg").findall("s:rect[@class='cell']",ns)
    assert len(cells)==len({c.get("fill") for c in cells})==4
    if shutil.which("magick"):
        pixels = subprocess.check_output(["magick",str(d/"log.png"),"-depth","8","rgb:-"])
        def pixel(x,y):
            offset = (y*920+x)*3
            return pixels[offset:offset+3]
        assert pixel(475,307)[1] > pixel(475,307)[0]+50
        assert min(pixel(475,y)[0] for y in range(297,303))<150
        assert min(pixel(665,y)[0] for y in range(257,264))<100
    for kind, options in [
        ("line",'["yrange",[2,3]]'),("line",'["xrange",[2,1]]'),
        ("line",'["x",[0,1]],["xscale","log"]'),("bar",'["yscale","log"]'),
        ("line",'["errors",[[1,0]]],["yscale","log"]'),("line",'["errors",[[-1,0]]]'),
        ("line",'["errors",[[0]]]'),("heatmap",'["colors",["#112233"]]'),
        ("boxplot",'["errors",[[1,2]]]')]:
        run(d, f'P["chart"]("{kind}",[["A",[1,2]]],[{options}],"stack.svg")\nprint(P["エラー"]() != "")', ["真"])
        assert (d/"stack.svg").read_bytes()==before
    run(d, """
    print(P["chart"]("line",[["A",[1,2]]],[["font","Example Sans"],["font_size",11]],"font.svg"))
    print(P["chart_frame"]([["x","y"],["A&B",1],["C",2]],"line","x","y",[],"frame.svg"))
    """, ["真","真"])
    font = ET.parse(d/"font.svg").getroot()
    assert font.get("font-family")=="Example Sans" and font.get("font-size")=="11"
    assert "A&amp;B" in (d/"frame.svg").read_text(encoding="utf8")
    if sys.platform=="darwin" and shutil.which("magick"):
        run(d, """
        print(P["chart"]("bar",[["A",[1]]],[["font","Arial"],["title","WWWiii"]],"sans.png"))
        print(P["chart"]("bar",[["A",[1]]],[["font","Courier"],["title","WWWiii"]],"mono.png"))
        print(P["表グラフ"]([["地域","値"],["大阪",1]],"棒","地域","値",[["フォント","Hiragino Sans"],["表題","日本語"]],"named.png"))
        """, ["真"]*3)
        def title_pixels(name):
            return subprocess.check_output(["magick",str(d/name),"-crop","240x35+340+0","-depth","8","gray:-"])
        assert title_pixels("sans.png")!=title_pixels("mono.png")
        assert all(title_pixels(f).count(255)<8350 for f in ("sans.png","mono.png","named.png"))
    valid = '[["x","y"],[1,2]]'
    for table, x, y, options in [
        ('[["x","x"],[1,2]]','x','"x"',''), ('[["","y"],[1,2]]','','"y"',''),
        ('[["x","y"],[1]]','x','"y"',''), ('[["x","y"],[1,"2"]]','x','"y"',''),
        ('[["x","y"],[1,2],["A",3]]','x','"y"',''), (valid,'bad','"y"',''),
        (valid,'x','"bad"',''), (valid,'x','["y","y"]',''), (valid,'x','"y"','["x",[1]]'),
        (valid,'x','"y"','["font","bad\'name"]'),
        (valid,'x','"y"','["font","../test.ttf"]'),(valid,'x','"y"','["font_size",100]')]:
        run(d,f'P["chart_frame"]({table},"line","{x}",{y},[{options}],"stack.svg")\nprint(P["last_error"]() != "")',["真"])
        assert (d/"stack.svg").read_bytes()==before
    png_before = (d/"out.png").read_bytes()
    run(d,'P["chart"]("line",[["a",[1]]],[["font","MissingFont999XYZ"]],"out.png")\nprint(P["エラー"]() != "")',["真"])
    assert (d/"out.png").read_bytes()==png_before
    assert not list(d.glob(".hjp-*"))
print("PASS public API regressions")
