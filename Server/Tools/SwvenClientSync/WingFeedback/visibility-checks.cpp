
#include <vector>
#include <stdexcept>
#include <iostream>
constexpr int errSuccess=0,errItemCannotUse=17,Selection=1975;
constexpr unsigned WingHidden=1u<<18;
constexpr bool FALSE=false;
struct CRole {unsigned packed{};int writes{},broadcasts{},saves{};void SetVariable(int n,int v){if(n!=Selection)throw std::runtime_error("var");packed=unsigned(v);++writes;}};
unsigned Packed(CRole* r){return r->packed;}
unsigned Read(const unsigned char* p,unsigned bytes){unsigned n=0;for(unsigned i=0;i<bytes;i++)n|=unsigned(p[i])<<(i*8);return n;}
void Broadcast(CRole* r){++r->broadcasts;}
struct CCliMessageHandler {static CCliMessageHandler& GetInstance(){static CCliMessageHandler h;return h;}void DoSaveRole(CRole* r,bool){++r->saves;}};
int Handle(CRole* r,const unsigned char* p,unsigned n){
    if(!r||!p||n<2)return errItemCannotUse;const unsigned op=Read(p,2);int result=errSuccess;
    // Applying the wing snapshot can make the client re-submit its visibility
    // setting. A visibility acknowledgement must not send another full392
    // snapshot (or rebuild attributes), otherwise the UI feeds it back forever.
    // Repeated settings are a successful no-op, including after login/reentry.
    if(op==297&&n==6&&Read(p+2,4)<=1){
        const unsigned old=Packed(r),next=Read(p+2,4)?old&~WingHidden:old|WingHidden;
        if(old==next)return errSuccess;
        r->SetVariable(Selection,int(next));Broadcast(r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    if(op==524&&n==7&&Read(p+2,4)<3&&p[6]<=1){
        const unsigned bit=1u<<(15+Read(p+2,4)),old=Packed(r),next=p[6]?old&~bit:old|bit;
        if(old==next)return errSuccess;
        r->SetVariable(Selection,int(next));Broadcast(r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    return errItemCannotUse;
}

int checks=0;void Check(bool v){++checks;if(!v)throw std::runtime_error("visibility feedback regression");}
std::vector<unsigned char> Packet(unsigned op,unsigned value,int visible=-1){std::vector<unsigned char>b(visible<0?6:7);b[0]=op&255;b[1]=op>>8;for(int i=0;i<4;i++)b[2+i]=(value>>(i*8))&255;if(visible>=0)b[6]=visible;return b;}
int main(){CRole r;const unsigned other=37|(11u<<5)|(8u<<10);r.packed=other;
 auto show=Packet(297,1),hide=Packet(297,0);
 for(int i=0;i<1000;i++)Check(Handle(&r,show.data(),show.size())==errSuccess);
 Check(!r.writes&&!r.broadcasts&&!r.saves&&r.packed==other);
 Check(Handle(&r,hide.data(),hide.size())==errSuccess);Check(r.packed==(other|WingHidden)&&r.broadcasts==1&&r.saves==1);
 for(int i=0;i<1000;i++)Check(Handle(&r,hide.data(),hide.size())==errSuccess);
 Check(r.writes==1&&r.broadcasts==1&&r.saves==1);
 Check(Handle(&r,show.data(),show.size())==errSuccess);Check(r.packed==other&&r.broadcasts==2&&r.saves==2);
 for(int slot=0;slot<3;slot++){auto fhide=Packet(524,slot,0),fshow=Packet(524,slot,1);auto base=r.packed;auto before=r.writes;
  Check(Handle(&r,fshow.data(),fshow.size())==errSuccess&&r.writes==before);
  Check(Handle(&r,fhide.data(),fhide.size())==errSuccess&&r.packed==(base|(1u<<(15+slot))));
  Check(Handle(&r,fhide.data(),fhide.size())==errSuccess&&r.writes==before+1);
  Check(Handle(&r,fshow.data(),fshow.size())==errSuccess&&r.packed==base&&r.writes==before+2);
 }
 auto count=r.writes;for(auto bad:{Packet(297,2),Packet(524,3,0),Packet(524,0,2)})Check(Handle(&r,bad.data(),bad.size())==errItemCannotUse);
 Check(r.writes==count);Check(Handle(nullptr,show.data(),show.size())==errItemCannotUse);
 std::cout<<checks<<" actual production visibility branch checks passed; 2000 duplicate UI feedback requests produce zero repeat writes/broadcasts/saves. No live role used.\n";
}
