#include <cassert>
#include <string>
enum{errSuccess,errNpcNotFound,ITEMLOG_QUEST_REWARD,TRUE,FALSE};
struct Scene{int id=127;int GetSceneID(){return 8;}int GetSceneTempID(){return id;}};
struct CNpc{Scene* s;int nTemplateID=6864,nGroupID=10078;auto* GetNpcData(){return this;}auto* GetScene(){return s;}bool IsDead(){return true;}bool IsPet(){return false;}int GetHostID(){return 0;}};
struct CRole{Scene* s;int guild=8,level=30,v=0,xp=0,count=0,full=0;
 auto* GetScene(){return s;}int GetGuildID(){return guild;}int GetLevel(){return level;}
 int GetVariable(int k){assert(k==1949);return v;}void SetVariable(int k,int value){assert(k==1949);v=value;}
 int GetInteractNpc(){return 1;}int CanInteract(CNpc*){return 0;}auto* GetItemBag(){return this;}
 int AddItem(int i,int n,int,int,int b){assert(i==1505009&&n==1&&b==TRUE);if(full)return 50;count++;return 0;}
 void AddExp(int e,int,int){xp+=e;}
};
struct CGameWorld{CNpc* npc;static CGameWorld& GetInstance(){static CGameWorld w;return w;}CNpc* FindNpc(int){return npc;}};
struct CCliMessageHandler{static CCliMessageHandler& GetInstance(){static CCliMessageHandler h;return h;}void DoSaveRole(CRole*,int){}};
int day=20700;int CalendarDay(){return day;}
const char* Text(const char8_t* p){return (const char*)p;}void Say(CRole*,CNpc*,const char8_t*){}
#include "ws_guild_week.inc"
int main(){
 Scene s;CNpc n{&s};CRole r{&s};int ret;
 using namespace guild_week;
 auto claim=[&](int i){assert(Select(&r,&n,Base+i,ret));};
 claim(0);assert(!r.count);
 r.level=29;Record(&r,553);assert(!Flags(&r));r.level=30;
 Record(&r,553);r.full=1;claim(0);assert(ret==50&&!r.count&&Flags(&r)==1);
 r.full=0;claim(0);claim(0);assert(r.count==1&&r.xp==250000);
 Record(&r,554);assert(Flags(&r)==17);s.id=228;Record(&r,554);s.id=127;claim(1);
 Died(&n,&r);claim(2);
 CGameWorld::GetInstance().npc=&n;Rune(&r);assert(Flags(&r)==119);
 n.nTemplateID=6898;Rune(&r);n.nTemplateID=6864;claim(3);assert(Flags(&r)==255&&r.count==4&&r.xp==1000000);
 day+=7;assert(!Flags(&r));r.guild=99;Record(&r,553);assert(!Flags(&r));
 puts("week policy passed");
}