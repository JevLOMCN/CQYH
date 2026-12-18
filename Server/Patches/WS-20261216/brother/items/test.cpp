#include <cassert>
#include <map>
#include <string>
#include <iostream>
using INT16=short;
constexpr int errSuccess=0,CMS_STALL=2,MONEYTYPE_02=2,MONEYLOG_EXCHANGE=0,ITEMLOG_EXCHANGE=0,TRUE=1,FALSE=0;
struct CItemBag{
    std::map<int,int> items;
    int money=0;
    int GetItemCount(int i){return items[i];}
    int GetMoney(int,int){return money;}
    int SubMoney(int,int q,int,int){if(money<q)return 1;money-=q;return 0;}
    void AddMoney(int,int q,int,int){money+=q;}
    int DeleteItemId(int i,int q,int,int,int){if(items[i]<q)return 1;items[i]-=q;return 0;}
    void AddItem(int i,int q,int,int,int){items[i]+=q;}
};
struct CNpc{
    int nTemplateID=4811;
    CNpc* GetNpcData(){return this;}
    int GetScene(){return 77;}
    int GetObjID(){return 2;}
};
struct CRole{
    int value=0;
    int rep=100000;
    int members=2;
    CItemBag bag;
    CItemBag* GetItemBag(){return &bag;}
    CRole* GetTrade(){return this;}
    int CanInteract(CNpc*){return 0;}
    bool IsTrading(){return false;}
    bool IsDead(){return false;}
    int GetMoveState(){return 0;}
    int GetScene(){return 77;}
    int GetVariable(int i){assert(i==1068);return value;}
    void SetVariable(int i,int v){assert(i==1068);value=v;}
};
struct CCliMessageHandler{
    static CCliMessageHandler& GetInstance(){static CCliMessageHandler h;return h;}
    void DoSaveRole(CRole*,int){}
    void DoOpenDialog(CRole*,int,const char* msg){assert(msg&&*msg);}
};
namespace cqyh::brother{
int Members(CRole* r){return r->members;}
int Total(CRole* r){return r->rep;}
}
#include "ws_brother_command.inc"
int main(){
 using namespace cqyh::brother;
 CRole r; CNpc npc; int result=99;
 auto& b=r.bag;
 auto call=[&](int op){assert(Command(&r,&npc,877100+op,result));assert(!result);};
 assert(!Command(&r,&npc,877200,result));
 for(int i=1;i<=3;++i){
    b.money=100000000;
    b.items.clear();b.items[22000+i]=5;b.items[110011]=9000;
    b.items[21001]=5;b.items[21007]=1500;b.items[110006]=80;
    auto before=b.money;
    call(10+i);assert(FlagQuality(&r,i)==0);assert(b.money==before-(i==2?100000:500000));
    assert(!b.items[21001]&&b.items[21007]==1500-(i==2?5:95));
    auto m=b.money;
    call(10+i);assert(b.money==m);
    r.rep=1;call(80+i);assert(ActiveFlag(&r)!=i);
    r.rep=100000;call(80+i);assert(ActiveFlag(&r)==i);
    for(int g=0;g<5;g++){
        const int cap=flags::Rule(i,g).cap;
        assert(FlagCharges(&r,i)==cap);
        assert(!SpendFlag(&r,i%3+1));
        for(int j=0;j<cap;j++)assert(SpendFlag(&r,i));
        assert(!SpendFlag(&r,i));
        assert(FlagCharges(&r,i)==0);
        auto cash=b.money;
        call(30+i);assert(!FlagCharges(&r,i)&&cash==b.money);
        b.items[22004]=(i==1?4:1)*cap;
        call(20+i);assert(FlagCharges(&r,i)==1);
        call(30+i);assert(FlagCharges(&r,i)==cap&&!b.items[22004]);
        assert(cash-b.money==(i==1?100000:0)*cap);
        if(g<4){
            cash=b.money;
            int essence=b.items[110006];b.items[110006]=19;
            call(40+g*10+i);assert(b.money==cash&&FlagQuality(&r,i)==g);
            b.items[110006]=essence;
            call(40+g*10+i);
            assert(b.money==cash-2000000&&FlagQuality(&r,i)==g+1);
            call(40+g*10+i);assert(b.money==cash-2000000);
        }
    }
    assert(!b.items[22000+i]&&!b.items[110006]);
 }
 for(int i=1;i<=3;++i)assert(FlagQuality(&r,i)==4);
 std::cout<<"PASS all 15 grades, payments, duplicate requests, activation, exhaustion, repair"<<std::endl;
}
