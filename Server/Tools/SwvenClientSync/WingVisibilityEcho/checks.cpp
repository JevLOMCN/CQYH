
#include <vector>
#include <iostream>
#include <stdexcept>
#include <cstdint>
#include <algorithm>
using BOOL=int;constexpr BOOL TRUE=1,FALSE=0;
constexpr unsigned WingHidden=1u<<18;constexpr int Selection=1975,errSuccess=0,errItemCannotUse=17;
struct CRegion;struct CRole{unsigned id{},packed{};int wing=39506,writes{},saves{};CRegion* region{};unsigned GetObjID(){return id;}int GetCurrentWingID(){return wing;}CRegion* GetRegion(){return region;}void SetVariable(int n,int v){if(n!=Selection)throw std::runtime_error("var");packed=unsigned(v);++writes;}};
struct CRegion{std::vector<CRole*> roles;std::vector<CRegion*> neighbors;template<class T>BOOL TraverseRole(T& f){for(auto* role:roles)if(!f(role))return FALSE;return TRUE;}template<class T>BOOL Traverse9Region(T& f){if(!f(this))return FALSE;for(auto* n:neighbors)if(!f(n))return FALSE;return TRUE;}};
unsigned Packed(CRole* r){return r->packed;}bool CurrentWing(int id){return id>=39501&&id<=39526;}
unsigned Read(const unsigned char* p,unsigned bytes){unsigned n=0;for(unsigned i=0;i<bytes;i++)n|=unsigned(p[i])<<(8*i);return n;}
struct Packet{unsigned viewer,op;std::vector<unsigned char> body;};std::vector<Packet> sent;
void Send(CRole* r,unsigned op,const std::vector<unsigned char>& b,bool=false){sent.push_back({r->id,op,b});}
struct CCliMessageHandler{static CCliMessageHandler& GetInstance(){static CCliMessageHandler v;return v;}void DoSaveRole(CRole* r,bool){++r->saves;}};

void Put(std::vector<unsigned char>& b,unsigned at,unsigned value,unsigned bytes){for(unsigned i=0;i<bytes;++i)b[at+i]=static_cast<unsigned char>(value>>(8*i));}
std::vector<unsigned char> WingBroadcast(CRole* r,CRole* viewer){
    std::vector<unsigned char>b(8,0);Put(b,0,r->GetObjID(),4);
    // The owner keeps the actual equipped form in its native wing manager.
    // Local F12/wing show settings control its rendering. Sending hidden=0 as
    // an unequip to the owner destroys that selection and feeds UI callbacks.
    const bool hidden=viewer!=r&&(Packed(r)&WingHidden);
    Put(b,4,hidden||!CurrentWing(r->GetCurrentWingID())?0:r->GetCurrentWingID(),4);return b;
}
void BroadcastWing(CRole* r,bool includeOwner){
    if(!r||!r->GetRegion())return;
    const auto own=WingBroadcast(r,r),others=WingBroadcast(r,nullptr);
    auto role=[&](CRole* viewer)->BOOL{if(includeOwner||viewer!=r)Send(viewer,393,viewer==r?own:others);return TRUE;};
    auto region=[&](CRegion* value)->BOOL{return value->TraverseRole(role);};
    r->GetRegion()->Traverse9Region(region);
}
int Handle(CRole* r,const unsigned char* p,unsigned n){
    if(!r||!p||n<2)return errItemCannotUse;const unsigned op=Read(p,2);int result=errSuccess;
    // Applying the wing snapshot can make the client re-submit its visibility
    // setting. A visibility acknowledgement must not send another full392
    // snapshot (or rebuild attributes), otherwise the UI feeds it back forever.
    // Repeated settings are a successful no-op, including after login/reentry.
    if(op==297&&n==6&&Read(p+2,4)<=1){
        const unsigned old=Packed(r),next=Read(p+2,4)?old&~WingHidden:old|WingHidden;
        if(old==next)return errSuccess;
        // The client already applied its own visibility preference. Notify
        // observers only; do not reload its wing mesh/preview or unrelated
        // couture, which generates fresh automatic visibility requests.
        r->SetVariable(Selection,int(next));BroadcastWing(r,false);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    return errItemCannotUse;
}

int checks=0;void Check(bool v){++checks;if(!v)throw std::runtime_error("wing self-echo regression");}
int main(){CRole self{42},near{43},next{44};CRegion a,b;a.roles={&self,&near};a.neighbors={&b};b.roles={&next};self.region=&a;near.region=&a;next.region=&b;
 auto send=[&](unsigned value){unsigned char p[6]{0x29,1};p[2]=static_cast<unsigned char>(value);return Handle(&self,p,6);};
 Check(send(0)==errSuccess);Check(self.packed&WingHidden);Check(self.wing==39506&&self.writes==1&&self.saves==1);Check(sent.size()==2);
 for(auto& p:sent)Check(p.viewer!=42&&p.op==393&&p.body.size()==8&&Read(p.body.data(),4)==42&&Read(p.body.data()+4,4)==0);
 sent.clear();for(int i=0;i<100;i++)Check(send(0)==errSuccess);Check(sent.empty()&&self.writes==1&&self.saves==1);
 Check(send(1)==errSuccess);Check(!(self.packed&WingHidden)&&self.wing==39506);Check(sent.size()==2);for(auto& p:sent)Check(p.viewer!=42&&p.op==393&&Read(p.body.data()+4,4)==39506);
 // Replay an automatic callback's alternating preferences: no self393/420
 // can feed another owner-mesh/preview refresh, regardless of its UI source.
 sent.clear();for(int i=0;i<100;i++)Check(send(i&1)==errSuccess);for(auto& p:sent)Check(p.viewer!=42&&p.op==393);
 sent.clear();self.packed|=WingHidden;BroadcastWing(&self,true);Check(sent.size()==3);for(auto& p:sent)Check(Read(p.body.data()+4,4)==(p.viewer==42?39506u:0u));
 auto own=WingBroadcast(&self,&self),other=WingBroadcast(&self,&near);Check(Read(own.data()+4,4)==39506&&Read(other.data()+4,4)==0);
 self.wing=39507;sent.clear();BroadcastWing(&self,true);Check(sent.size()==3&&Read(sent[0].body.data()+4,4)==39507);
 self.wing=0;Check(Read(WingBroadcast(&self,&self).data()+4,4)==0);
 auto old=self.packed;Check(send(2)==errItemCannotUse&&self.packed==old);BroadcastWing(nullptr,false);
 std::cout<<checks<<" actual production observer routing/self-selection/visibility tests passed; repeated preferences never send owner393 or couture420; no game role used\n";
}
