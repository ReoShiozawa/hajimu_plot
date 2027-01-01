// Bounded, append-only sample series. Store numbers, not rendered pixel coordinates.
// A missing sample breaks a line; adjacent pages share at most one previous endpoint.
#pragma once
#include <optional>
#include <locale>
namespace paged {
constexpr size_t maxRows=100000,maxPage=4096;
struct Field {string name,unit;double lo,hi;};
struct Sample {double x;optional<double> y;};
struct Summary {size_t valid=0;double lo=0,hi=0,sum=0;};
struct Plot {Field x,y;vector<Sample> rows;Summary summary;};
static thread_local Handles<Plot> plots;
static bool isUtf8(const string& s){
    for(size_t i=0;i<s.size();){
        const unsigned char lead=s[i++];
        if(lead<0x80) continue;
        size_t extra=lead>=0xc2 && lead<=0xdf ? 1 : lead>=0xe0 && lead<=0xef ? 2 :
                     lead>=0xf0 && lead<=0xf4 ? 3 : 0;
        if(!extra || extra>s.size()-i) return false;
        const unsigned char second=s[i];
        if((lead==0xe0 && second<0xa0) || (lead==0xed && second>0x9f) ||
           (lead==0xf0 && second<0x90) || (lead==0xf4 && second>0x8f)) return false;
        for(size_t j=0;j<extra;j++) if((static_cast<unsigned char>(s[i++])&0xc0)!=0x80) return false;
    }
    return true;
}
static Field field(const Value& v){
    check(len(v)==4,"軸は[名前,単位,最小,最大]です");
    Field f{str(at(v,0)),str(at(v,1)),num(at(v,2)),num(at(v,3))};
    check(!f.name.empty()&&f.name.size()<=128&&f.unit.size()<=64,"軸名・単位の長さが範囲外です");
    for(auto* s:{&f.name,&f.unit}){check(isUtf8(*s),"UTF-8で指定してください");
        for(unsigned char c:*s)check(c>=32,"軸ラベルに制御文字は使えません");}
    check(f.lo<f.hi&&isfinite(f.hi-f.lo),"有限で昇順の軸範囲が必要です");return f;
}
static Value create(int,Args a){
    check(plots.objects.size()<16,"系列を閉じてください");
    return plots.add({field(a[0]),field(a[1]),{},{}});
}
static Value append(int,Args a){
    auto& p=plots.get(a[0]);check(size_t(integer(a[1]))==p.rows.size(),"追加位置が古くなっています");
    int n=len(a[2]);check(n<=int(maxPage)&&p.rows.size()+size_t(n)<=maxRows,"系列またはバッチの上限です");
    vector<Sample> page;page.reserve(n);Summary next=p.summary;
    double previous=p.rows.empty()?p.x.lo:p.rows.back().x;
    for(int i=0;i<n;++i){
        auto& pair=at(a[2],i);check(len(pair)==2,"[x,y]の組が必要です");double x=num(at(pair,0));
        check(x>=previous&&x>=p.x.lo&&x<=p.x.hi,"xが逆順または固定軸の範囲外です");previous=x;
        optional<double> y;if(at(pair,1).type!=VALUE_NULL){
            y=num(at(pair,1));check(*y>=p.y.lo&&*y<=p.y.hi,"yは固定軸の範囲外です");
            if(!next.valid)next.lo=next.hi=*y;else {next.lo=min(next.lo,*y);next.hi=max(next.hi,*y);}
            ++next.valid;next.sum+=*y;check(isfinite(next.sum),"合計が有限範囲外です");
        }
        page.push_back({x,y});
    }
    // Only reserve when full; pages do not trigger a quadratic copy of preceding samples.
    if(p.rows.size()+size_t(n)>p.rows.capacity())
        p.rows.reserve(min(maxRows,max(p.rows.size()+size_t(n),max(size_t(16),2*p.rows.capacity()))));
    p.rows.insert(p.rows.end(),page.begin(),page.end());p.summary=next;return hajimu_number(p.rows.size());
}
static void push(Value& out,Value v){hajimu_array_push(&out,v);}
static Value summary(int,Args a){
    auto& p=plots.get(a[0]);auto out=hajimu_array();push(out,hajimu_number(p.rows.size()));push(out,hajimu_number(p.summary.valid));
    push(out,hajimu_number(p.rows.size()-p.summary.valid));
    for(auto v:{p.summary.lo,p.summary.hi,p.summary.sum})push(out,p.summary.valid?hajimu_number(v):hajimu_null());
    push(out,textValue(p.x.unit));push(out,textValue(p.y.unit));return out;
}
static pair<size_t,size_t> window(const Plot& p,const Value& first,const Value& count){
    size_t i=integer(first,0,int(p.rows.size())),n=integer(count,0,maxPage);
    check(n<=p.rows.size()-i,"系列の終端を超えています");return {i,i+n};
}
static Value samples(int,Args a){
    auto& p=plots.get(a[0]);auto [i,end]=window(p,a[1],a[2]);auto out=hajimu_array();
    for(;i<end;++i){auto row=hajimu_array();push(row,hajimu_number(p.rows[i].x));
        push(row,p.rows[i].y?hajimu_number(*p.rows[i].y):hajimu_null());push(out,row);}
    return out;
}
static ostringstream stream(){ostringstream s;s.imbue(locale::classic());s.precision(17);return s;}
static string labels(const Field& f){return escapeXml(f.name)+(f.unit.empty()?"":" ("+escapeXml(f.unit)+")");}
static string layer(const Plot& p,size_t i,size_t end){
    auto s=stream();
    auto x=[&](double v){return 80+480*((v-p.x.lo)/(p.x.hi-p.x.lo));};
    auto y=[&](double v){return 272-220*((v-p.y.lo)/(p.y.hi-p.y.lo));};
    s<<"<g data-layer='samples' data-first='"<<i<<"' data-end='"<<end<<"'>";
    for(;i<end;++i){
        auto& r=p.rows[i];if(!r.y)continue;
        double cx=x(r.x),cy=y(*r.y);
        if(i && p.rows[i-1].y){auto& prev=p.rows[i-1];s<<"<line data-to='"<<i<<"' x1='"<<x(prev.x)
            <<"' y1='"<<y(*prev.y)<<"' x2='"<<cx<<"' y2='"<<cy<<"' stroke='#21558a'/>";}
        s<<"<circle data-row='"<<i<<"' data-x='"<<r.x<<"' data-y='"<<*r.y<<"' cx='"<<cx<<"' cy='"<<cy
         <<"' r='2.4' fill='#164474'/>";
    }
    s<<"</g>";return s.str();
}
static string chart(const Plot& p,size_t begin,size_t end){
    auto s=stream();s<<"<svg xmlns='http://www.w3.org/2000/svg' width='640' height='348' viewBox='0 0 640 348' role='img'>"
        <<"<title>"<<labels(p.y)<<" / "<<labels(p.x)<<"</title><rect width='640' height='348' fill='white'/>"
        <<"<path d='M80 52 V272 H560' fill='none' stroke='#334155'/>"
        <<"<g fill='#26364a' font-size='13'><text x='80' y='30'>"<<labels(p.y)<<"</text>"
        <<"<text x='560' y='330' text-anchor='end'>"<<labels(p.x)<<"</text>"
        <<"<text x='72' y='55' text-anchor='end'>"<<p.y.hi<<"</text><text x='72' y='273' text-anchor='end'>"<<p.y.lo
        <<"</text><text x='80' y='295'>"<<p.x.lo<<"</text><text x='560' y='295' text-anchor='end'>"<<p.x.hi
        <<"</text></g>"<<layer(p,begin,end)<<"</svg>";return s.str();
}
static Value renderLayer(int,Args a){
    auto& p=plots.get(a[0]);auto [i,end]=window(p,a[1],a[2]);return textValue(layer(p,i,end));
}
static Value renderPage(int,Args a){
    auto& p=plots.get(a[0]);auto [i,end]=window(p,a[1],a[2]);return textValue(chart(p,i,end));
}
static Value save(int,Args a){
    auto& p=plots.get(a[0]);auto [i,end]=window(p,a[1],a[2]);string path=str(a[3]);
    auto ext=fs::u8path(path).extension().u8string();check(ext==".svg"||ext==".png","拡張子は.svg/.pngです");
    return savePlot(path,chart(p,i,end),"");
}
static Value close(int,Args a){return plots.close(a[0]);}
}
