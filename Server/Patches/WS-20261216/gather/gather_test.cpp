#include <cstdint>
#include <map>
#include <cassert>
#include <cstdio>
#include <string>
using INT64=long long;using UINT32=unsigned;
constexpr int GRID_WIDTH=128,GRID_LAYER_HEIGHT=16,CONSlot=0,CONSLOT_EQUIPPED=0,NES_MAIN_HAND=0,CONSLOT_DEFAULT=1,gptSafe=2;
constexpr int errNpcNotFound=3331,errSuccess=0,errItemBagFull=1,ITEMLOG_MINE=1,FALSE=0;
#define LOG_CHECK_ERROR(x) assert(x)
struct ZONE_DATA{};
struct GRID_DATA{unsigned uMineLevel=1,bMine=0,bOutOfPoly=0,bBlockMove=0,uPkType=0,uLowLayer=281;};
struct CScene{
 struct D{int nDropGroupID=114000;};
 D MineDrop[3][1];GRID_DATA grid;
 int nMineItemID1=99900007,nMineItemID2=99900041,id=144,spawn=0;
 auto* GetSceneData(){return this;} int GetSceneTempID(){return id;}
 bool GetLowerGrid(INT64,INT64,INT64,const ZONE_DATA*&,const GRID_DATA*& g){g=&grid;return true;}
 int GetSceneID(){return 800;}int GetRoleCount(){return 1;}
 void SpawnDoodad(int n,INT64 x,INT64 y,INT64 z,int){assert(n==3501&&x/128+y/128==1485&&z==4496);++spawn;}
};
struct CNpc{CScene* s;int nTemplateID;bool IsDead(){return false;}auto* GetScene(){return s;}auto* GetNpcData(){return this;}int GetObjID(){return 77;}};
struct CRole{
 CScene* s;int guild=800,m_nTemplateID=99900007,last=0,free=1,add=0;
 struct{int m_nCurDur=10;}m_iteminfo;
 CRole* m_pTemplate=this;
 auto* GetItemBag(){return this;}auto* GetItem(int,int){return this;}bool IsDead(){return false;}
 auto* GetScene(){return s;}int GetGuildID(){return guild;}int CanInteract(CNpc*){return 0;}
 int GetObjID(){return 15;}int GetFreeSlots(int){return free;}
 int AddItem(int id,int count,int,int,int){assert(count==1);last=id;return add;}
 bool LoseMineDur(int id){assert(m_nTemplateID==id);--m_iteminfo.m_nCurDur;return true;}
};
struct CGameWorld{static CGameWorld& GetInstance(){static CGameWorld g;return g;}UINT32 t=1;UINT32 GetGameTime(){return t;}};
const char* Text(const char8_t* p){return (const char*)p;}
void Say(CRole*,CNpc*,const char8_t*){}
#include "ws_gather.inc"
#include "ws_grain.inc"
int main(){
 CScene s;CRole r{&s};CNpc n{&s,9867};int ret=-1;
 auto tier=[&](){return GatherTier(&r,&s,0,0,0);};
 assert(tier()==1);s.grid.uMineLevel=2;assert(tier()==2);
 r.m_iteminfo.m_nCurDur=0;assert(tier()==0);r.m_iteminfo.m_nCurDur=10;
 r.m_nTemplateID=123;assert(!tier());r.m_nTemplateID=99900007;
 s.grid.uMineLevel=0;assert(!tier());s.id=131;assert(tier());s.grid.uPkType=2;assert(!tier());
 s.id=127;r.guild=0;auto pick=[&](){assert(gathering::Select(&r,&n,879610,ret));};
 pick();assert(!r.last);r.guild=800;r.free=0;pick();assert(ret==1&&!r.last);r.free=1;
 pick();assert(r.last==120001);r.last=0;pick();assert(!r.last);
 auto& time=CGameWorld::GetInstance().t;time+=60;pick();assert(r.last==120001);
 s.id=105;n.nTemplateID=6314;r.add=2;gathering::Select(&r,&n,879611,ret);assert(ret==2&&r.m_iteminfo.m_nCurDur==10);
 r.add=0;gathering::Select(&r,&n,879611,ret);assert(!ret&&r.last==120004&&r.m_iteminfo.m_nCurDur==9);
 s.id=142;gathering::Tick(&s);assert(s.spawn==5);gathering::Tick(&s);assert(s.spawn==5);time+=12;gathering::Tick(&s);assert(s.spawn==10);
 puts("gather policy tests passed");
}