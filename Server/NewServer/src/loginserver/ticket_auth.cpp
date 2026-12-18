#include "stdafx.h"
#include "ticket_auth.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <memory>
#include <vector>

namespace {
struct CloseHttp { void operator()(void* h) const { if(h) WinHttpCloseHandle(h); } };
using Http = std::unique_ptr<void, CloseHttp>;
std::string Encode(const char* value) {
    const char* hex="0123456789ABCDEF"; std::string result;
    for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value); *p; ++p) {
        if((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='_'||*p=='-') result+=*p;
        else {result+='%';result+=hex[*p>>4];result+=hex[*p&15];}
    } return result;
}
std::wstring Wide(const std::string& s) {return std::wstring(s.begin(),s.end());}
bool Post(const std::string& host,int port,const char* path,const std::string& key,const std::string& body,std::string& reply) {
    Http session(WinHttpOpen(L"CQYH-Auth/1",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0));
    if(!session) return false;
    WinHttpSetTimeouts(session.get(),500,500,1500,2000);
    Http connection(WinHttpConnect(session.get(),Wide(host).c_str(),static_cast<INTERNET_PORT>(port),0));
    if(!connection) return false;
    Http request(WinHttpOpenRequest(connection.get(),L"POST",Wide(path).c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0));
    if(!request) return false;
    DWORD disable=WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(request.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable));
    auto headers=Wide("Content-Type: application/x-www-form-urlencoded\r\nX-Backend-Key: "+key+"\r\n");
    if(!WinHttpSendRequest(request.get(),headers.c_str(),static_cast<DWORD>(headers.size()),
        const_cast<char*>(body.data()),static_cast<DWORD>(body.size()),static_cast<DWORD>(body.size()),0)
        ||!WinHttpReceiveResponse(request.get(),nullptr)) return false;
    DWORD status=0,size=sizeof(status);
    if(!WinHttpQueryHeaders(request.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)||status!=200) return false;
    reply.clear();char buffer[128];DWORD read=0;
    do {
        if(!WinHttpReadData(request.get(),buffer,sizeof(buffer),&read)) return false;
        reply.append(buffer,read);if(reply.size()>128) return false;
    } while(read);
    return true;
}
}
bool AuthorizeWithTicket(const char* user,const char* password,unsigned session,int area,int group) {
    char module[MAX_PATH]{};if(!GetModuleFileNameA(nullptr,module,MAX_PATH)) return false;
    std::string config(module);config=config.substr(0,config.find_last_of("\\/"))+"/auth-ticket.ini";
    char host[128]{},key[256]{};const auto section="Group"+std::to_string(group);
    GetPrivateProfileStringA("Auth","Host","",host,sizeof(host),config.c_str());
    GetPrivateProfileStringA(section.c_str(),"Key","",key,sizeof(key),config.c_str());
    const auto port=GetPrivateProfileIntA("Auth","Port",0,config.c_str());
    // Private endpoint only. Missing config or unavailable backend never bypasses authentication.
    if(std::string(host)!="127.0.0.1"||port<1||port>65535||strlen(key)<32) return false;
    unsigned char nonce[16]{};if(BCryptGenRandom(nullptr,nonce,sizeof(nonce),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0) return false;
    const char* hex="0123456789abcdef";std::string binding=std::to_string(session)+"-";
    for(auto byte:nonce){binding+=hex[byte>>4];binding+=hex[byte&15];}
    const auto fields="area="+std::to_string(area)+"&group="+std::to_string(group)+"&session="+binding+"&user="+Encode(user);
    std::string token,reply;
    if(!Post(host,port,"/authorize",key,fields+"&password="+Encode(password),token)||token.size()!=64
        ||token.find_first_not_of("0123456789ABCDEF")!=std::string::npos) return false;
    return Post(host,port,"/consume",key,fields+"&ticket="+token,reply)&&reply=="OK";
}
