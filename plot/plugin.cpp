#define PACKAGE_VERSION "0.3.2"
#include "common.hpp"
#include "output.hpp"
#include <limits>
#include <cctype>

#if __has_include(<MagickWand/MagickWand.h>)
#include <MagickWand/MagickWand.h>
#else
#include <wand/MagickWand.h>
#endif

// 外部SVGは受け付けず、エスケープ済みの自前の描画結果だけを変換する。
static Value savePlot(const string& path,const string& svg){
    string ext=fs::u8path(path).extension().u8string();
    for(auto& c:ext) c=char(tolower((unsigned char)c));
    if(ext!=".png") return writeFile(path,svg);
    static const bool initialized=(MagickWandGenesis(),true);
    (void)initialized;
    shared_ptr<MagickWand> image(NewMagickWand(),DestroyMagickWand);
    check(bool(image),"描画領域を確保できません");
#ifdef _WIN32
    MagickSetFont(image.get(),"C:/Windows/Fonts/arial.ttf");
#endif
    if(!MagickReadImageBlob(image.get(),svg.data(),svg.size())){
        ExceptionType severity;
        unique_ptr<char,decltype(&MagickRelinquishMemory)> msg(
            MagickGetException(image.get(),&severity),MagickRelinquishMemory);
        throw runtime_error(string("PNG描画に失敗: ")+(msg?msg.get():"unknown"));
    }
    check(MagickSetImageFormat(image.get(),"PNG"),"PNG形式を利用できません");
    size_t n=0;
    unique_ptr<unsigned char,decltype(&MagickRelinquishMemory)> data(
        MagickGetImageBlob(image.get(),&n),MagickRelinquishMemory);
    check(data && n,"PNG変換失敗");
    Output dest(path);
    dest.append((const char*)data.get(),n);
    return dest.finish();
}
using Series=vector<double>;
static Series numbers(const Value& v){
    int n=len(v);
    check(n>0 && n<=100000,"1〜100000件を指定してください");
    Series data;
    for(int i=0;i<n;i++) data.push_back(num(at(v,i)));
    return data;
}
struct Axis {
    double lo,hi;
    double ratio(double x)const{return lo==hi?0.5:(x-lo)/(hi-lo);}
    void include(double x){
        lo=min(lo,x);hi=max(hi,x);
        if(!isfinite(hi-lo)) throw runtime_error("描画範囲が大きすぎます");
    }
};
// 同じ軸で異なる値が同じ見た目にならない最短の有効桁数を選ぶ。
static string numberLabel(double x,int digits){
    ostringstream text;
    text<<setprecision(digits)<<(x==0?0:x);
    return text.str();
}
static int tickPrecision(const vector<double>& ticks){
    for(int digits=4;digits<numeric_limits<double>::max_digits10;digits++){
        bool distinct=true;
        for(size_t i=1;i<ticks.size();i++)
            if(ticks[i-1]!=ticks[i] && numberLabel(ticks[i-1],digits)==numberLabel(ticks[i],digits)){
                distinct=false;break;
            }
        if(distinct) return digits;
    }
    return numeric_limits<double>::max_digits10;
}
enum Mode {Bar,Line,Scatter,Histogram,Multi};
template<Mode mode> static Value render(int argc,Args a){
    vector<Series> data;
    vector<string> labels;
    Series xs;
    string title;
    if(mode==Multi){
        check(len(a[0])>=1 && len(a[0])<=6,"系列は1〜6組です");
        for(int i=0;i<len(a[0]);i++){
            auto& pair=at(a[0],i);
            check(len(pair)==2,"[系列名,値配列]を指定してください");
            labels.push_back(escapeXml(str(at(pair,0))));
            data.push_back(numbers(at(pair,1)));
            check(data.back().size()==data.front().size(),"系列長が一致しません");
        }
        title=escapeXml(str(a[1]));
    } else if(mode==Scatter){
        xs=numbers(a[0]);
        data.push_back(numbers(a[1]));
        check(xs.size()==data[0].size(),"XYの長さが一致しません");
    } else if(mode==Histogram){
        auto values=numbers(a[0]);
        int bins=integer(a[1],1,256);
        Axis limits{values[0],values[0]};
        for(auto v:values) limits.include(v);
        if(limits.lo==limits.hi) bins=1; // 同じ値だけなら一つの階級で示す。
        Series counts(bins);
        for(auto v:values) counts[min(bins-1,int(limits.ratio(v)*bins))]++;
        for(int i=0;i<bins;i++) xs.push_back(limits.lo+(limits.hi-limits.lo)*((i+.5)/bins));
        data.push_back(counts);
    } else data.push_back(numbers(a[0]));
    int n=data[0].size();
    if(xs.empty()) for(int i=0;i<n;i++) xs.push_back(i+1);
    Axis horizontal{xs.front(),xs.front()},vertical{0,0};
    for(double v:xs) horizontal.include(v);
    for(auto& set:data) for(double v:set) vertical.include(v);
    string xlabel,ylabel;
    if(argc==6){
        title=escapeXml(str(a[2]));
        xlabel=escapeXml(str(a[3]));
        ylabel=escapeXml(str(a[4]));
        vertical={data[0][0],data[0][0]};
        for(double v:data[0]) vertical.include(v);
    }
    if(vertical.hi==vertical.lo && vertical.lo!=0) vertical.include(0);
    if(vertical.hi==vertical.lo) vertical.hi=1;
    auto y=[&](double v){return 400-300*vertical.ratio(v);};
    auto x=[&](int i){return 95+760*(mode==Scatter?horizontal.ratio(xs[i]):(i+.5)/n);};
    ostringstream svg;
    svg<<"<svg xmlns='http://www.w3.org/2000/svg' width='920' height='460' font-size='13'>"
       <<"<rect width='100%' height='100%' fill='white'/><text x='460' y='28' text-anchor='middle' font-size='20'>"<<title<<"</text>";
    svg<<"<text x='460' y='450' text-anchor='middle'>"<<xlabel<<"</text>"
       <<"<text x='95' y='79'>"<<ylabel<<"</text>";
    vector<double> yticks;
    for(int i=0;i<=5;i++) yticks.push_back(vertical.hi-(vertical.hi-vertical.lo)*(i/5.0));
    int ydigits=tickPrecision(yticks);
    for(int i=0;i<=5;i++){
        if(i && yticks[i]==yticks[i-1]) continue;
        double h=y(yticks[i]);
        svg<<"<path d='M95 "<<h<<"H855' stroke='#ddd'/><text x='88' y='"<<h+4<<"' text-anchor='end'>"
           <<numberLabel(yticks[i],ydigits)<<"</text>";
    }
    for(int i=0;i<n;i+=max(1,(n+7)/8)){
        if(mode!=Scatter) svg<<"<text x='"<<x(i)<<"' y='426' text-anchor='middle'>"<<xs[i]<<"</text>";
    }
    if(mode==Scatter){
        int ticks=horizontal.lo==horizontal.hi?1:6;
        vector<double> xticks;
        for(int i=0;i<ticks;i++) xticks.push_back(horizontal.lo+(horizontal.hi-horizontal.lo)*(i/5.0));
        int digits=tickPrecision(xticks);
        for(int i=0;i<ticks;i++){
            double tick=xticks[i];
            if(i && tick==xticks[i-1]) continue;
            svg<<"<text x='"<<95+760*horizontal.ratio(tick)<<"' y='426' text-anchor='middle'>"<<numberLabel(tick,digits)<<"</text>";
        }
    }
    if(vertical.lo<=0 && vertical.hi>=0) svg<<setprecision(8)<<"<path d='M95 "<<y(0)<<"H855' stroke='#536473'/>";
    const char* palette[]={"#007b78","#c54824","#414eae","#92720a","#943673","#42752a"};
    for(size_t j=0;j<data.size();j++){
        auto color=palette[j];
        if(mode==Multi) svg<<"<text fill='"<<color<<"' x='"<<95+260*(j%3)<<"' y='"<<56+20*(j/3)<<"'>"<<labels[j]<<"</text>";
        ostringstream points;
        points<<setprecision(8);
        for(int i=0;i<n;i++){
            double v=data[j][i],px=x(i),py=y(v);
            if(mode==Bar || mode==Histogram){
                double w=(mode==Bar?600.:760.)/n;
                svg<<"<rect x='"<<px-w/2<<"' y='"<<min(py,y(0))<<"' width='"<<w<<"' height='"<<abs(y(0)-py)<<"'";
            } else {
                if(mode!=Scatter) points<<px<<","<<py<<" ";
                if(n>300 && mode!=Scatter) continue;
                svg<<"<circle cx='"<<px<<"' cy='"<<py<<"' r='3'";
            }
            svg<<" fill='"<<color<<"'><title>"<<xs[i]<<": "<<v<<"</title>"<<(mode==Bar||mode==Histogram?"</rect>":"</circle>");
        }
        if(mode==Line || mode==Multi) svg<<"<polyline points='"<<points.str()<<"' fill='none' stroke='"<<color<<"' stroke-width='2'/>";
    }
    return savePlot(str(a[argc-1]),svg.str()+"</svg>");
}
PLUGIN("hajimu_plot",API("棒","bar",render<Bar>,2),API("折れ線","line",render<Line>,2),
       API("散布図","scatter",render<Scatter>,3),API("度数分布","histogram",render<Histogram>,3),
       API("軸付き散布図","scatter_axes",render<Scatter>,6),
       API("複数系列","series",render<Multi>,3))
