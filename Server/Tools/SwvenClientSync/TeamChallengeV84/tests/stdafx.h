#pragma once
#include <string>
#include <map>
#include <vector>
#include <set>
#include <cstdint>
#include <cstring>
using UINT32=uint32_t;using UINT64=uint64_t;using INT32=int32_t;using INT64=int64_t;
constexpr int rsPlaying=1,CMS_STALL=2,GAME_FPS=10,POINT_PER_CM=1024,errSuccess=0,errItemBagFull=10,cltTvShow=1;
constexpr int MONEYTYPE_01=0,ITEMLOG_QUEST_REWARD=1,MONEYLOG_QUEST_REWARD=1;
constexpr INT64 MAX_MONEY=1000000000000LL;
constexpr int cdrSuicide=9;
#define TRUE 1
#define FALSE 0
inline UINT64 MakeSceneObjID(int a,int b){return (UINT64(a)<<32)|unsigned(b);}
struct CTrade{bool trading=false;bool IsTrading(){return trading;}};
struct CItemBag{std::map<int,int> items;INT64 silver=0;int failItem=0,failMoney=0;
 INT64 GetMoney(int){return silver;}
 int AddItem(int id,int count,int,int,bool){if(failItem)return failItem;items[id]+=count;return 0;}
 int AddMoney(int,int count,int,int){if(failMoney)return failMoney;silver+=count;return 0;}
 int DeleteItemId(int id,int count,int,bool,int){items[id]-=count;return 0;}
};
struct CRole;struct NPC_SPAWN_POINT{int nMediumGroupID=1;};struct NPC_DATA{int nTemplateID=1412;};
struct CScene{int map=73,id=1,spawn=11,closed=0;int GetSceneTempID(){return map;}int GetSceneID(){return id;}int GetMediumGroupSpawnCount(int){return spawn;}void Close(int n){closed=n;}};
struct CNpc{UINT32 id=100,host=0;CScene* scene=nullptr;NPC_DATA data;NPC_SPAWN_POINT point;bool pet=false,summon=false,dead=true;int hp=0;
 NPC_DATA* GetNpcData(){return &data;}CScene* GetScene(){return scene;}UINT32 GetObjID(){return id;}NPC_SPAWN_POINT* GetSpawnPoint(){return &point;}
 UINT32 GetHostID(){return host;}bool IsPet(){return pet;}bool IsSummoned(){return summon;}bool IsDead(){return dead;}int GetHp(){return hp;}
};
struct CRole{UINT32 id=1,session=1,team=5;int state=1,level=30,move=0;bool dead=false,casting=false,near=true;CScene* scene=nullptr;CItemBag bag;CTrade trade;std::map<int,int> vars;int saves=0,errors=0;std::string text;
 UINT32 GetObjID(){return id;}UINT32 GetSessionID(){return session;}UINT32 GetTeamID(){return team;}int GetState(){return state;}int GetLevel(){return level;}
 bool IsDead(){return dead;}bool IsCasting(){return casting;}int GetMoveState(){return move;}CTrade* GetTrade(){return &trade;}CScene* GetScene(){return scene;}
 int CanInteract(CNpc* n){return near&&n->scene==scene?0:11;}int GetFaceDirection(){return 0;}
 int GetVariable(int n){return vars[n];}void SetVariable(int n,int v){vars[n]=v;}CItemBag* GetItemBag(){return &bag;}
 INT64 exp=0;void AddExp(INT64 n,bool,bool){exp+=n;}void Say(UINT32,int,const char* p){text=p;}void ErrorCodeNotify(int,int,int){++errors;}
 bool JumpToReturnPos(){return true;}
};
struct TeamMember{UINT32 dwRoleID=0;};struct CTeam{UINT32 id=5,leader=1;std::vector<TeamMember> members{{1},{2}};
 UINT32 GetTeamID(){return id;}UINT32 GetLeaderID(){return leader;}int GetMemberCount(){return int(members.size());}int GetMaxMemberCount(){return int(members.size());}TeamMember GetMemberTable(int i){return members[i];}
};
struct CGameWorld{std::map<UINT32,CRole*> roles;CTeam party;INT64 frame=100;unsigned time=1800000000;int jumps=0;bool jumpSuccess=true;
 static CGameWorld& GetInstance(){static CGameWorld w;return w;}UINT32 GetGameTime(){return time;}int GetTimeZone(){return 28800;}INT64 GetGameFrame(){return frame;}
 CTeam* FindTeam(UINT32 t){return t==party.id?&party:nullptr;}CRole* FindValidRole(UINT32 id){auto i=roles.find(id);return i==roles.end()?nullptr:i->second;}
 bool JumpTo(CRole*,int,int,INT64,INT64,INT64,int){++jumps;return jumpSuccess;}
};
struct CCliMessageHandler{static CCliMessageHandler& GetInstance(){static CCliMessageHandler h;return h;}void DoOpenDialog(CRole* r,UINT32,const char* p){r->text=p;}void DoSaveRole(CRole* r,bool){++r->saves;}};
