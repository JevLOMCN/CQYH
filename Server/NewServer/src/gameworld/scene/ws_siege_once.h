#pragma once
#include <cstdio>
#include <ctime>
#include <windows.h>

namespace ws_siege {
struct Plan {
    long long id=0;
    int start=0, end=0, mode=0, leader=0, leaderCount=0, member=0, memberCount=0;
    bool Valid() const {
        return id>0 && start>0 && end>start && end-start>=60 &&
            (end-start)%60==0 && mode>=0 && mode<=2;
    }
    bool Live(int now) const { return start<=now && now<end; }
};
inline bool Read(Plan& p) {
    FILE* f=fopen("ws-sabac-once.txt","rb");
    if(!f)return false;
    char extra=0;
    int n=fscanf(f,"WS1 %lld %d %d %d %d %d %d %d %c",
        &p.id,&p.start,&p.end,&p.mode,&p.leader,&p.leaderCount,&p.member,&p.memberCount,&extra);
    fclose(f);
    return n==8 && p.Valid();
}
struct Session {
    Plan live;
    long long denied=0;
    long long lastId=-1;
    int lastStatus=-1, lastWrite=0;
    bool Active()const{return live.id!=0;}
    void Report(long long id,int code,int now,int leader,int member){
        if(id==lastId && code==lastStatus && now-lastWrite<10 && now>=lastWrite)return;
        FILE *f=fopen("ws-sabac-status.tmp","wb");
        if(!f)return;
        int n=fprintf(f,"WS1 %lld %d %d %d %d\n",id,code,now,leader,member);
        if(fclose(f)==0 && n>0 && MoveFileExA("ws-sabac-status.tmp","ws-sabac-status.txt",MOVEFILE_REPLACE_EXISTING)){
            lastId=id;lastStatus=code;lastWrite=now;
        }
    }
    // 0 idle, 1 scheduled, 2 active, 3 expired, 4 conflict, 5 bad reward, 6 finished
    template<class ValidReward>
    int Poll(const Plan& p,int now,bool regular,bool conflict,ValidReward valid){
        if(Active())return 2;
        if(!p.Valid())return 0;
        if(now>=p.end)return 3;
        if(p.id==denied)return 4;
        if(p.mode==1 && ((!p.leader && !p.member) || !valid(p.leader,p.leaderCount) ||
            !valid(p.member,p.memberCount)))return 5;
        if(!p.Live(now))return 1;
        if(regular || conflict){denied=p.id;return 4;}
        live=p;return 2;
    }
};
}
