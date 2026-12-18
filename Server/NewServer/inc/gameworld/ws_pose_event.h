#pragma once
class CRole;
namespace cqyh::pose {
struct Event {
    using Frame=long long;
    enum Step { Wait, Play, Confirm };
    bool sheath{}, played{}, interrupted{};
    Frame due{}, quietUntil{}, limit{};
    int failures{}, retries{};
    void Start(bool safe,Frame now,int fps){
        *this=Event{};
        sheath=safe;
        due=now+fps;
        limit=now+2*fps;
    }
    int Spell()const{return sheath?4000:4001;}
    void ClientReady(int id,Frame now){
        if(!played && id==Spell() && due>now)due=now;
    }
    void Effect(Frame now,int fps){
        if(played && now<=due)interrupted=true;
        const auto until=now+(fps+2)/3;
        quietUntil=until<limit?until:limit;
    }
    Step Poll(Frame now,bool busy){
        if(busy || now<due || now<quietUntil)return Wait;
        if(!played)return Play;
        if(interrupted && retries==0){
            ++retries;played=false;interrupted=false;
            return Play;
        }
        return Confirm;
    }
    void Result(bool ok,Frame now,int fps){
        if(!ok && ++failures<3){due=now+(fps+3)/4;return;}
        played=true;interrupted=false;
        due=now+fps;
        limit=due+fps;
    }
};
void Effect(CRole*);
void ClientReady(CRole*,int);
}
