#define PACKAGE_VERSION "0.4.0"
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
static Value savePlot(const string& path,const string& svg,const string& family){
    string ext=fs::u8path(path).extension().u8string();
    for(auto& c:ext) c=char(tolower((unsigned char)c));
    if(ext!=".png"){
        if(family.empty()) return writeFile(path,svg);
        string named=svg;
        named.insert(named.find('>')," font-family='"+family+"'");
        return writeFile(path,named);
    }
    static const bool initialized=(MagickWandGenesis(),true);
    (void)initialized;
    shared_ptr<MagickWand> image(NewMagickWand(),DestroyMagickWand);
    check(bool(image),"描画領域を確保できません");
#if defined(__APPLE__)
    const char* font="/System/Library/Fonts/ヒラギノ角ゴシック W4.ttc";
#elif defined(_WIN32)
    const char* font="C:/Windows/Fonts/meiryo.ttc";
#else
    const char* font="/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc";
#endif
    if(fs::exists(fs::u8path(font))) MagickSetFont(image.get(),font);
#ifdef _WIN32
    else MagickSetFont(image.get(),"C:/Windows/Fonts/arial.ttf");
#endif
    if(!family.empty()){
        // Resolve an installed face, never a path or a user-provided font pattern.
        string name=family;
        replace(name.begin(),name.end(),' ','-');
        string face;
        for(auto suffix:{"","-Regular","-W4"}){
            string candidate=name+suffix;
            size_t count=0;
            char** matches=MagickQueryFonts(candidate.c_str(),&count);
            if(matches){
                for(size_t i=0;i<count;i++) if(candidate==matches[i]) face=candidate;
                MagickRelinquishMemory(matches);
            }
            if(!face.empty()) break;
        }
        check(!face.empty() && MagickSetFont(image.get(),face.c_str()),"フォントがありません / unavailable PNG font");
    }
    // MSVG resets circle geometry on nested titles and inherits transparent strokes.
    string raster;
    raster.reserve(svg.size());
    size_t begin=0;
    for(;;){
        auto pos=svg.find("<title>",begin);
        raster.append(svg,begin,pos-begin);
        if(pos==string::npos) break;
        auto end=svg.find("</title>",pos);
        check(end!=string::npos,"SVG title");
        begin=end+8;
    }
    if(!MagickReadImageBlob(image.get(),raster.data(),raster.size())){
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
    bool logarithmic=false;
    double ratio(double x)const{
        if(lo==hi) return .5;
        return logarithmic?(log10(x)-log10(lo))/(log10(hi)-log10(lo)):(x-lo)/(hi-lo);
    }
    double tick(double t)const{
        if(t==0 || lo==hi) return lo;
        if(t==1) return hi;
        return logarithmic?pow(10,log10(lo)+(log10(hi)-log10(lo))*t):lo+(hi-lo)*t;
    }
    int intervals()const{
        if(lo==hi) return 0;
        if(logarithmic){
            double decades=log10(hi)-log10(lo);
            if(decades>=1 && decades<=7 && abs(decades-round(decades))<1e-10) return int(round(decades));
        }
        return 5;
    }
    void configure(const Series& bounds,bool logScale){
        if(!bounds.empty()){
            check(bounds.size()==2 && bounds[0]<bounds[1] && bounds[0]<=lo && hi<=bounds[1],
                  "軸範囲が不正 / range must contain data");
            lo=bounds[0]; hi=bounds[1];
        }
        logarithmic=logScale;
        if(logScale) check(lo>0 && (lo==hi || log10(lo)<log10(hi)),"対数軸は正の値のみ / invalid log axis");
        else check(isfinite(hi-lo),"軸範囲超過 / range overflow");
    }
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
static void drawBox(ostringstream& svg,Series& values,const string& name,const string& color,
                    double x,double w,int height,const Axis& axis){
    sort(values.begin(),values.end());
    auto quantile=[&](double p){
        double index=(values.size()-1)*p;
        size_t i=size_t(index);
        return values[i]+(values[size_t(ceil(index))]-values[i])*(index-i);
    };
    double q1=quantile(.25),median=quantile(.5),q3=quantile(.75),fence=1.5*(q3-q1);
    double low=*lower_bound(values.begin(),values.end(),q1-fence);
    double high=*prev(upper_bound(values.begin(),values.end(),q3+fence));
    auto y=[&](double v){return height-60-(height-180)*axis.ratio(v);};
    svg<<"<text x='"<<x<<"' y='"<<height-34<<"' text-anchor='middle'>"<<name<<"</text>"
       <<"<path d='M"<<x<<" "<<y(high)<<"V"<<y(low)<<"M"<<x-w/2<<" "<<y(low)<<"h"<<w
       <<"M"<<x-w/2<<" "<<y(high)<<"h"<<w<<"' stroke='"<<color<<"' stroke-opacity='1' fill='none'/>"
       <<"<rect class='box' x='"<<x-w<<"' y='"<<y(q3)<<"' width='"<<2*w<<"' height='"<<y(q1)-y(q3)
       <<"' fill='"<<color<<"'><title>"<<low<<" / "<<q1<<" / "<<median<<" / "<<q3<<" / "<<high<<"</title></rect>"
       <<"<path d='M"<<x-w<<" "<<y(median)<<"h"<<2*w<<"' stroke='#171923' stroke-opacity='1' stroke-width='3'/>";
    for(double v:values) if(v<low || v>high)
        svg<<"<circle class='outlier' cx='"<<x<<"' cy='"<<y(v)<<"' r='3' fill='"<<color<<"'><title>"<<v<<"</title></circle>";
}
static void drawHeat(ostringstream& svg,const vector<Series>& data,const vector<string>& rows,
                     const vector<string>& cols,int span,int height,const Axis& scale){
    int nr=data.size(),nc=data.front().size();
    double w=double(span)/nc,h=double(height-180)/nr;
    auto color=[](double t){
        ostringstream c;
        c<<"rgb("<<int(240-219*t)<<","<<int(248-158*t)<<","<<int(230-110*t)<<")";
        return c.str();
    };
    for(int i=0;i<100;i++)
        svg<<"<rect x='"<<95+2*i<<"' y='46' width='2' height='12' fill='"<<color(i/99.)<<"'/>";
    svg<<"<text x='95' y='75'>"<<scale.lo<<"</text><text x='295' y='75' text-anchor='end'>"<<scale.hi<<"</text>";
    for(int j=0;j<nc;j+=max(1,int(ceil(60/w))))
        svg<<"<text x='"<<95+(j+.5)*w<<"' y='"<<height-34<<"' text-anchor='middle'>"
           <<(cols.empty()?to_string(j+1):cols[j])<<"</text>";
    for(int i=0;i<nr;i++){
        if(i%max(1,int(ceil(18/h)))==0)
            svg<<"<text x='88' y='"<<124+(i+.5)*h<<"' text-anchor='end'>"<<rows[i]<<"</text>";
        for(int j=0;j<nc;j++){
            double v=data[i][j],t=scale.ratio(v);
            svg<<"<rect class='cell' x='"<<95+j*w<<"' y='"<<120+i*h<<"' width='"<<w<<"' height='"<<h
               <<"' fill='"<<color(t)<<"'><title>"<<v<<"</title></rect>";
            if(w>=90 && h>=22)
                svg<<"<text x='"<<95+(j+.5)*w<<"' y='"<<124+(i+.5)*h<<"' text-anchor='middle' fill='"
                   <<(t>.62?"white":"black")<<"'>"<<numberLabel(v,4)<<"</text>";
        }
    }
}
enum Mode {Bar,Line,Scatter,Histogram,Multi,Chart,Stack,Heat,Box,Frame};

static void readFrame(const Value& table,const Value& xName,const Value& yNames,Mode mode,
                      vector<Series>& data,vector<string>& labels,Series& xs,vector<string>& categories){
    int rows=len(table)-1;
    check(rows>=1 && rows<=(mode==Heat?256:100000),"データ行数不正 / invalid frame size");
    auto& header=at(table,0);
    int width=len(header);
    map<string,int> columns;
    for(int i=0;i<width;i++){
        string name=str(at(header,i));
        check(!name.empty() && columns.emplace(name,i).second,"空または重複見出し / invalid header");
    }
    auto column=[&](const string& name){
        auto it=columns.find(name);
        check(it!=columns.end(),"列がありません / unknown column: "+name);
        return it->second;
    };
    string x=str(xName);
    int xi=x.empty()?-1:column(x);
    check(mode!=Box || xi<0,"箱ひげ図のXは空文字 / boxplot requires empty X");
    bool single=yNames.type==VALUE_STRING;
    int count=single?1:len(yNames);
    check(count>=1 && count<=(mode==Heat?256:6),"系列数不正 / invalid Y count");
    vector<int> indices;
    for(int i=0;i<count;i++){
        string name=str(single?yNames:at(yNames,i));
        int index=column(name);
        check(find(indices.begin(),indices.end(),index)==indices.end(),"重複列 / duplicate Y");
        indices.push_back(index);
        labels.push_back(escapeXml(name));
        data.emplace_back();
        data.back().reserve(rows);
    }
    bool numericX=false;
    for(int r=1;r<=rows;r++){
        auto& row=at(table,r);
        check(len(row)==width,"行幅不一致 / ragged frame");
        if(xi>=0){
            auto& key=at(row,xi);
            if(r==1) numericX=key.type==VALUE_NUMBER;
            if(numericX && (mode==Line || mode==Scatter)) xs.push_back(num(key));
            else if(numericX) categories.push_back(numberLabel(num(key),numeric_limits<double>::max_digits10));
            else categories.push_back(escapeXml(str(key)));
        }
        for(int i=0;i<count;i++) data[i].push_back(num(at(row,indices[i])));
    }
}
template<Mode initial> static Value render(int argc,Args a){
    Mode mode=initial;
    const bool frame=initial==Frame;
    const bool custom=initial==Chart || frame;
    string family;
    int fontSize=13;
    int width=920,height=460,stroke=2,radius=3;
    vector<string> palette={"#007b78","#c54824","#414eae","#92720a","#943673","#42752a"};
    vector<string> categories;
    string xlabel,ylabel;
    vector<Series> data;
    vector<string> labels;
    Series xs,xrange,yrange;
    vector<Series> errors;
    bool logX=false,logY=false;
    string title;
    if(mode==Multi || custom){
        if(custom){
            string kind=str(a[frame?1:0]);
            if(kind=="bar" || kind=="棒") mode=Bar;
            else if(kind=="stacked" || kind=="積み上げ") mode=Stack;
            else if(kind=="line" || kind=="折れ線") mode=Line;
            else if(kind=="scatter" || kind=="散布図") mode=Scatter;
            else if(kind=="heatmap" || kind=="ヒートマップ") mode=Heat;
            else if(kind=="boxplot" || kind=="箱ひげ図") mode=Box;
            else throw runtime_error("未知のグラフ形式 / unknown chart type");
        }
        if(frame) readFrame(a[0],a[2],a[3],mode,data,labels,xs,categories);
        else {
            auto& sets=a[custom?1:0];
            check(len(sets)>=1 && len(sets)<=(mode==Heat?256:6),"系列数超過 / invalid row count");
            for(int i=0;i<len(sets);i++){
                auto& pair=at(sets,i);
                check(len(pair)==2,"[系列名,値配列]を指定してください");
                labels.push_back(escapeXml(str(at(pair,0))));
                data.push_back(numbers(at(pair,1)));
                if(mode==Heat) check(data.back().size()<=256,"最大256列 / max 256 columns");
                if(mode!=Box) check(data.back().size()==data.front().size(),"系列長が一致しません");
            }
        }
        if(!custom) title=escapeXml(str(a[1]));
        else {
            auto& opts=a[frame?4:2];
            for(int i=0;i<len(opts);i++){
                auto& pair=at(opts,i);
                check(len(pair)==2,"[key,value] が必要です");
                string k=str(at(pair,0));
                auto& value=at(pair,1);
                if(frame) check(k!="x" && k!="横座標" && k!="labels" && k!="項目","X列を使用 / use X column");
                if(k=="font" || k=="フォント"){
                    family=str(value);
                    check(!family.empty() && family.size()<=128 && family.find_first_not_of(' ')!=string::npos,
                          "フォント名不正 / invalid font");
                    for(unsigned char c:family)
                        check(c>=128 || isalnum(c) || c==' ' || c=='-' || c=='_', "フォント名不正 / invalid font");
                }
                else if(k=="font_size" || k=="文字サイズ") fontSize=integer(value,9,16);
                else if(k=="title" || k=="表題") title=escapeXml(str(value));
                else if(k=="xlabel" || k=="横軸") xlabel=escapeXml(str(value));
                else if(k=="ylabel" || k=="縦軸") ylabel=escapeXml(str(value));
                else if(k=="width" || k=="幅") width=integer(value,640,4096);
                else if(k=="height" || k=="高さ") height=integer(value,360,4096);
                else if(k=="stroke" || k=="線幅") stroke=integer(value,1,12);
                else if(k=="radius" || k=="半径") radius=integer(value,0,12);
                else if(k=="x" || k=="横座標") xs=numbers(value);
                else if(k=="xrange" || k=="横範囲") xrange=numbers(value);
                else if(k=="yrange" || k=="縦範囲") yrange=numbers(value);
                else if(k=="xscale" || k=="横尺度" || k=="yscale" || k=="縦尺度"){
                    string scale=str(value);
                    bool log=scale=="log" || scale=="対数";
                    check(log || scale=="linear" || scale=="線形","尺度不正 / invalid scale");
                    (k=="xscale" || k=="横尺度"?logX:logY)=log;
                } else if(k=="errors" || k=="誤差"){
                    check(len(value)==int(data.size()) && (mode==Line || mode==Scatter || mode==Bar),"誤差の系列数・種類不正 / invalid errors");
                    errors.clear();
                    for(int j=0;j<len(value);j++){
                        errors.push_back(numbers(at(value,j)));
                        check(errors.back().size()==data[j].size(),"誤差の個数不一致 / error count");
                        for(double e:errors.back()) check(e>=0,"負の誤差 / negative error");
                    }
                }
                else if(k=="labels" || k=="項目"){
                    check(len(value)==int(data.front().size()),"項目数不一致 / label count");
                    categories.clear();
                    for(int j=0;j<len(value);j++) categories.push_back(escapeXml(str(at(value,j))));
                } else if(k=="colors" || k=="配色"){
                    check(mode!=Heat && len(value)==int(data.size()),"系列ごとに1色 / one color per series");
                    for(int j=0;j<len(value);j++){
                        string c=str(at(value,j));
                        check(c.size()==7 && c[0]=='#' && c.find_first_not_of("0123456789abcdefABCDEF",1)==string::npos,"色は #RRGGBB");
                        palette[j]=c;
                    }
                } else throw runtime_error("未知の設定 / unknown option");
            }
            if(logX || !xrange.empty()) check((mode==Line || mode==Scatter) && categories.empty(),"横軸は数値のみ / numeric X required");
            if(logY) check(mode==Line || mode==Scatter || mode==Box,"対数軸非対応 / incompatible log axis");
            if(mode==Heat) check(yrange.empty(),"ヒートマップはカテゴリ軸 / categorical heatmap");
            if(mode==Box) check(categories.empty(),"箱ひげ図は系列名を使用 / use series names");
            if(mode==Scatter) check(radius>0 && categories.empty(),"散布図は半径必須・項目不可 / invalid scatter options");
            if(!xs.empty()) check((mode==Line || mode==Scatter) && xs.size()==data[0].size() && categories.empty(),"横座標不正 / invalid X");
        }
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
    bool continuous=mode==Scatter || (mode==Line && (!xs.empty() || logX || !xrange.empty()));
    if(xs.empty()) for(int i=0;i<n;i++) xs.push_back(i+1);
    Axis horizontal{xs.front(),xs.front()},vertical{0,0};
    for(double v:xs) horizontal.include(v);
    if(mode==Box || mode==Heat || logY || (!yrange.empty() && (mode==Line || mode==Scatter)))
        vertical={data[0][0],data[0][0]};
    for(size_t j=0;j<data.size();j++) for(size_t i=0;i<data[j].size();i++){
        double e=errors.empty()?0:errors[j][i];
        vertical.include(data[j][i]-e);
        vertical.include(data[j][i]+e);
    }
    if(mode==Stack){
        for(int i=0;i<n;i++){
            double pos=0,neg=0;
            for(auto& set:data) (set[i]<0?neg:pos)+=set[i];
            vertical.include(pos);
            vertical.include(neg);
        }
    }
    if(initial==Scatter && argc==6){
        title=escapeXml(str(a[2]));
        xlabel=escapeXml(str(a[3]));
        ylabel=escapeXml(str(a[4]));
        vertical={data[0][0],data[0][0]};
        for(double v:data[0]) vertical.include(v);
    }
    horizontal.configure(xrange,logX);
    vertical.configure(yrange,logY);
    if(!logY && mode!=Heat && vertical.hi==vertical.lo){
        if(vertical.lo!=0) vertical.include(0);
        else vertical.hi=1;
    }
    int top=custom?120:100,span=width-160;
    auto y=[&](double v){return height-60-(height-60-top)*vertical.ratio(v);};
    auto x=[&](int i){return 95+span*(continuous?horizontal.ratio(xs[i]):(i+.5)/n);};
    ostringstream svg;
    svg<<"<svg xmlns='http://www.w3.org/2000/svg' width='"<<width<<"' height='"<<height<<"' font-size='"<<fontSize<<"'>"
       <<"<rect width='100%' height='100%' fill='white'/><text x='"<<width/2<<"' y='28' text-anchor='middle' font-size='"<<fontSize+7<<"'>"<<title<<"</text>";
    svg<<"<text x='"<<width/2<<"' y='"<<height-10<<"' text-anchor='middle'>"<<xlabel<<"</text>"
       <<"<text x='95' y='"<<top-21<<"'>"<<ylabel<<"</text>";
    if(mode==Heat){
        drawHeat(svg,data,labels,categories,span,height,vertical);
        return savePlot(str(a[argc-1]),svg.str()+"</svg>",family);
    }
    vector<double> yticks;
    int steps=vertical.intervals();
    for(int i=0;i<=steps;i++) yticks.push_back(vertical.tick(1-double(i)/max(1,steps)));
    int ydigits=tickPrecision(yticks);
    for(int i=0;i<=steps;i++){
        if(i && yticks[i]==yticks[i-1]) continue;
        double h=y(yticks[i]);
        svg<<"<path d='M95 "<<h<<"H"<<95+span<<"' stroke='#ddd' stroke-opacity='1' fill='none'/><text x='88' y='"<<h+4<<"' text-anchor='end'>"
           <<numberLabel(yticks[i],ydigits)<<"</text>";
    }
    if(mode==Box){
        for(size_t j=0;j<data.size();j++)
            drawBox(svg,data[j],labels[j],palette[j],95+span*(j+.5)/data.size(),min(40.,span*.32/data.size()),height,vertical);
        return savePlot(str(a[argc-1]),svg.str()+"</svg>",family);
    }
    for(int i=0;i<n;i+=max(1,(n+7)/8)){
        if(!continuous) svg<<"<text x='"<<x(i)<<"' y='"<<height-34<<"' text-anchor='middle'>"<<(categories.empty()?numberLabel(xs[i],6):categories[i])<<"</text>";
    }
    if(continuous){
        int ticks=horizontal.intervals()+1;
        vector<double> xticks;
        for(int i=0;i<ticks;i++) xticks.push_back(horizontal.tick(double(i)/max(1,ticks-1)));
        int digits=tickPrecision(xticks);
        for(int i=0;i<ticks;i++){
            double tick=xticks[i];
            if(i && tick==xticks[i-1]) continue;
            svg<<"<text x='"<<95+span*horizontal.ratio(tick)<<"' y='"<<height-34<<"' text-anchor='middle'>"<<numberLabel(tick,digits)<<"</text>";
        }
    }
    if(vertical.lo<=0 && vertical.hi>=0) svg<<setprecision(8)<<"<path d='M95 "<<y(0)<<"H"<<95+span<<"' stroke='#536473' stroke-opacity='1' fill='none'/>";
    Series positive(n),negative(n);
    bool bars=mode==Bar || mode==Histogram || mode==Stack;
    for(size_t j=0;j<data.size();j++){
        auto color=palette[j];
        if(mode==Multi || custom) svg<<"<text fill='"<<color<<"' x='"<<95+(span+20)/3*(j%3)<<"' y='"<<56+20*(j/3)<<"'>"<<labels[j]<<"</text>";
        auto errorBar=[&](int i,double px){
            if(errors.empty() || errors[j][i]==0) return;
            double high=y(data[j][i]+errors[j][i]),low=y(data[j][i]-errors[j][i]);
            svg<<"<path class='error' d='M"<<px<<" "<<high<<"V"<<low<<"M"<<px-5<<" "<<high
               <<"h10M"<<px-5<<" "<<low<<"h10' fill='none' stroke='#20232a' stroke-opacity='1' stroke-width='1.5'/>";
        };
        ostringstream points;
        points<<setprecision(8);
        for(int i=0;i<n;i++){
            double v=data[j][i],px=x(i),py=y(v);
            if(bars){
                double w=span*(mode==Histogram?1.:600./760)/n,base=y(0);
                if(mode==Stack){
                    double& total=v<0?negative[i]:positive[i];
                    base=y(total);
                    total+=v;
                    py=y(total);
                } else if(mode==Bar){
                    w/=data.size();
                    px+=w*(j+0.5-data.size()/2.);
                }
                svg<<"<rect x='"<<px-w/2<<"' y='"<<min(py,base)<<"' width='"<<w<<"' height='"<<abs(base-py)<<"'";
            } else {
                errorBar(i,px);
                if(mode!=Scatter) points<<px<<","<<py<<" ";
                if((n>300 || !radius) && mode!=Scatter && n>1) continue;
                svg<<"<circle cx='"<<px<<"' cy='"<<py<<"' r='"<<max(radius,1)<<"'";
            }
            svg<<" fill='"<<color<<"'><title>"<<xs[i]<<": "<<v<<"</title>"<<(bars?"</rect>":"</circle>");
            if(bars) errorBar(i,px);
        }
        if(mode==Line || mode==Multi) svg<<"<polyline points='"<<points.str()<<"' fill='none' stroke='"<<color<<"' stroke-opacity='1' stroke-width='"<<stroke<<"'/>";
    }
    return savePlot(str(a[argc-1]),svg.str()+"</svg>",family);
}
#include "paged.hpp"
PLUGIN("hajimu_plot",
       API("計測系列を作成","series_create",paged::create,2),API("計測系列に追加","series_append",paged::append,3),
       API("系列統計","series_summary",paged::summary,1),API("系列原値","series_samples",paged::samples,3),
       API("系列描画差分","series_layer",paged::renderLayer,3),API("系列SVG","series_svg",paged::renderPage,3),
       API("系列図を保存","series_save",paged::save,4),API("系列を閉じる","series_close",paged::close,1),API("棒","bar",render<Bar>,2),API("折れ線","line",render<Line>,2),
       API("散布図","scatter",render<Scatter>,3),API("度数分布","histogram",render<Histogram>,3),
       API("軸付き散布図","scatter_axes",render<Scatter>,6),
       API("表グラフ","chart_frame",render<Frame>,6),
       API("グラフ","chart",render<Chart>,4),API("複数系列","series",render<Multi>,3))
