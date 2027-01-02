"""実際のはじむから共有・世代・f64/f32分離を通し、独立のbinary32変換とも照合する。"""
import json,math,os
from pathlib import Path
import random,struct,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
plugin=Path(os.getenv("ENGINE_PLUGIN",root/"build/engine_core.hjp")).resolve()
runtime=Path(os.environ["HAJIMU"]).resolve()
def j(x):return json.dumps(x,ensure_ascii=False,separators=(',',':'))
rng=random.Random(112114)
pts=[[rng.randrange(-40000,40001)/128,rng.randrange(-40000,40001)/128,rng.randrange(-40000,40001)/128] for i in range(1024)]
flat=[i for p in pts for i in p]
matrix=[0,2,0,0,-3,0,0,0,0,0,4,0,1e9,-1e9,1e8,1]
origin=[1e9+1/7,-1e9+1/7,1e8+1/7]
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
display=[]
for x,y,z in pts:
    for a,absolute in enumerate([1e9-3*y,-1e9+2*x,1e8+4*z]):
        display.append(f32(absolute-origin[a]))
code=f'''import "{plugin}" as E
var src=E["精密点列作成"]({j(flat)})
var view_id=E["精密点列共有"](src)
var m={j(matrix)}
var o={j(origin)}
var img=E["表示点列取得"](view_id,1,0,1024,m,o,0.001)
print(json_encode(img))
print(json_encode(E["精密点列作成"](img)==null))
print(json_encode(E["精密点列更新"](src,1,0,img)==null))
print(json_encode(E["精密点列更新"](view_id,1,0,[0,0,0])==null))
print(json_encode(E["表示点列取得"](view_id,1,0,1024,m,[0,0,0],0.001)==null))
var original=E["精密点列取得"](view_id,1,17,1)
var expected_pt={j(pts[17])}
print(json_encode(original[0]==expected_pt[0] and original[1]==expected_pt[1] and original[2]==expected_pt[2]))
print(json_encode(E["精密点列更新"](src,1,17,[0.125,0.25,0.5])))
print(json_encode(E["精密点列差分"](view_id,1)))
print(json_encode(E["精密点列取得"](view_id,1,17,1)==null))
print(json_encode(E["精密点列取得"](view_id,2,17,1)))
print(json_encode(E["精密点列解放"](src)))
print(json_encode(E["精密点列取得"](view_id,2,17,1)))
print(json_encode(E["精密点列解放"](src)))
print(json_encode(E["精密点列解放"](view_id)))
print(json_encode(E["精密点列世代"](view_id)==null))
var old=E["精密点列作成"]([0,1,2])
var old_view=E["精密点列共有"](old)
E["ワールドクリア"]()
var fresh=E["精密点列作成"]([3,4,5])
print(json_encode(E["精密点列世代"](old)==null and E["精密点列世代"](old_view)==null and fresh>old_view))
print(json_encode(E["精密点列解放"](fresh)))
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'precision.jp';p.write_text(code,encoding='utf8')
    r=subprocess.run([runtime,p],capture_output=True,text=True,timeout=40)
    assert r.returncode==0,r.stderr[:1200]
    rows=[json.loads(line) for line in r.stdout.splitlines() if not line.startswith('['+'INFO')]
    assert len(rows)==17,(len(rows),r.stdout[-360:])
    # Older numeric-vector JSON writers round to ~6 significant digits. Compare bit patterns
    # using the interpreter's scalar equality against exact binary32 decimal constants instead.
    oracle=j(display)
    check=code.split('print(json_encode(img))')[0]+f'''
var ref={oracle}
var matches=0
for i in range(0,len(ref)):
    if img[i]==ref[i]:
        matches+=1
    end
end
print(matches)
'''
    p.write_text(check,encoding='utf8')
    actual=subprocess.run([runtime,p],capture_output=True,text=True,timeout=40)
    assert actual.returncode==0 and int(actual.stdout.strip())==3072,(actual.stdout[-120:],actual.stderr[:400])
    assert rows[1:]==[True,True,True,True,True,2,[2,0,17,1],True,[.125,.25,.5],True,[.125,.25,.5],False,True,True,True,True],rows[1:]
print("PASS 1,024 design points; 3,072 independently rounded f32 components, stale edits, read-only sharing, release and copied f64 readback")
