#pragma once
#include <filesystem>
#include "files.hpp"
namespace fs=std::filesystem;

// 同じファイルシステム上で書き込みと同期を済ませ、最後に公開する。
class Output {
    string path,tmp;
    int fd;
public:
    explicit Output(string dest):path(dest),tmp((fs::u8path(path).parent_path()/".hjp-XXXXXX").u8string()),fd(createTemp(tmp)){
        check(fd>=0,"一時ファイル作成失敗");
    }
    Output(const Output&)=delete;
    ~Output(){
        if(fd>=0) ::close(fd);
        if(!tmp.empty()) removeTemp(tmp);
    }
    int descriptor()const{return fd;}
    void append(const char* data,size_t size){
        while(size){
            auto n=::write(fd,data,min(size,size_t(1048576)));
            if(n<0 && errno==EINTR) continue;
            if(n<=0) throw runtime_error("書き込み失敗");
            data+=n;
            size-=n;
        }
    }
    Value finish(bool replace=true){
        check(syncTemp(fd)==0,"同期失敗");
        int rc=::close(fd);
        fd=-1;
        check(!rc && publishTemp(tmp,path,replace),"保存先を確認してください");
        if(!replace) removeTemp(tmp);
        tmp.clear();
        return hajimu_bool(true);
    }
};
[[maybe_unused]] static Value writeFile(const string& path,const string& data){
    Output out(path);
    out.append(data.data(),data.size());
    return out.finish();
}
[[maybe_unused]] static string escapeXml(const string& s){
    string result;
    for(size_t i=0;i<s.size();i++){
        unsigned char c=s[i];
        if(c=='<') result+="&lt;";
        else if(c=='>') result+="&gt;";
        else if(c=='&') result+="&amp;";
        else if(c=='"') result+="&quot;";
        // 属性内の空白は XML 読み込み時に正規化されるので文字参照にする。
        else if(c==9) result+="&#9;";
        else if(c==10) result+="&#10;";
        else if(c==13) result+="&#13;";
        // U+FFFE/U+FFFF は正しい UTF-8 でも XML 1.0 の文字ではない。
        else if(i+2<s.size() && c==0xEF && (unsigned char)s[i+1]==0xBF &&
                (unsigned char)s[i+2]>=0xBE && (unsigned char)s[i+2]<=0xBF){
            result+="\xEF\xBF\xBD"; i+=2;
        } else if(c>=32) result+=c;
    }
    return result;
}
