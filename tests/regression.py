"""Test the native plugin through the Hajimu interpreter."""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
runtime = pathlib.Path(sys.argv[1]).resolve()


def run(path, expected):
    result = subprocess.run([runtime.as_posix(), path.as_posix()], cwd=root, timeout=30,
                            capture_output=True, encoding="utf-8")
    actual = result.stdout.splitlines()
    if result.returncode or actual != expected:
        raise AssertionError((actual, expected, result.stderr))
    print(f"{path.name}: {len(expected)} checks passed")


run(root / "examples/quickstart.jp", [
    "2024-03-10T02:00:00.000+09:00",
    "2024-03-10T12:00:00.000-04:00",
    "2024-03-10T13:00:00.000-04:00",
    "2024年3月9日(土) 12:00",
])

with tempfile.TemporaryDirectory(dir=root) as tmp:
    path = pathlib.Path(tmp) / "regression.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var ny="America/New_York"
var fmt="yyyy-MM-dd HH:mm"
var fold="2024-11-03 01:30"
var early=P["重複解析"](fold,fmt,ny,"earlier")
var late=P["parse_fold"](fold,fmt,ny,"later")
print(P["差分"](late,early)==3600000)
print(P["夏時間"](early,ny))
print(P["is_dst"](late,ny))
print(P["時差秒"](late,ny))
print(P["offset_seconds"](0,"Asia/Kolkata"))
print(P["iso"](P["次の遷移"](early,ny),"UTC"))
print(is_null(P["next_transition"](0,"UTC")))
print(P["last_error"]())
print(len(P["時間帯一覧"]())>300)
print(len(P["zones"]())>300)
print(P["現在"]()>0)
print(P["now"]()>0)
print(P["分解"](0,"UTC"))
print(P["parts"](-1,"UTC"))
print(P["ISO解析"]("1970-01-01T09:00:00+09:00"))
print(P["iso"](P["parse_iso"]("1969-12-31T23:59:59.9Z"),"UTC"))
var leap=P["add"](P["parse"]("2024-01-31","yyyy-MM-dd","UTC"),1,"month","UTC")
print(P["format"](leap,"yyyy年M月d日(E)","UTC"))
print(P["iso"](P["add"](leap,1,"年","UTC"),"UTC"))
print(P["diff"](0,1000))
print(is_null(P["parse"](fold,fmt,ny)))
print(P["エラー情報"]()[0])
print(is_null(P["parse"]("2024-03-10 02:30",fmt,ny)))
print(is_null(P["parse"]("2023-02-29","yyyy-MM-dd","UTC")))
print(is_null(P["parse"]("2024-02-29x","yyyy-MM-dd","UTC")))
print(is_null(P["iso"](0,"Mars/Olympus")))
print(is_null(P["parse_iso"]("2024-02-29T12:00:00+24:00")))
print(is_null(P["add"](0,1.5,"日","UTC")))
print(is_null(P["format"](0,"bad","UTC")))
print(is_null(P["iso"](0.1,"UTC")))
print(is_null(P["iso"]("0","UTC")))
print(P["エラー"]())
print(P["iso"](0,"UTC"))
print(len(P["error_info"]()))
print(P["iso"](-62135596800000,"UTC"))
print(is_null(P["parts"](-62135596800000,ny)))
print(is_null(P["iso"](253402300799999,"Asia/Tokyo")))
print(is_null(P["iso"](253402300800000,"UTC")))
print(is_null(P["iso"](P["parse_iso"]("1800-01-01T00:00:00Z"),"Asia/Tokyo")))
print(is_null(P["add"](P["parse"]("2024-03-09 02:30",fmt,ny),1,"day",ny)))
print(is_null(P["add"](P["parse"]("2024-11-02 01:30",fmt,ny),1,"day",ny)))
''', encoding="utf-8")
    run(path, [
        "真",
        "真",
        "偽",
        "-18000",
        "19800",
        "2024-11-03T06:00:00.000Z",
        "真",
        "",
        "真",
        "真",
        "真",
        "真",
        "[1970, 1, 1, 0, 0, 0, 0, 4, 1]",
        "[1969, 12, 31, 23, 59, 59, 999, 3, 365]",
        "0",
        "1969-12-31T23:59:59.900Z",
        "2024年2月29日(木)",
        "2025-02-28T00:00:00.000Z",
        "-1000",
        "真",
        "hajimu_datetime",
        "真",
        "真",
        "真",
        "真",
        "真",
        "真",
        "真",
        "真",
        "真",
        "有限の数値が必要です",
        "1970-01-01T00:00:00.000Z",
        "0",
        "0001-01-01T00:00:00.000Z",
        "真", "真", "真", "真", "真", "真",
    ])
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var ny="America/New_York"
var spring=P["日範囲"](P["parse_iso"]("2024-03-10T12:00:00Z"),ny)
var fall=P["day_bounds"](P["parse_iso"]("2024-11-03T12:00:00Z"),ny)
print((spring[1]-spring[0])/3600000)
print((fall[1]-fall[0])/3600000)
var brazil="America/Sao_Paulo"
var skip=P["day_bounds"](P["parse_iso"]("2018-11-04T12:00:00Z"),brazil)
print(P["iso"](skip[0],brazil))
print(P["iso"](skip[1],brazil))
print(P["day_bounds"](0,"UTC")[0])
print(is_null(P["day_bounds"](253402300799999,"UTC")))
print(is_null(P["day_bounds"](0,"")))
print(is_null(P["parse"]("年","年","UTC")))
print(P["format"](0,"年","UTC"))
print(is_null(P["parse_fold"]("2024","yyyy","UTC","bad")))
print(is_null(P["parse"]("","yyyy","UTC")))
''', encoding="utf-8")
    run(path, ["23", "25", "2018-11-04T01:00:00.000-02:00",
               "2018-11-05T00:00:00.000-02:00", "0", "真", "真", "真", "年", "真", "真"])
