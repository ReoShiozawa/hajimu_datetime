#include "common.hpp"
#include <unicode/gregocal.h>
#include <unicode/smpdtfmt.h>
#include <unicode/basictz.h>
#include <regex>

using U=icu::UnicodeString;
using Cal=icu::GregorianCalendar;
using Zone=icu::TimeZone;
static const icu::Locale localeJP("ja_JP");
static void ok(UErrorCode e){check(U_SUCCESS(e),u_errorName(e));}
static string utf8(const U& u){
    string s;
    return u.toUTF8String(s);
}
static U unicode(const string& s){
    auto u=U::fromUTF8(s);
    check(utf8(u)==s,"UTF-8が不正です");
    return u;
}
static UDate valid(UDate ms){
    check(ms>=-62135596800000. && ms<253402300800000. && trunc(ms)==ms,
          "UTC西暦1～9999年の整数ミリ秒が必要です");
    return ms;
}
static unique_ptr<Zone> zone(const string& name){
    check(!name.empty() && name.size()<=256,"タイムゾーン名の長さが不正です");
    UErrorCode e=U_ZERO_ERROR;
    U id;
    UBool system=false;
    Zone::getCanonicalID(unicode(name),id,system,e);
    check(U_SUCCESS(e) && system,"不明なタイムゾーンです");
    return unique_ptr<Zone>(Zone::createTimeZone(id));
}
static Cal calendar(const string& name,UDate ms=0){
    UErrorCode e=U_ZERO_ERROR;
    Cal c(*zone(name),localeJP,e);
    ok(e);
    c.setGregorianChange(-8640000000000000.,e);
    c.setLenient(false);
    c.setTime(valid(ms),e);
    ok(e);
    return c;
}
static int field(const Cal& c,UCalendarDateFields f){
    UErrorCode e=U_ZERO_ERROR;
    int v=c.get(f,e);
    ok(e);
    return v;
}
static UDate instant(const Cal& c){
    UErrorCode e=U_ZERO_ERROR;
    auto ms=c.getTime(e);
    ok(e);
    return valid(ms);
}
static void validatePattern(const string& pattern,bool parse){
    check(!pattern.empty() && pattern.size()<=256,"書式の長さが不正です");
    bool quoted=false,hasField=false;
    const string allowed=parse?"yMdEaHhmsS":"GyYuMLdDEecaHhKkmsSwWQqzZvVOXx";
    for(unsigned char ch:pattern){
        if(ch=='\'') quoted=!quoted;
        if(!quoted && ((ch>='A' && ch<='Z') || (ch>='a' && ch<='z'))){
            hasField=true;
            check(allowed.find(ch)!=string::npos,"未対応の書式です");
        }
    }
    check(!quoted,"書式の引用符が閉じていません");
    check(!parse || hasField,"解析には日時フィールドが必要です");
}
static void checkYear(const Cal& c){
    check(field(c,UCAL_ERA)==1 && field(c,UCAL_YEAR)<=9999,"現地年が西暦1～9999年の範囲外です");
}
static string render(const Cal& c,const string& pattern){
    checkYear(c);
    validatePattern(pattern,false);
    UErrorCode e=U_ZERO_ERROR;
    icu::SimpleDateFormat f(unicode(pattern),localeJP,e);
    ok(e);
    f.setCalendar(c);
    U out;
    f.format(instant(c),out);
    check(!out.isEmpty(),"書式化失敗");
    return utf8(out);
}
// 同じ壁時計の値を両方のオフセットで解決し、重複時刻を検出する。
static UDate resolve(Cal c,const string& policy){
    check(policy=="reject" || policy=="earlier" || policy=="later","重複時刻の指定が不正です");
    c.setRepeatedWallTimeOption(UCAL_WALLTIME_FIRST);
    Cal last(c);
    last.setRepeatedWallTimeOption(UCAL_WALLTIME_LAST);
    auto a=instant(c),b=instant(last);
    check(a==b || policy!="reject","重複する現地時刻です");
    return policy=="later"?b:a;
}
static Cal wallTime(const Cal& c,const string& tz){
    checkYear(c);
    auto dest=calendar(tz);
    dest.clear();
    dest.set(field(c,UCAL_YEAR),field(c,UCAL_MONTH),field(c,UCAL_DATE),
             field(c,UCAL_HOUR_OF_DAY),field(c,UCAL_MINUTE),field(c,UCAL_SECOND));
    dest.set(UCAL_MILLISECOND,field(c,UCAL_MILLISECOND));
    return dest;
}
static UDate local(const string& s,const string& pattern,const string& tz,const string& policy){
    check(!s.empty() && s.size()<=4096,"日時文字列の長さが不正です");
    validatePattern(pattern,true);
    auto c=calendar("UTC");
    UErrorCode e=U_ZERO_ERROR;
    icu::SimpleDateFormat f(unicode(pattern),localeJP,e);
    ok(e);
    f.setCalendar(c);
    f.setLenient(false);
    auto u=unicode(s);
    icu::ParsePosition pos(0);
    f.parse(u,c,pos);
    check(pos.getIndex()==u.length() && pos.getErrorIndex()<0 && render(c,pattern)==s,
          "書式または日付が不正です");
    return resolve(wallTime(c,tz),policy);
}
static Value nowMs(int,Args){return hajimu_number(floor(Cal::getNow()));}
static Value parseDate(int n,Args a){
    return hajimu_number(local(str(a[0]),str(a[1]),str(a[2]),n==4?str(a[3]):"reject"));
}
static Value formatDate(int,Args a){
    return textValue(render(calendar(str(a[2]),num(a[0])),str(a[1])));
}
static Value parseISO(int,Args a){
    static const regex iso(R"(([0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2})(?:\.([0-9]{1,3}))?(Z|[+-][0-9]{2}:[0-9]{2}))");
    auto s=str(a[0]);
    smatch m;
    check(s.size()<=29 && regex_match(s,m,iso),"ISO日時が不正です");
    string offset=m[3];
    int minutes=0;
    if(offset!="Z"){
        int h=stoi(offset.substr(1,2)),mm=stoi(offset.substr(4));
        check(h<=23 && mm<60,"オフセットが不正です");
        minutes=(h*60+mm)*(offset[0]=='-'?-1:1);
    }
    string frac=m[2];
    frac.resize(3,'0');
    auto ms=local(m[1].str()+"."+frac,"yyyy-MM-dd'T'HH:mm:ss.SSS","UTC","reject");
    return hajimu_number(valid(ms-minutes*60000.));
}
static Value isoDate(int,Args a){
    auto c=calendar(str(a[1]),num(a[0]));
    check((field(c,UCAL_ZONE_OFFSET)+field(c,UCAL_DST_OFFSET))%60000==0,
          "秒単位の時差はISO表記できません");
    return textValue(render(c,"yyyy-MM-dd'T'HH:mm:ss.SSSXXX"));
}
static Value parts(int,Args a){
    auto c=calendar(str(a[1]),num(a[0]));
    checkYear(c);
    int values[]={field(c,UCAL_YEAR),field(c,UCAL_MONTH)+1,field(c,UCAL_DATE),
        field(c,UCAL_HOUR_OF_DAY),field(c,UCAL_MINUTE),field(c,UCAL_SECOND),
        field(c,UCAL_MILLISECOND),(field(c,UCAL_DAY_OF_WEEK)+5)%7+1,field(c,UCAL_DAY_OF_YEAR)};
    auto r=hajimu_array();
    for(int x:values) hajimu_array_push(&r,hajimu_number(x));
    return r;
}
static Value dayBounds(int,Args a){
    auto c=calendar(str(a[1]),num(a[0]));
    checkYear(c);
    int y=field(c,UCAL_YEAR),m=field(c,UCAL_MONTH),d=field(c,UCAL_DATE);
    // 境界ごとに午前0時を解決。深夜の欠落は次の有効時刻、重複は早い方。
    c.setLenient(true);
    c.setSkippedWallTimeOption(UCAL_WALLTIME_NEXT_VALID);
    c.setRepeatedWallTimeOption(UCAL_WALLTIME_FIRST);
    auto boundary=[&](int day){
        c.clear();
        c.set(y,m,day,0,0,0);
        return instant(c);
    };
    auto begin=boundary(d);
    auto end=boundary(d+1);
    check(begin<=num(a[0]) && num(a[0])<end,"現地日の範囲を確定できません");
    auto out=hajimu_array();
    hajimu_array_push(&out,hajimu_number(begin));
    hajimu_array_push(&out,hajimu_number(end));
    return out;
}
static Value addDate(int,Args a){
    static const map<string,UCalendarDateFields> fields={
        {"year",UCAL_YEAR},{"年",UCAL_YEAR},{"month",UCAL_MONTH},{"月",UCAL_MONTH},
        {"week",UCAL_WEEK_OF_YEAR},{"週",UCAL_WEEK_OF_YEAR},{"day",UCAL_DATE},{"日",UCAL_DATE},
        {"hour",UCAL_HOUR_OF_DAY},{"時",UCAL_HOUR_OF_DAY},{"minute",UCAL_MINUTE},{"分",UCAL_MINUTE},
        {"second",UCAL_SECOND},{"秒",UCAL_SECOND},{"ms",UCAL_MILLISECOND},{"ミリ秒",UCAL_MILLISECOND}};
    auto it=fields.find(str(a[2]));
    check(it!=fields.end(),"不明な日時単位です");
    auto tz=str(a[3]);
    auto c=calendar(tz,num(a[0]));
    int amount=integer(a[1],-2147483647);
    if(!amount) return hajimu_number(instant(c));
    UErrorCode e=U_ZERO_ERROR;
    if(it->second==UCAL_YEAR || it->second==UCAL_MONTH || it->second==UCAL_WEEK_OF_YEAR || it->second==UCAL_DATE){
        // 暦の計算はUTCで行い、DSTで消えた時刻への暗黙の補正を避ける。
        auto wall=wallTime(c,"UTC");
        check(abs(amount)<=4000000,"暦の加算量が過大です");
        wall.add(it->second,amount,e);
        ok(e);
        return hajimu_number(resolve(wallTime(wall,tz),"reject"));
    }
    c.add(it->second,amount,e);
    ok(e);
    return hajimu_number(instant(c));
}
static Value diff(int,Args a){
    return hajimu_number(valid(num(a[0]))-valid(num(a[1])));
}
static Value offset(int,Args a){
    auto c=calendar(str(a[1]),num(a[0]));
    return hajimu_number((field(c,UCAL_ZONE_OFFSET)+field(c,UCAL_DST_OFFSET))/1000.);
}
static Value dst(int,Args a){
    return hajimu_bool(field(calendar(str(a[1]),num(a[0])),UCAL_DST_OFFSET)!=0);
}
static Value nextChange(int,Args a){
    auto z=zone(str(a[1]));
    auto b=dynamic_cast<icu::BasicTimeZone*>(z.get());
    check(b,"遷移を取得できません");
    icu::TimeZoneTransition t;
    if(!b->getNextTransition(valid(num(a[0])),false,t)) return hajimu_null();
    return hajimu_number(valid(t.getTime()));
}
static Value zones(int,Args){
    UErrorCode e=U_ZERO_ERROR;
    unique_ptr<icu::StringEnumeration> ids(Zone::createEnumeration(e));
    ok(e);
    vector<string> names;
    while(auto id=ids->snext(e)) names.push_back(utf8(*id));
    ok(e);
    auto out=hajimu_array();
    for(auto& s:names) hajimu_array_push(&out,textValue(s));
    return out;
}
PLUGIN("hajimu_datetime",
    API("現在","now",nowMs,0),
    API("解析","parse",parseDate,3),
    API("重複解析","parse_fold",parseDate,4),
    API("書式","format",formatDate,3),
    API("ISO解析","parse_iso",parseISO,1),
    API("ISO表記","iso",isoDate,2),
    API("分解","parts",parts,2),
    API("日範囲","day_bounds",dayBounds,2),
    API("加算","add",addDate,4),
    API("差分","diff",diff,2),
    API("時差秒","offset_seconds",offset,2),
    API("夏時間","is_dst",dst,2),
    API("次の遷移","next_transition",nextChange,2),
    API("時間帯一覧","zones",zones,0))
