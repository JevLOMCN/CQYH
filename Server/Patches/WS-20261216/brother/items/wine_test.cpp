#include <cassert>
#include <iostream>
constexpr int FALSE=0,errSuccess=0,errItemNoConsumeUse=9,cltTvShow=2,INVALID_OBJECT_ID=-1;
struct CRole{
 int id,team=1,scene=1,group=1,points=0;
 bool dead=false;
 int GetTeamID(){return team;}
 int GetScene(){return scene;}
 int GetObjID(){return id;}
 bool IsDead(){return dead;}
 void Say(int,int,const char*){}
};
struct CGameWorld{
 CRole roles[3]={{1},{2},{3}};
 static CGameWorld& GetInstance(){static CGameWorld g;return g;}
 CGameWorld* FindTeam(int i){return i?this:nullptr;}
 CRole* FindValidRole(int id){return &roles[id-1];}
 int GetMaxMemberCount(){return 3;}
 struct Member{int dwRoleID;};
 Member GetMemberTable(int slot){return {slot+1};}
};
struct CCliMessageHandler{
 static CCliMessageHandler& GetInstance(){static CCliMessageHandler h;return h;}
 void DoSaveRole(CRole*,int){}
};
namespace cqyh::brother{
 bool Same(CRole* r,CRole* m){return r->group==m->group;}
 bool CreditWine(CRole* r,CRole* m){r->points+=100;m->points+=100;return true;}
}
struct Bag{
 struct Item{
    int m_nTemplateID=80014;
    Item* m_pTemplate=this;
    struct Info{int m_nCurDur=2;}m_iteminfo;
 }source;
 CRole* m_pOwner=&CGameWorld::GetInstance().roles[0];
 void _OnUseItemSuccess(int,int,Item* i){--i->m_iteminfo.m_nCurDur;}
 int use(){
    int conslot=0,itemslot=0;
    auto* item=&source;
#include "ws_brother_wine.inc"
    return -1;
 }
};
int main(){
 auto* r=CGameWorld::GetInstance().roles;
 Bag b;
 assert(b.use()==9);
 r[2].scene=2;r[1].group=2;assert(b.use()==9);
 r[1].group=1;r[1].dead=true;assert(b.use()==9);
 r[1].dead=false;r[0].team=0;assert(b.use()==9);
 assert(b.source.m_iteminfo.m_nCurDur==2);
 r[0].team=1;assert(b.use()==0&&b.source.m_iteminfo.m_nCurDur==1);
 assert(r[0].points==100&&r[1].points==100&&r[2].points==0);
 std::cout<<"PASS unique wine target, same-scene, alive, party, both +100, consumes 1"<<std::endl;
}
