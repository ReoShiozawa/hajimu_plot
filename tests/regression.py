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
print("PASS public API regressions")
