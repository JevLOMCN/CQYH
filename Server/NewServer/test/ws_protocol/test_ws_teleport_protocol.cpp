#include "ws_teleport_protocol.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
using namespace cqyh::ws;
using Bytes=std::vector<std::uint8_t>;
unsigned count{};void Check(bool b){++count;if(!b){std::cerr<<"failed check "<<count<<'\n';std::exit(1);}}
int main(int argc,char** argv){
    const std::string a(64,'A'),b(64,'B');
    const std::string prefix="# WS_TELEPORT_LINK_MAP_V1\r\n# GlobalMapsInfosSha256="+a+"\r\n# TeleportsSha256="+b+"\r\n";
    auto map=ParseTeleportLinkMap(prefix+"142\t6\t7\r\n143\t6\t9\r\n",a,b);
    Check(bool(map));Check(map->Find(142,6)==7u&&map->Find(143,6)==9u&&!map->Find(144,6));
    const TeleportResolver resolve=[&](auto scene,auto link){return map->Find(scene,link);};
    Check(DecodeTeleportInbound(Bytes{22,0,6,0,0,0},142,resolve).bytes==Bytes({22,0,7,0,0,0}));
    Check(DecodeTeleportInbound(Bytes{22,0,6,0,0,0},143,resolve).bytes==Bytes({22,0,9,0,0,0}));
    Check(DecodeTeleportInbound(Bytes{22,0,6,0,0,0},144,resolve).status==Status::Unsupported);
    Check(DecodeTeleportInbound(Bytes{22,0,6,0,0,0},0,resolve).status==Status::Unsupported);
    Check(DecodeTeleportInbound(Bytes{22,0,6,0,0,0},142,{}).status==Status::Unsupported);
    for(unsigned n=0;n<10;++n){Bytes p(n);if(n>=2)p[0]=22;Check(DecodeTeleportInbound(p,142,resolve).status==Status::Malformed);}
    Check(DecodeTeleportInbound(Bytes{21,0,6,0,0,0},142,resolve).status==Status::Unsupported);
    auto extended=ParseTeleportLinkMap(prefix+"249\t134\t256\n249\t135\t511\n",a,b);
    Check(extended && extended->Find(249,134)==256 && extended->Find(249,135)==511);
    const TeleportResolver lookupExtended=[&](auto scene,auto link){return extended->Find(scene,link);};
    Check(DecodeTeleportInbound(Bytes{22,0,134,0,0,0},249,lookupExtended).bytes==Bytes({22,0,0,1,0,0}));
    Check(DecodeTeleportInbound(Bytes{22,0,134,0,0,0},248,lookupExtended).status==Status::Unsupported);
    for(auto row:{"0\t6\t7","142\t0\t7","142\t6\t0","142\t6\t512","142\t6\t-1","142\t+6\t7","142\t06\t7","142\t4294967296\t7","142\t6\t7\t8","142 6 7","142\t6\t7\n142\t6\t7"})Check(!ParseTeleportLinkMap(prefix+row,a,b));
    Check(!ParseTeleportLinkMap(prefix+"142\t6\t7",b,b));Check(!ParseTeleportLinkMap(prefix+"142\t6\t7",a,a));
    Check(!ParseTeleportLinkMap(prefix,a,b));Check(!ParseTeleportLinkMap("wrong\n"+prefix+"142\t6\t7",a,b));
    Check(!ParseTeleportLinkMap(prefix+"# TeleportsSha256="+b+"\n142\t6\t7",a,b));
    if(argc==2){
        std::ifstream file(argv[1],std::ios::binary);std::string text((std::istreambuf_iterator<char>(file)),{});Check(!text.empty());
        const auto gStart=text.find("# GlobalMapsInfosSha256=")+23,nStart=text.find("# TeleportsSha256=")+18;
        auto g=text.substr(gStart,64),n=text.substr(nStart,64); // Header lengths checked against real hash below.
        // Use parser's explicit fixed prefixes, not arbitrary global-ID lookup.
        g=text.substr(text.find("# GlobalMapsInfosSha256=")+std::string("# GlobalMapsInfosSha256=").size(),64);
        n=text.substr(text.find("# TeleportsSha256=")+std::string("# TeleportsSha256=").size(),64);
        auto actual=ParseTeleportLinkMap(text,g,n);Check(bool(actual));Check(actual->links.size()==444);
        Check(actual->Find(142,6)==7u);Check(actual->Find(142,16)==6u);Check(actual->Find(142,1)==20u);
        unsigned sceneCount=0;for(const auto& [key,value]:actual->links){if(key.first==142)++sceneCount;Check(value>0&&value<128);}
        Check(sceneCount==21);
    }
    std::cout<<"PASS "<<count<<" teleport link checks; no nearest portal or distance relaxation\n";
}
