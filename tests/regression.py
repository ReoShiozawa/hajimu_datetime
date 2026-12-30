"""Test the native plugin through the Hajimu interpreter."""
import pathlib
import shutil
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
runtime = pathlib.Path(sys.argv[1]).resolve()


def run(path, expected, cwd=root):
    result = subprocess.run([runtime.as_posix(), path.as_posix()], cwd=cwd, timeout=30,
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
    sandbox = pathlib.Path(tmp)
    shutil.copy2(root / "hajimu_datetime.hjp", sandbox)
    shutil.copy2(root / "examples/advanced.jp", sandbox)
    run(sandbox / "advanced.jp", [
        "2023年度", "2月29日 17:00", "3月31日 17:00", "62", "最終営業日 3月28日(木)",
    ], cwd=sandbox)

    shutil.copy2(root / "examples/workflow.jp", sandbox)
    run(sandbox / "workflow.jp", [
        "真", "2024-03-01", "[[2024-03-01, 4]]", "03-02 00:30", "00:00", "3",
    ], cwd=sandbox)

    path = sandbox / "time_slots.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var ny="America/New_York"
var folds=P["local_candidates"]("2024-11-03 01:30","yyyy-MM-dd HH:mm",ny)
var early=folds[0]
var late=folds[1]
var buckets=P["bucket_counts"]([late,early,late],60,ny)
print(len(buckets))
print(P["iso"](buckets[0][0],ny))
print(P["iso"](buckets[1][0],ny))
print(buckets[0][1]==buckets[1][0])
print(buckets[0][2])
print(buckets[1][2])
print(P["round_time"](early,60,ny,"nearest")==buckets[1][0])
print(P["時刻丸め"](late,60,ny,"切り捨て")==buckets[1][0])
print(P["時刻丸め"](early-1,60,ny,"四捨五入")==buckets[0][0])
var gap=P["parse_iso"]("2024-03-10T01:53:10-05:00")
print(P["iso"](P["round_time"](gap,15,ny,"ceil"),ny))
var lord="Australia/Lord_Howe"
var half=P["time_bucket"](P["parse_iso"]("2024-10-06T02:40:00+11:00"),60,lord)
print(P["iso"](half[0],lord))
print(half[1]-half[0])
print(P["time_bucket"](-1,15,"UTC"))
print(P["round_time"](-1,15,"UTC","floor"))
print(P["round_time"](0,15,"UTC","ceil"))
print(P["round_time"](0,60,"Asia/Kathmandu","floor"))
print(P["bucket_counts"]([] ,5,"UTC"))
print(is_null(P["time_bucket"](0,7,"UTC")))
print(P["last_error"]())
print(is_null(P["round_time"](0,15,"UTC","bad")))
print(is_null(P["time_bucket"](0,0,"UTC")))
print(is_null(P["time_bucket"](0,1.5,"UTC")))
print(is_null(P["bucket_counts"]([0,"0"],5,"UTC")))
print(is_null(P["bucket_counts"]([],5,"Unknown")))
print(is_null(P["time_bucket"](253402300799999,30,"UTC")))
print(is_null(P["round_time"](253402300799999,30,"UTC","ceil")))
''', encoding="utf-8")
    run(path, [
        "2", "2024-11-03T01:00:00.000-04:00", "2024-11-03T01:00:00.000-05:00",
        "真", "1", "2", "真", "真", "真", "2024-03-10T03:00:00.000-04:00",
        "2024-10-06T02:30:00.000+11:00", "1800000", "[-900000, 0]", "-900000", "0",
        "-1800000", "[]", "真", "間隔は1440分を割り切る値にしてください",
        "真", "真", "真", "真", "真", "真", "真",
    ], cwd=sandbox)

    path = sandbox / "opening.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var jp="Asia/Tokyo"
var fri=P["parse_iso"]("2024-03-01T18:00:00+09:00")
var sat=P["parse_iso"]("2024-03-02T02:00:00+09:00")
var cutoff=P["parse_iso"]("2024-03-02T04:00:00+09:00")
var hours=[[5,"09:00","12:00"],[5,"18:00","02:00"],[6,"10:00","24:00"]]
print(P["is_business_time"](fri,jp,hours,[]))
print(P["is_business_time"](fri-1,jp,hours,[]))
print(P["営業中"](sat-1,jp,hours,["2024-03-02"]))
print(P["営業中"](sat-1,jp,hours,["2024-03-01"]))
print(P["営業中"](sat,jp,hours,[]))
print(P["営業中"](sat+28800000,jp,hours,[]))
print(P["営業中"](sat,jp,[],[]))
print(P["date_key"](cutoff-1,jp,4))
print(P["date_key"](cutoff,jp,4))
print(P["daily_counts"]([cutoff,fri,sat,sat,cutoff-1],jp,4))
print(P["daily_counts"]([],jp,0))
print(P["date_key"](P["parse_iso"]("2011-12-31T01:00:00+14:00"),"Pacific/Apia",4))
print(P["date_key"](P["parse_iso"]("2024-03-11T00:30:00-04:00"),"America/New_York",4))
print(is_null(P["date_key"](0,jp,24)))
print(is_null(P["daily_counts"]([0,1.5],jp,4)))
print(is_null(P["daily_counts"]("bad",jp,4)))
print(is_null(P["営業中"](fri,jp,[[5,"18:00","20:00"],[0,"10:00","12:00"]],[])))
print(is_null(P["営業中"](fri,jp,[[5,"24:00","00:00"]],[])))
print(is_null(P["営業中"](fri,jp,[[5,"12:60","13:00"]],[])))
print(is_null(P["営業中"](fri,jp,[[5,"12:00","12:00"]],[])))
print(is_null(P["営業中"](fri,jp,[[5,"12:00"]],[])))
print(is_null(P["営業中"](fri,jp,[],["2024-02-30"])))
print(P["date_key"](0,"UTC",0))
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, [
        "真", "偽", "真", "偽", "偽", "真", "偽", "2024-03-01", "2024-03-02",
        "[[2024-03-01, 4], [2024-03-02, 1]]", "[]", "2011-12-29", "2024-03-10",
        "真", "真", "真", "真", "真", "真", "真", "真", "真", "1970-01-01", "0",
    ], cwd=sandbox)

    path = sandbox / "event_limits.jp"
    events = ",".join(["0"] * 16384)
    hours = ",".join(['[4,"00:00","24:00"]'] * 128)
    path.write_text(f'''取り込む "./hajimu_datetime.hjp" として P
var logs=[{events}]
print(P["daily_counts"](logs,"UTC",0))
print(P["bucket_counts"](logs,60,"UTC"))
var extra=[{events},0]
print(is_null(P["daily_counts"](extra,"UTC",0)))
print(is_null(P["bucket_counts"](extra,60,"UTC")))
print(P["last_error"]())
print(P["is_business_time"](0,"UTC",[{hours}],[]))
print(is_null(P["is_business_time"](0,"UTC",[{hours},[1,"00:00","24:00"]],[])))
print(P["last_error"]())
''', encoding="utf-8")
    run(path, [
        "[[1970-01-01, 16384]]", "[[0, 3600000, 16384]]", "真", "真",
        "集計は16384件までです", "真", "真", "営業時間は128件までです",
    ], cwd=sandbox)

    path = sandbox / "fiscal.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var tokyo="Asia/Tokyo"
var ny="America/New_York"
var t=P["parse_iso"]("2024-01-31T15:00:00Z")
var q=P["四半期範囲"](t,tokyo)
var yearSpan=P["年範囲"](t,tokyo)
print(P["iso"](q[0],tokyo))
print(P["iso"](q[1],tokyo))
print((yearSpan[1]-yearSpan[0])/86400000)
print(P["quarter_bounds"](q[1],tokyo)[0]==q[1])
print(P["year_bounds"](yearSpan[1],tokyo)[0]==yearSpan[1])
var fy=P["fiscal_year_bounds"](t,tokyo,4)
print(P["iso"](fy[0],tokyo))
print(P["iso"](fy[1],tokyo))
var earlier=P["add"](t,-1,"ms",tokyo)
var fq=P["fiscal_quarter_bounds"](earlier,tokyo,2)
print(P["iso"](fq[0],tokyo))
print(P["iso"](fq[1],tokyo))
print(P["会計四半期範囲"](t,tokyo,2)[0]==t)
var spring=P["quarter_bounds"](t,ny)
print((spring[1]-spring[0])/3600000)
print(P["business_days_between"](q[0],q[1],tokyo,[]))
print(P["営業日数"](q[1],q[0],tokyo,["2024-01-01","2024-01-01","2024-01-06","2024-04-01"]))
var fri=P["parse_iso"]("2024-03-08T23:59:59-05:00")
var mon=P["parse_iso"]("2024-03-11T00:00:00-04:00")
print(P["business_days_between"](fri,mon,ny,[]))
print(P["business_days_between"](fri,mon,"UTC",[]))
print(P["business_days_between"](fri,mon,ny,["2024-03-08"]))
print(P["business_days_between"](mon,mon,ny,[]))
var thu=P["parse_iso"]("2011-12-29T12:00:00-10:00")
var jan=P["parse_iso"]("2012-01-02T12:00:00+14:00")
print(P["business_days_between"](thu,jan,"Pacific/Apia",[]))
print(is_null(P["business_days_between"](mon,mon,ny,["2024-02-30"])))
print(is_null(P["business_days_between"](0,17280086400000,"UTC",[])))
print(P["last_error"]())
print(is_null(P["fiscal_year_bounds"](t,tokyo,0)))
print(is_null(P["fiscal_quarter_bounds"](t,tokyo,13)))
print(is_null(P["年度範囲"](t,tokyo,2.5)))
print(is_null(P["year_bounds"](253402300799999,"UTC")))
print(is_null(P["quarter_bounds"](t,"invalid")))
''', encoding="utf-8")
    run(path, [
        "2024-01-01T00:00:00.000+09:00", "2024-04-01T00:00:00.000+09:00",
        "366", "真", "真", "2023-04-01T00:00:00.000+09:00", "2024-04-01T00:00:00.000+09:00",
        "2023-11-01T00:00:00.000+09:00", "2024-02-01T00:00:00.000+09:00", "真",
        "2183", "65", "-64", "1", "0", "0", "0", "1", "真", "真", "集計期間は20万日までです",
        "真", "真", "真", "真", "真",
    ], cwd=sandbox)

    path = sandbox / "sequence.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var ny="America/New_York"
var fmt="yyyy-MM-dd HH:mm"
var startTime=P["parse_iso"]("2024-01-31T11:30:10.123-05:00")
var months=P["date_sequence"](startTime,4,1,"month",ny,"reject")
print(months[0]==startTime)
print(P["iso"](months[1],ny))
print(P["iso"](months[2],ny))
print(P["iso"](months[3],ny))
print(P["日時列"](months[2],3,-1,"月",ny,"reject")[2]==startTime)
print(P["date_sequence"](0,4,-2,"ms","UTC","later"))
print(len(P["date_sequence"](0,0,1,"day",ny,"reject")))
print(len(P["date_sequence"](0,4096,1,"ms",ny,"reject")))
var gap=P["現地時刻候補"]("2024-03-10 02:30",fmt,ny)
print(gap)
print(len(P["error_info"]()))
print(len(P["local_candidates"]("2024-03-10 03:30",fmt,ny)))
var amb=P["local_candidates"]("2024-11-03 01:30",fmt,ny)
print(len(amb))
print(P["iso"](amb[0],ny))
print(P["iso"](amb[1],ny))
var half=P["local_candidates"]("2024-04-07 01:45",fmt,"Australia/Lord_Howe")
print(half[1]-half[0])
var prev=P["parse"]("2024-11-02 01:30",fmt,ny)
print(P["重複加算"](prev,1,"日",ny,"earlier")==amb[0])
print(P["add_fold"](prev,1,"day",ny,"later")==amb[1])
print(P["date_sequence"](prev,2,1,"day",ny,"later")[1]==amb[1])
print(P["date_sequence"](amb[1],1,1,"day",ny,"earlier")[0]==amb[1])
var elapsed=P["date_sequence"](amb[0],2,1,"hour",ny,"reject")
print(elapsed[1]==amb[1])
var cairo="Africa/Cairo"
var wed=P["parse"]("2024-10-30 23:30",fmt,cairo)
var first=P["重複営業日加算"](wed,1,cairo,[],"earlier")
var second=P["add_business_days_fold"](wed,1,cairo,[],"later")
print(second-first)
print(P["iso"](first,cairo))
print(P["iso"](second,cairo))
print(is_null(P["add_business_days_fold"](wed,1,cairo,[],"reject")))
print(is_null(P["add_business_days_fold"](0,0,"UTC",[],"bad")))
print(is_null(P["local_candidates"]("2024-02-30 02:30",fmt,ny)))
print(is_null(P["local_candidates"]("2024-02-01 02:30",fmt,"Bad/Zone")))
print(is_null(P["local_candidates"]("bad",fmt,ny)))
print(is_null(P["add_fold"](prev,0,"day",ny,"bad")))
print(is_null(P["date_sequence"](prev,2,1,"day",ny,"reject")))
print(P["last_error"]())
var beforeGap=P["parse"]("2024-03-09 02:30",fmt,ny)
print(is_null(P["date_sequence"](beforeGap,3,1,"day",ny,"later")))
print(is_null(P["add_fold"](beforeGap,1,"day",ny,"earlier")))
print(is_null(P["date_sequence"](0,1,0,"day",ny,"reject")))
print(is_null(P["date_sequence"](0,-1,1,"day",ny,"reject")))
print(is_null(P["date_sequence"](0,4097,1,"day",ny,"reject")))
print(is_null(P["date_sequence"](0,2,1.5,"day",ny,"reject")))
print(is_null(P["date_sequence"](0,0,1,"bad",ny,"reject")))
print(is_null(P["date_sequence"](0,0,1,"day",ny,"bad")))
print(is_null(P["date_sequence"](0,3,2147483647,"ms",ny,"reject")))
print(is_null(P["date_sequence"](253402300799999,2,1,"ms","UTC","reject")))
print(P["local_candidates"]("1970-01-01 00:00",fmt,"UTC"))
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, [
        "真", "2024-02-29T11:30:10.123-05:00", "2024-03-31T11:30:10.123-04:00",
        "2024-04-30T11:30:10.123-04:00", "真", "[0, -2, -4, -6]", "0", "4096",
        "[]", "0", "1", "2", "2024-11-03T01:30:00.000-04:00",
        "2024-11-03T01:30:00.000-05:00", "1800000", "真", "真", "真", "真", "真",
        "3600000", "2024-10-31T23:30:00.000+03:00", "2024-10-31T23:30:00.000+02:00",
        "真", "真", "真", "真", "真", "真", "真", "重複する現地時刻です",
        "真", "真", "真", "真", "真", "真", "真", "真", "真", "真", "[0]", "0",
    ], cwd=sandbox)

    path = sandbox / "calendar_edges.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var tokyo="Asia/Tokyo"
var finalSec=P["parse_iso"]("9999-12-31T14:59:59Z")
print(is_null(P["year_bounds"](finalSec,tokyo)))
print(is_null(P["quarter_bounds"](finalSec,tokyo)))
print(is_null(P["date_sequence"](finalSec,2,1,"second",tokyo,"reject")))
print(is_null(P["add_fold"](finalSec,1,"second",tokyo,"earlier")))
print(P["add"](finalSec,1,"second",tokyo)==finalSec+1000)
print(is_null(P["fiscal_year_bounds"](-62135596800000,"UTC",4)))
print(P["year_bounds"](-62135596800000,"UTC")[0]==-62135596800000)
print(P["date_sequence"](0,0,-2147483647,"ms","UTC","reject"))
''', encoding="utf-8")
    run(path, ["真", "真", "真", "真", "真", "真", "真", "[]"], cwd=sandbox)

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

    path = pathlib.Path(tmp) / "periods.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var ny="America/New_York"
var spring=P["parse_iso"]("2024-03-10T12:00:00Z")
var fall=P["parse_iso"]("2024-11-03T12:00:00Z")
var week=P["週範囲"](spring,ny)
var longWeek=P["week_bounds"](fall,ny)
print(P["iso"](week[0],ny))
print(P["iso"](week[1],ny))
print((week[1]-week[0])/3600000)
print((longWeek[1]-longWeek[0])/3600000)
print(P["week_bounds"](week[1],ny)[0]==week[1])
var cross=P["week_bounds"](P["parse_iso"]("2025-01-01T00:00:00Z"),"UTC")
print(P["iso"](cross[0],"UTC"))
print(P["iso"](cross[1],"UTC"))
var march=P["月範囲"](spring,ny)
var nov=P["month_bounds"](fall,ny)
print((march[1]-march[0])/3600000)
print((nov[1]-nov[0])/3600000)
print(P["iso"](march[1],ny))
var tokyo="Asia/Tokyo"
var feb=P["month_bounds"](P["parse_iso"]("2024-01-31T15:00:00Z"),tokyo)
print(P["iso"](feb[0],tokyo))
print(P["iso"](feb[1],tokyo))
var dec=P["month_bounds"](P["parse_iso"]("2024-12-31T23:59:59Z"),"UTC")
print(P["iso"](dec[1],"UTC"))
var havana="America/Havana"
var repeated=P["month_bounds"](P["parse_iso"]("2020-11-15T00:00:00Z"),havana)
print(P["iso"](repeated[0],havana))
var missing=P["month_bounds"](P["parse_iso"]("2012-04-15T00:00:00Z"),havana)
print(P["iso"](missing[0],havana))
print(P["iso"](missing[1],havana))
print(is_null(P["week_bounds"](0,"Mars/Olympus")))
print(is_null(P["month_bounds"](1.5,"UTC")))
print(is_null(P["週範囲"](253402300799999,"UTC")))
print(is_null(P["月範囲"](253402300799999,"UTC")))
''', encoding="utf-8")
    run(path, [
        "2024-03-04T00:00:00.000-05:00", "2024-03-11T00:00:00.000-04:00",
        "167", "169", "真", "2024-12-30T00:00:00.000Z", "2025-01-06T00:00:00.000Z",
        "743", "721", "2024-04-01T00:00:00.000-04:00",
        "2024-02-01T00:00:00.000+09:00", "2024-03-01T00:00:00.000+09:00",
        "2025-01-01T00:00:00.000Z", "2020-11-01T00:00:00.000-04:00",
        "2012-04-01T01:00:00.000-04:00", "2012-05-01T00:00:00.000-04:00",
        "真", "真", "真", "真",
    ])

    path = pathlib.Path(tmp) / "business.jp"
    path.write_text('''取り込む "./hajimu_datetime.hjp" として P
var ny="America/New_York"
var fri=P["ISO解析"]("2024-03-08T16:30:45.123-05:00")
var mon=P["add_business_days"](fri,1,ny,[])
var holidays=["2024-03-11","2024-03-09","2024-03-11"]
var tue=P["営業日加算"](fri,1,ny,holidays)
print(P["iso"](mon,ny))
print(P["iso"](tue,ny))
print(P["add_business_days"](tue,-1,ny,holidays)==fri)
print(P["add_business_days"](fri,2,ny,[])==tue)
print(P["営業日判定"](mon,ny,holidays))
print(P["is_business_day"](mon,ny,[]))
print(P["is_business_day"](fri,"Asia/Tokyo",[]))
print(P["is_business_day"](fri,ny,["2024-03-09"]))
var sun=P["parse_iso"]("2024-11-03T01:30:00-05:00")
print(P["is_business_day"](sun,ny,[]))
print(P["add_business_days"](sun,0,ny,[])==sun)
print(P["iso"](P["add_business_days"](sun,-1,ny,[]),ny))
var leap=P["parse_iso"]("2024-02-28T12:00:00Z")
print(P["iso"](P["add_business_days"](leap,1,"UTC",["2024-02-29"]),"UTC"))
var apia="Pacific/Apia"
var thu=P["parse_iso"]("2011-12-29T12:00:00-10:00")
var nextDay=P["add_business_days"](thu,1,apia,[])
print(P["iso"](nextDay,apia))
print(P["add_business_days"](nextDay,-1,apia,[])==thu)
var cairo="Africa/Cairo"
var gap=P["parse_iso"]("2024-04-25T00:30:00+02:00")
var fold=P["parse_iso"]("2024-10-30T23:30:00+03:00")
print(is_null(P["add_business_days"](gap,1,cairo,[])))
print(is_null(P["add_business_days"](fold,1,cairo,[])))
print(P["last_error"]())
print(is_null(P["is_business_day"](sun,ny,["2023-02-29"])))
print(is_null(P["is_business_day"](fri,ny,["0000-01-01"])))
print(is_null(P["is_business_day"](fri,ny,["2024-13-01"])))
print(is_null(P["is_business_day"](fri,ny,["2024-3-11"])))
print(is_null(P["is_business_day"](fri,ny,["2024/03/11"])))
print(is_null(P["is_business_day"](fri,ny,[0])))
print(is_null(P["営業日判定"](fri,ny,"2024-03-11")))
print(is_null(P["営業日加算"](fri,0,ny,["bad"])))
print(is_null(P["add_business_days"](fri,1.5,ny,[])))
print(is_null(P["add_business_days"](fri,-100001,ny,[])))
print(is_null(P["add_business_days"](fri,1,"",[])))
print(is_null(P["add_business_days"](-62135596800000,-1,"UTC",[])))
print(is_null(P["add_business_days"](253402300799999,1,"UTC",[])))
print(P["エラー情報"]()[0])
print(P["is_business_day"](fri,ny,[]))
print(len(P["error_info"]()))
''', encoding="utf-8")
    run(path, [
        "2024-03-11T16:30:45.123-04:00", "2024-03-12T16:30:45.123-04:00",
        "真", "真", "偽", "真", "偽", "真", "偽", "真",
        "2024-11-01T01:30:00.000-04:00", "2024-03-01T12:00:00.000Z",
        "2012-01-02T12:00:00.000+14:00", "真", "真", "真", "重複する現地時刻です",
        "真", "真", "真", "真", "真", "真", "真", "真", "真", "真", "真", "真", "真",
        "hajimu_datetime", "真", "0",
    ])

    path = pathlib.Path(tmp) / "limits.jp"
    holidays = ",".join(['"1970-01-01"'] * 4096)
    path.write_text(f'''取り込む "./hajimu_datetime.hjp" として P
print(P["is_business_day"](0,"UTC",[{holidays}]))
print(is_null(P["is_business_day"](0,"UTC",[{holidays},"1970-01-01"])))
print(P["last_error"]())
var distant=P["add_business_days"](0,100000,"UTC",[])
print(P["add_business_days"](distant,-100000,"UTC",[])==0)
print(is_null(P["add_business_days"](0,100001,"UTC",[])))
''', encoding="utf-8")
    run(path, ["偽", "真", "休日は4096件までです", "真", "真"])
