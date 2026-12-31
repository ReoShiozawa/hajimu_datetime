import pathlib
import subprocess
import sys
import tempfile

runtime=pathlib.Path(sys.argv[1]).resolve()
plugin=pathlib.Path(__file__).resolve().parents[1]/"hajimu_datetime.hjp"
with tempfile.TemporaryDirectory() as tmp:
    p=pathlib.Path(tmp)/"time.jp"
    p.write_text(f'''取り込む "{plugin}" として D
var first_tick = D["単調時間"]()
var previous_tick = first_tick
var ok = 真
var counter = 0
while counter < 20000:
    var current_tick = D["monotonic_ms"]()
    if current_tick < previous_tick:
        ok = 偽
    end
    previous_tick = current_tick
    counter+=1
end
print(ok)
print(previous_tick > first_tick)
print(D["now"]() > 1000000000000)
''',encoding="utf8")
    r=subprocess.run([runtime,p],cwd=tmp,capture_output=True,text=True,check=True,timeout=20)
    assert not r.stderr and r.stdout.splitlines()==["真","真","真"],r
print("PASS monotonic clock 20,000 readings and wall-clock separation")
