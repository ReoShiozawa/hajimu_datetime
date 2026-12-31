#include "common.hpp"
#include <unicode/gregocal.h>
#include <unicode/smpdtfmt.h>
#include <unicode/basictz.h>
#include <regex>
#include <set>
#include <chrono>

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
static void validatePolicy(const string& policy){
    check(policy=="reject" || policy=="earlier" || policy=="later","重複時刻の指定が不正です");
}
// 同じ壁時計の値を両方のオフセットで解決し、重複時刻を検出する。
static pair<UDate,UDate> alternatives(Cal c,UErrorCode& status){
    c.setRepeatedWallTimeOption(UCAL_WALLTIME_FIRST);
    Cal last(c);
    last.setRepeatedWallTimeOption(UCAL_WALLTIME_LAST);
    auto a=c.getTime(status);
    auto b=last.getTime(status);
    if(U_FAILURE(status)) return {};
    return {valid(a),valid(b)};
}
static UDate resolve(const Cal& c,const string& policy){
    validatePolicy(policy);
    UErrorCode status=U_ZERO_ERROR;
    auto [a,b]=alternatives(c,status);
    ok(status);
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
static Cal parseWall(const string& s,const string& pattern,const string& tz){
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
    return wallTime(c,tz);
}
static UDate local(const string& s,const string& pattern,const string& tz,const string& policy){
    return resolve(parseWall(s,pattern,tz),policy);
}
static Value localCandidates(int,Args a){
    auto wall=parseWall(str(a[0]),str(a[1]),str(a[2]));
    UErrorCode status=U_ZERO_ERROR;
    auto [first,last]=alternatives(wall,status);
    // 暦日と地域は検証済み。現地で存在しない時刻だけを空配列にする。
    if(status==U_ILLEGAL_ARGUMENT_ERROR) return hajimu_array();
    ok(status);
    auto out=hajimu_array();
    hajimu_array_push(&out,hajimu_number(first));
    if(first!=last) hajimu_array_push(&out,hajimu_number(last));
    return out;
}
static Value nowMs(int,Args){return hajimu_number(floor(Cal::getNow()));}
// 経過時間専用の起点。UTC時刻やOSの日時変更とは独立。単調時計の値を日時として保存しない。
static Value steadyMs(int,Args){
    using Clock=chrono::steady_clock;
    static_assert(Clock::is_steady,"steady clock required");
    static const auto start=Clock::now();
    double elapsed=chrono::duration<double,milli>(Clock::now()-start).count();
    check(isfinite(elapsed)&&elapsed>=0,"単調時計の取得失敗");
    return hajimu_number(elapsed);
}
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
static void setMidnight(Cal& c,int y,int m,int d){
    // 深夜の欠落は次の有効時刻、重複は早い方。
    c.setLenient(true);
    c.setSkippedWallTimeOption(UCAL_WALLTIME_NEXT_VALID);
    c.setRepeatedWallTimeOption(UCAL_WALLTIME_FIRST);
    c.clear();
    c.set(y,m,d,0,0,0);
}
enum class Period { Day, Week, Month, Quarter, Year };
template<Period period> static Value bounds(int n,Args a){
    auto ms=num(a[0]);
    auto c=calendar(str(a[1]),ms);
    checkYear(c);
    int y=field(c,UCAL_YEAR),m=field(c,UCAL_MONTH),d=field(c,UCAL_DATE);
    if constexpr(period==Period::Week) d-=(field(c,UCAL_DAY_OF_WEEK)+5)%7;
    constexpr int months=period==Period::Year?12:period==Period::Quarter?3:period==Period::Month?1:0;
    if constexpr(months>0){
        int first=n==3?integer(a[2],1,12)-1:0;
        m-=(m-first+12)%months;
        d=1;
    }
    // 開始の時刻補正を終了に持ち越さず、両端を暦から求める。
    setMidnight(c,y,m,d);
    auto begin=instant(c);
    if constexpr(months>=3) checkYear(c);
    if constexpr(months>0) setMidnight(c,y,m+months,1);
    else setMidnight(c,y,m,d+(period==Period::Week?7:1));
    auto end=instant(c);
    if constexpr(months>=3) checkYear(c);
    check(begin<=ms && ms<end,period==Period::Day?"現地日の範囲を確定できません":"現地の範囲を確定できません");
    auto out=hajimu_array();
    hajimu_array_push(&out,hajimu_number(begin));
    hajimu_array_push(&out,hajimu_number(end));
    return out;
}
static set<int> holidayDays(const Value& dates){
    int count=len(dates);
    if(!count) return {};
    check(count<=4096,"休日は4096件までです");
    static const regex ymd("[0-9]{4}-[0-9]{2}-[0-9]{2}");
    auto date=calendar("UTC");
    set<int> days;
    for(int i=0;i<count;++i){
        const auto& item=at(dates,i);
        check(item.type==VALUE_STRING && item.string.byte_length==10,"休日はyyyy-MM-ddで指定してください");
        auto s=str(item);
        check(regex_match(s,ymd),"休日はyyyy-MM-ddで指定してください");
        date.clear();
        date.set(stoi(s.substr(0,4)),stoi(s.substr(5,2))-1,stoi(s.substr(8,2)),0,0,0);
        checkYear(date);
        // 瞬間ではなく現地の暦日番号で照合する。
        days.insert(field(date,UCAL_JULIAN_DAY));
    }
    return days;
}
static bool workingDay(const Cal& c,const set<int>& holidays){
    int weekday=field(c,UCAL_DAY_OF_WEEK);
    return weekday!=UCAL_SATURDAY && weekday!=UCAL_SUNDAY &&
           !holidays.count(field(c,UCAL_JULIAN_DAY));
}
static bool observedWorkingDay(const Cal& wall,Cal& localDay,const set<int>& holidays){
    if(!workingDay(wall,holidays)) return false;
    // 日付変更線の移動などで丸ごと消えた日は数えない。
    setMidnight(localDay,field(wall,UCAL_YEAR),field(wall,UCAL_MONTH),field(wall,UCAL_DATE));
    return field(localDay,UCAL_JULIAN_DAY)==field(wall,UCAL_JULIAN_DAY);
}
static Value isBusinessDay(int,Args a){
    auto c=calendar(str(a[1]),num(a[0]));
    checkYear(c);
    return hajimu_bool(workingDay(c,holidayDays(a[2])));
}
static void setLocalTime(Cal& c,UDate ms){
    UErrorCode e=U_ZERO_ERROR;
    c.setTime(valid(ms),e);
    ok(e);
    checkYear(c);
}
static int slotWidth(const Value& minutes){
    int n=integer(minutes,1,1440);
    check(1440%n==0,"間隔は1440分を割り切る値にしてください");
    return n*60000;
}
static pair<UDate,UDate> timeSlot(Cal& c,UDate ms,int width){
    setLocalTime(c,ms);
    int elapsed=field(c,UCAL_MILLISECONDS_IN_DAY)%width;
    UDate begin=ms-elapsed,end=begin+width;
    // 現地の格子を時差変更点で分割し、重複する同じ時計表示を別の枠にする。
    auto zone=dynamic_cast<const icu::BasicTimeZone*>(&c.getTimeZone());
    check(zone,"遷移を取得できません");
    icu::TimeZoneTransition change;
    if(zone->getPreviousTransition(ms,true,change)) begin=max(begin,change.getTime());
    if(zone->getNextTransition(ms,false,change)) end=min(end,change.getTime());
    return {begin,end};
}
static Value timeBucket(int n,Args a){
    auto c=calendar(str(a[2]));
    auto ms=num(a[0]);
    auto [begin,end]=timeSlot(c,ms,slotWidth(a[1]));
    if(n==4){
        auto mode=str(a[3]);
        UDate rounded=begin;
        if(mode=="ceil" || mode=="切り上げ") rounded=ms==begin?begin:end;
        else if(mode=="nearest" || mode=="四捨五入") rounded=ms-begin<end-ms?begin:end;
        else check(mode=="floor" || mode=="切り捨て","丸め方が不正です");
        setLocalTime(c,rounded);
        return hajimu_number(rounded);
    }
    setLocalTime(c,begin);
    setLocalTime(c,end);
    auto result=hajimu_array();
    hajimu_array_push(&result,hajimu_number(begin));
    hajimu_array_push(&result,hajimu_number(end));
    return result;
}
static int eventCount(const Value& rows){
    int count=len(rows);
    check(count<=16384,"集計は16384件までです");
    return count;
}
static Value bucketCounts(int,Args a){
    int count=eventCount(a[0]),width=slotWidth(a[1]);
    auto c=calendar(str(a[2]));
    map<pair<UDate,UDate>,int> totals;
    for(int i=0;i<count;++i) ++totals[timeSlot(c,num(at(a[0],i)),width)];
    if(!totals.empty()){
        setLocalTime(c,totals.begin()->first.first);
        setLocalTime(c,totals.rbegin()->first.second);
    }
    auto result=hajimu_array();
    for(const auto& [slot,total]:totals){
        auto row=hajimu_array();
        hajimu_array_push(&row,hajimu_number(slot.first));
        hajimu_array_push(&row,hajimu_number(slot.second));
        hajimu_array_push(&row,hajimu_number(total));
        hajimu_array_push(&result,row);
    }
    return result;
}
static void previousDay(Cal& c){
    // 24時間引くと夏時間で日付がずれるため、当日の開始直前を使う。
    setMidnight(c,field(c,UCAL_YEAR),field(c,UCAL_MONTH),field(c,UCAL_DATE));
    setLocalTime(c,instant(c)-1);
}
static string dateKey(Cal& c,UDate ms,int cutoff){
    setLocalTime(c,ms);
    if(field(c,UCAL_HOUR_OF_DAY)<cutoff) previousDay(c);
    ostringstream key;
    key<<setfill('0')<<setw(4)<<field(c,UCAL_YEAR)<<'-'<<setw(2)<<field(c,UCAL_MONTH)+1
       <<'-'<<setw(2)<<field(c,UCAL_DATE);
    return key.str();
}
static Value localDateKey(int,Args a){
    auto c=calendar(str(a[1]));
    return textValue(dateKey(c,num(a[0]),integer(a[2],0,23)));
}
static Value dailyCounts(int,Args a){
    int count=eventCount(a[0]),cutoff=integer(a[2],0,23);
    auto c=calendar(str(a[1]));
    map<string,int> totals;
    for(int i=0;i<count;++i) ++totals[dateKey(c,num(at(a[0],i)),cutoff)];
    auto result=hajimu_array();
    for(const auto& [key,total]:totals){
        auto row=hajimu_array();
        hajimu_array_push(&row,textValue(key));
        hajimu_array_push(&row,hajimu_number(total));
        hajimu_array_push(&result,row);
    }
    return result;
}
static int clockMinute(const Value& v,bool closing){
    check(v.type==VALUE_STRING && v.string.byte_length==5,"時刻はHH:mmで指定してください");
    auto s=str(v);
    if(closing && s=="24:00") return 1440;
    static const regex hhmm("([01][0-9]|2[0-3]):[0-5][0-9]");
    check(regex_match(s,hhmm),"時刻はHH:mmで指定してください");
    return stoi(s.substr(0,2))*60+stoi(s.substr(3));
}
static Value isBusinessTime(int,Args a){
    auto c=calendar(str(a[1]),num(a[0]));
    checkYear(c);
    int count=len(a[2]);
    check(count<=128,"営業時間は128件までです");
    auto holidays=holidayDays(a[3]);
    int weekday=(field(c,UCAL_DAY_OF_WEEK)+5)%7+1;
    int minute=field(c,UCAL_MILLISECONDS_IN_DAY)/60000;
    bool today=false;
    set<int> overnight;
    for(int i=0;i<count;++i){
        const auto& row=at(a[2],i);
        check(len(row)==3,"営業時間は[[曜日,開店,閉店],...]です");
        int day=integer(at(row,0),1,7);
        int from=clockMinute(at(row,1),false),to=clockMinute(at(row,2),true);
        check(from!=to,"開店と閉店は別の時刻にしてください");
        if(day==weekday && minute>=from && (from>to || minute<to)) today=true;
        if(from>to && minute<to) overnight.insert(day);
    }
    if(today && !holidays.count(field(c,UCAL_JULIAN_DAY))) return hajimu_bool(true);
    if(overnight.empty()) return hajimu_bool(false);
    // 深夜分も開店日の曜日と休日に従う。
    previousDay(c);
    int previous=(field(c,UCAL_DAY_OF_WEEK)+5)%7+1;
    return hajimu_bool(overnight.count(previous) && !holidays.count(field(c,UCAL_JULIAN_DAY)));
}
static Value businessDaysBetween(int,Args a){
    auto tz=str(a[2]);
    auto start=calendar(tz,num(a[0]));
    auto end=calendar(tz,num(a[1]));
    checkYear(start);
    checkYear(end);
    auto holidays=holidayDays(a[3]);
    int span=field(end,UCAL_JULIAN_DAY)-field(start,UCAL_JULIAN_DAY);
    check(abs(span)<=200000,"集計期間は20万日までです");
    auto wall=wallTime(span<0?end:start,"UTC");
    int total=0;
    UErrorCode e=U_ZERO_ERROR;
    for(int i=0;i<abs(span);++i){
        if(observedWorkingDay(wall,start,holidays)) ++total;
        wall.add(UCAL_DATE,1,e);
        ok(e);
    }
    return hajimu_number(span<0?-total:total);
}
static Value addBusinessDays(int n,Args a){
    auto tz=str(a[2]);
    auto c=calendar(tz,num(a[0]));
    auto wall=wallTime(c,"UTC");
    int amount=integer(a[1],-100000,100000);
    auto holidays=holidayDays(a[3]);
    auto policy=n==5?str(a[4]):"reject";
    validatePolicy(policy);
    if(!amount) return hajimu_number(instant(c));
    int step=amount>0?1:-1;
    UErrorCode e=U_ZERO_ERROR;
    while(amount){
        wall.add(UCAL_DATE,step,e);
        ok(e);
        checkYear(wall);
        if(observedWorkingDay(wall,c,holidays)) amount-=step;
    }
    return hajimu_number(resolve(wallTime(wall,tz),policy));
}
static UCalendarDateFields dateUnit(const string& name){
    static const map<string,UCalendarDateFields> fields={
        {"year",UCAL_YEAR},{"年",UCAL_YEAR},{"month",UCAL_MONTH},{"月",UCAL_MONTH},
        {"week",UCAL_WEEK_OF_YEAR},{"週",UCAL_WEEK_OF_YEAR},{"day",UCAL_DATE},{"日",UCAL_DATE},
        {"hour",UCAL_HOUR_OF_DAY},{"時",UCAL_HOUR_OF_DAY},{"minute",UCAL_MINUTE},{"分",UCAL_MINUTE},
        {"second",UCAL_SECOND},{"秒",UCAL_SECOND},{"ms",UCAL_MILLISECOND},{"ミリ秒",UCAL_MILLISECOND}};
    auto it=fields.find(name);
    check(it!=fields.end(),"不明な日時単位です");
    return it->second;
}
static UDate shifted(Cal c,int amount,UCalendarDateFields unit,const string& tz,const string& policy,
                     bool requireLocalYear){
    if(!amount) return instant(c);
    UErrorCode e=U_ZERO_ERROR;
    if(unit==UCAL_YEAR || unit==UCAL_MONTH || unit==UCAL_WEEK_OF_YEAR || unit==UCAL_DATE){
        // 暦の計算はUTCで行い、DSTで消えた時刻への暗黙の補正を避ける。
        auto wall=wallTime(c,"UTC");
        check(abs(amount)<=4000000,"暦の加算量が過大です");
        wall.add(unit,amount,e);
        ok(e);
        return resolve(wallTime(wall,tz),policy);
    }
    c.add(unit,amount,e);
    ok(e);
    if(requireLocalYear) checkYear(c);
    return instant(c);
}
static Value addDate(int n,Args a){
    auto unit=dateUnit(str(a[2]));
    auto tz=str(a[3]);
    auto c=calendar(tz,num(a[0]));
    int amount=integer(a[1],-2147483647);
    auto policy=n==5?str(a[4]):"reject";
    validatePolicy(policy);
    // 既存の経過時間加算はUTC範囲のみを検証する。
    if(n==5) checkYear(c);
    return hajimu_number(shifted(c,amount,unit,tz,policy,n==5));
}
static Value dateSequence(int,Args a){
    int count=integer(a[1],0,4096);
    int step=integer(a[2],-2147483647);
    check(step!=0,"間隔は0以外です");
    auto unit=dateUnit(str(a[3]));
    auto tz=str(a[4]),policy=str(a[5]);
    auto start=calendar(tz,num(a[0]));
    checkYear(start);
    validatePolicy(policy);
    check(count<2 || int64_t(abs(step))*(count-1)<=2147483647,"日時列の加算量が過大です");
    vector<UDate> values;
    // 1月31日→2月末→3月31日となるよう毎回起点から計算する。
    for(int i=0;i<count;++i) values.push_back(shifted(start,i*step,unit,tz,policy,true));
    auto result=hajimu_array();
    for(auto ms:values) hajimu_array_push(&result,hajimu_number(ms));
    return result;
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
    API("時刻丸め","round_time",timeBucket,4),
    API("時間枠","time_bucket",timeBucket,3),
    API("時間枠集計","bucket_counts",bucketCounts,3),
    API("日付キー","date_key",localDateKey,3),
    API("日別集計","daily_counts",dailyCounts,3),
    API("営業中","is_business_time",isBusinessTime,4),
    API("現在","now",nowMs,0),
    API("単調時間","monotonic_ms",steadyMs,0),
    API("解析","parse",parseDate,3),
    API("重複解析","parse_fold",parseDate,4),
    API("現地時刻候補","local_candidates",localCandidates,3),
    API("書式","format",formatDate,3),
    API("ISO解析","parse_iso",parseISO,1),
    API("ISO表記","iso",isoDate,2),
    API("分解","parts",parts,2),
    API("日範囲","day_bounds",bounds<Period::Day>,2),
    API("週範囲","week_bounds",bounds<Period::Week>,2),
    API("月範囲","month_bounds",bounds<Period::Month>,2),
    API("四半期範囲","quarter_bounds",bounds<Period::Quarter>,2),
    API("年範囲","year_bounds",bounds<Period::Year>,2),
    API("会計四半期範囲","fiscal_quarter_bounds",bounds<Period::Quarter>,3),
    API("年度範囲","fiscal_year_bounds",bounds<Period::Year>,3),
    API("営業日判定","is_business_day",isBusinessDay,3),
    API("営業日加算","add_business_days",addBusinessDays,4),
    API("営業日数","business_days_between",businessDaysBetween,4),
    API("重複営業日加算","add_business_days_fold",addBusinessDays,5),
    API("加算","add",addDate,4),
    API("重複加算","add_fold",addDate,5),
    API("日時列","date_sequence",dateSequence,6),
    API("差分","diff",diff,2),
    API("時差秒","offset_seconds",offset,2),
    API("夏時間","is_dst",dst,2),
    API("次の遷移","next_transition",nextChange,2),
    API("時間帯一覧","zones",zones,0))
