"""Independent point/segment, original-data, statistics and exported-raster checks."""
import json
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zlib

root=Path(__file__).resolve().parents[1];runtime=Path(sys.argv[1]).resolve()
rng=random.Random(20270102)
data=[[i/4,None if i%11 in (0,1) or i==89 else rng.randrange(-31,33)/4] for i in range(2053)]
data[2][1]=0
pages=[0,1,2,3,16,59,89,90,91,174,769,2020,len(data)]
ns={"s":"http://www.w3.org/2000/svg"}
def node_values(nodes):
    return [(n.tag.removeprefix("{"+ns["s"]+"}"),tuple(sorted(n.attrib.items()))) for n in nodes]
def number(v):return json.dumps(v,separators=(",",":"))
def png_size(raw):
    assert raw[:8]==b"\x89PNG\r\n\x1a\n"
    off=8;data=[];size=None
    while off<len(raw):
        n=struct.unpack(">I",raw[off:off+4])[0];kind=raw[off+4:off+8];chunk=raw[off+8:off+8+n];off+=n+12
        if kind==b"IHDR":size=struct.unpack(">II",chunk[:8])
        if kind==b"IDAT":data.append(chunk)
    assert len(zlib.decompress(b"".join(data)))>size[1]
    return size

with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    src=[f'取り込む "{(root/"hajimu_plot.hjp").as_posix()}" として P',
         'var p=P["series_create"](["距離 <元>","mm",0,600],["温度 & 高さ","°C",-8,8])']
    def check(expr):src.append("print("+expr+")")
    check('P["series_summary"](p)[3]==null')
    for lo,hi in zip(pages,pages[1:]):
        check(f'P["series_append"](p,{lo},{number(data[lo:hi])})=={hi}')
    for expr in ['P["series_append"](p,5,[])','P["series_append"](p,2053,[[514,8],[513,-8]])',
                 'P["series_append"](p,2053,[[519,0],[601,1]])','P["series_append"](p,2053,[[519,0],[520,9]])',
                 'P["series_append"](p,2053,[[519,"0"]])','P["series_samples"](p,2053,1)']:
        src.append(expr);check('P["last_error"]()!=""')
    for lo,hi in zip(pages,pages[1:]):
        check(f'json_encode(P["series_samples"](p,{lo},{hi-lo}))')
        # Geometry groups have no new coordinate system, generation or external resources.
        check(f'P["series_layer"](p,{lo},{hi-lo})')
    check('json_encode(P["series_summary"](p))');check('P["series_svg"](p,0,2053)')
    check('P["series_save"](p,0,2053,"range.svg")');check('P["series_save"](p,0,2053,"range.png")')
    check('P["series_close"](p)');src.append('P["series_layer"](p,0,1)');check('P["last_error"]()!=""')
    p=d/"test.jp";p.write_text("\n".join(src)+"\n",encoding="utf-8")
    run=subprocess.run([runtime,p],cwd=d,capture_output=True,encoding="utf-8",timeout=60)
    assert run.returncode==0 and not run.stderr,(run.returncode,run.stderr[-700:])
    lines=iter(run.stdout.splitlines())
    assert all(next(lines)=="真" for _ in range(1+len(pages)-1+6))
    children=[]
    for lo,hi in zip(pages,pages[1:]):
        assert json.loads(next(lines))==data[lo:hi]
        g=ET.fromstring(next(lines));assert (int(g.get("data-first")),int(g.get("data-end")))==(lo,hi)
        children+=node_values(g)
    ys=[y for _,y in data if y is not None]
    assert json.loads(next(lines))==[len(data),len(ys),len(data)-len(ys),min(ys),max(ys),sum(ys),"mm","°C"]
    svg=next(lines)
    assert svg==(d/"range.svg").read_text(encoding="utf-8")
    assert list(lines)==["真"]*4
    doc=ET.fromstring(svg);g=doc.find('s:g[@data-layer="samples"]',ns)
    assert children==node_values(g)
    assert doc.find("s:title",ns).text=="温度 & 高さ (°C) / 距離 <元> (mm)"
    pts=g.findall("s:circle",ns);edges=g.findall("s:line",ns)
    assert [int(n.get("data-row")) for n in pts]==[i for i,r in enumerate(data) if r[1] is not None]
    assert [int(n.get("data-to")) for n in edges]==[i for i in range(1,len(data)) if data[i-1][1] is not None and data[i][1] is not None]
    for pt in pts:
        i=int(pt.get('data-row'));x,y=data[i];assert (float(pt.get("data-x")),float(pt.get("data-y")))==(x,y)
        assert abs(float(pt.get("cx"))-(80+480*x/600))<1e-10 and abs(float(pt.get("cy"))-(272-220*(y+8)/16))<1e-10
    assert png_size((d/"range.png").read_bytes())==(640,348)
print(f"PASS 2053 original samples, {len(pts)} plotted, {len(edges)} connected segments, {len(pages)-1} layers identical to whole SVG, real PNG decode")
