#pragma once
#include <string>

// The portrait panel has three lines for body text. #Dft can prepend a client greeting.
namespace cqyh::npc_dialog {
inline const char* Utf8(const char8_t* s){return reinterpret_cast<const char*>(s);}
inline std::string Panel(const std::string& page){
    const auto pos=page.find("<#SO:");
    auto dialog="<#D>"+page.substr(0,pos)+"<#D/>";
    if(pos!=std::string::npos)dialog+=page.substr(pos);
    return dialog;
}

inline std::string InlineBonus(std::string tip){
    for(auto pos=tip.find("<br>");pos!=std::string::npos;pos=tip.find("<br>"))
        tip.replace(pos,4,Utf8(u8"　"));
    // Do not turn physical attack or defence ranges into a single stat.
    for(auto i=tip.find(':');i!=std::string::npos;i=tip.find(':',i+2)){
        const auto end=tip.find(Utf8(u8"　"),i);
        tip.replace(i,1,tip.find('-',i)<end?" ":" +");
    }
    return tip;
}

inline std::string Legend(int step,int need,int power,const char8_t* tip,
                          const std::string& soul,int held,int cost,bool levelOK){
    using std::to_string;
    auto line=Utf8(u8"传奇之力　第")+to_string(step)+Utf8(u8"阶　需")+to_string(need)+Utf8(u8"级");
    line+="<br>"+InlineBonus(Utf8(tip))+Utf8(u8"　战力 +")+to_string(power);
    line+="<br>"+soul+" "+to_string(held)+"/"+to_string(cost);
    if(!levelOK)line+=Utf8(u8"　等级不足");
    else if(held<cost)line+=Utf8(u8"　还差 ")+to_string(cost-held)+Utf8(u8" 个");
    else line+=Utf8(u8"　材料已齐");
    return line;
}

template<class Rule>
inline std::string Upgrade(const Rule& rule){
    using std::string;
    using std::to_string;
    string tip=rule.tip;
    auto at=tip.find_last_of(' ');
    if(at!=string::npos&&at+1<tip.size()&&tip[at+1]>='0'&&tip[at+1]<='9'){
        const auto start=tip.find_last_not_of(' ',at);
        if(start!=string::npos)tip.replace(start+1,at-start," +");
    }
    auto gold=rule.gold%10000==0?to_string(rule.gold/10000)+Utf8(u8"万"):to_string(rule.gold);
    string rate=to_string(rule.prob/100);
    if(rule.prob%100)rate+="."+to_string(100+rule.prob%100).substr(1);
    return string(rule.name)+" +"+to_string(rule.level)+Utf8(u8" → +")+to_string(rule.level+1)+Utf8(u8"　")+tip+
        "<br>"+rule.costName+Utf8(u8"×")+to_string(rule.qty)+Utf8(u8"　特级装备碎片×")+to_string(rule.fragments)+
        "<br>"+gold+Utf8(u8"金币　成功率 ")+rate+Utf8(u8"%　失败保级，消耗不退");
}
}
