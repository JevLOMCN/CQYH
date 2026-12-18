// Included in the service TU after its inventory transaction helpers.
// All run state is world-thread owned. Only a cleared run creates a persistent
// pending receipt; the native bag transaction must succeed before consuming it.
namespace {
struct Point{int x,y,z;};
struct Config{const BasicRoute* route;int map;int normal,boss,guards,hp,bossHp,attack,maxAttack,defense,seconds;std::vector<Point> points;};
struct Content{std::map<int,Config> maps;std::map<int,std::vector<Point>> arenas;std::array<int,5> weights{},special{};int ticket=0;bool valid=false;};
const Content& ContentData(){
 static const auto content=[](){
  Content c;std::ifstream f("commonconfig/setting/ws_rift_basic.txt");std::string line;
  if(!std::getline(f,line)||line!="# WS_RIFT_BASIC_V1")return c;
  while(std::getline(f,line)){
   if(line.empty()||line[0]=='#')continue;
   int level,map,stone,progress,material,count;Config x{};std::istringstream row(line);
   if(!(row>>level>>map>>stone>>progress>>material>>count>>x.normal>>x.boss>>x.guards>>x.hp>>x.bossHp>>x.attack>>x.maxAttack>>x.defense>>x.seconds))return c;
   row>>std::ws;const auto* route=FindLevel(level);
   if(!row.eof()||!route||map!=route->map||stone!=route->stone||progress!=route->progress||material!=route->material||count!=route->count||
    x.normal!=2832||x.boss!=2806||x.guards<1||x.guards>12||x.hp<1||x.hp>10000000||x.bossHp<x.hp||x.bossHp>100000000||
    x.attack<1||x.maxAttack<x.attack||x.maxAttack>100000||x.defense<0||x.defense>10000||x.seconds<60||x.seconds>3600||c.maps.contains(level))return c;
   x.route=route;x.map=map;c.maps.emplace(level,std::move(x));
  }
  if(c.maps.size()!=BasicRoutes.size())return c;
  std::ifstream weights("commonconfig/setting/ws_rift_weights.txt");
  int total=0;
  for(auto& w:c.weights){if(!(weights>>w)||w<0||w>10000)return c;total+=w;}
  weights>>std::ws;if(total!=10000||!weights.eof())return c;
  std::ifstream policy("commonconfig/setting/ws_rift_policy.txt");
  if(!(policy>>c.ticket)||c.ticket<0||c.ticket>1)return c;
  int sum=0;for(auto& value:c.special){if(!(policy>>value)||value<0||value>100)return c;sum+=value;}
  policy>>std::ws;if(!policy.eof()||sum>100)return c;
  std::ifstream p("commonconfig/setting/ws_rift_basic_points.txt");
  if(!std::getline(p,line)||line!="# WS_RIFT_BASIC_POINTS_V1")return c;
  while(std::getline(p,line)){
   if(line.empty()||line[0]=='#')continue;
   int map,index;Point point{};std::istringstream row(line);
   if(!(row>>map>>index>>point.x>>point.y>>point.z)||!BasicMap(map))return c;
   row>>std::ws;auto& points=c.arenas[map];
   if(!row.eof()||index!=int(points.size())||index>14||point.x<=0||point.y<=0||point.z<0||point.x>2000000||point.y>2000000)return c;
   points.push_back(point);
  }
  const auto levels=std::move(c.maps);c.maps.clear();
  for(const auto& r:BasicRoutes){
   for(int map=41;map<=47;++map){
    auto x=levels.at(r.level);x.map=map;
    if(c.arenas[map].size()<size_t(x.guards+3))return c;
    const auto& points=c.arenas[map];
    x.points.assign(points.begin(),points.begin()+1+x.guards);
    x.points.insert(x.points.end(),points.end()-2,points.end());
    c.maps.emplace(100*r.level+map,std::move(x));
   }
  }
  c.valid=true;return c;
 }();return content;
}
// The persisted, nonstackable key GUID is the seed. Reopening the menu or
// trading/relogging never rerolls the same stone under the same policy.
UINT64 StoneMix(UINT64 value){
 value+=0x9e3779b97f4a7c15ULL;
 value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;
 value=(value^(value>>27))*0x94d049bb133111ebULL;
 return value^(value>>31);
}
// Reference affixes 5014 / 5024 / 5034 / 5044 / 6015; one mutually
// exclusive special event per key, using the configured weights in percent.
int Special(UINT64 guid){
 int value=int(StoneMix(guid^0xd2f266408065c111ULL)%100);
 const auto& p=ContentData().special;
 for(int i=0;i<5;++i){if(value<p[i])return i+1;value-=p[i];}
 return 0;
}
constexpr const char8_t* SpecialNames[]={u8"",u8"·爆燃之王",u8"·寒霜之王",u8"·乱序之王",u8"·狂野之王",u8"·双魔并立"};
constexpr int Lords[]={2806,2835,2840,2845,2856,2806};
struct Roll{const Config* arena=nullptr;int quality=0,affix=0;};
Roll Describe(const BasicRoute* route,UINT64 guid){
 const auto& c=ContentData();if(!route||!guid||!c.valid)return {};
 const int key=100*route->level+41+int(StoneMix(guid)%7);
 int roll=int(StoneMix(guid^0x39df472aa5680be1ULL)%10000);
 for(int i=0;i<5;++i){
  if(roll<c.weights[i])return {&c.maps.at(key),i,i==0?0:1+int(StoneMix(guid^0x78bd5971c7168a43ULL)%3)};
  roll-=c.weights[i];
 }
 return {};
}
constexpr const char8_t* MapNames[]={u8"炙焰冥寺",u8"虫谷密林",u8"喋血之路",u8"突入天门",u8"血污监牢",u8"幽魂洞窟",u8"雪域栈道"};
constexpr const char8_t* QualityNames[]={u8"白",u8"绿",u8"蓝",u8"紫",u8"橙"};
constexpr const char8_t* AffixNames[]={u8"普通",u8"残暴之敌",u8"悍勇之敌",u8"顽强之敌"};
// Chaos_rules_Green2 1011..14, 1031..34 and 1051..54.
constexpr int Power[]={0,5,10,20,30},Health[]={0,100,300,500,800};
struct Prize{int item,count;};
Prize Material(int level,int quality){
 // ChaosAward_green rows 350..704, first guaranteed item column.
 constexpr Prize prizes[8][5]={
 {{140001,4},{140001,4},{140001,5},{140001,5},{140001,6}},
 {{140001,6},{140001,9},{140002,1},{140002,1},{140002,1}},
 {{140002,1},{140002,1},{140002,2},{140002,2},{140002,3}},
 {{140002,4},{140002,4},{140002,5},{140002,5},{140002,6}},
 {{140002,6},{140002,6},{140002,6},{140002,7},{140002,7}},
 {{140002,8},{140002,8},{140002,8},{140002,10},{140002,10}},
 {{140002,11},{140002,11},{140002,12},{140002,12},{140002,13}},
 {{140002,14},{140002,14},{140003,3},{140003,3},{140003,3}},
 };
 return prizes[(level-35)/5][quality];
}
struct Member{UINT32 id,session;};
struct Request{UINT32 team,owner;UINT64 source,guid;int slot,day;INT64 expires;const Config* config;std::vector<Member> members;int quality,affix;};
struct Run{Request request;INT64 expires,joinUntil;std::set<UINT32> admitted,living;UINT32 exit=0;int wave=0;bool active=false,complete=false;INT64 bossAt=0,trapAt=0;
 UINT64 pulse=0;
 struct Trap {UINT32 id;CNpc* actor;INT64 until;};
 std::vector<Trap> traps;
 std::vector<int> laws;
 INT64 started=0,procAt=0,deathX=0,deathY=0,deathZ=0,leverAt=0;
 int rage=0;UINT32 elite=0;
 int creditedKills=0,clearPoints=0;
 std::map<UINT32,std::vector<std::pair<int,int>>> changes;
 std::map<UINT32,std::pair<INT64,INT64>> positions;
};
struct Admission{Member member;UINT32 team;UINT64 instance;INT64 expires;};
// Remember only the currently displayed page. Swapping a different key
// into a listed slot must never silently spend the replacement.
struct Offer {UINT32 session,npc;INT64 expires;std::map<int,UINT64> guids;};
std::map<UINT32,Offer> offers;
std::map<UINT32,Request> pending;
std::map<UINT32,Admission> arrivals;
std::map<UINT64,Run> instances;
UINT64 Instance(CScene* s){return MakeSceneObjID(s->GetSceneTempID(),s->GetSceneID());}
int CalendarDay(){auto& w=CGameWorld::GetInstance();return int((INT64(w.GetGameTime())+w.GetTimeZone())/86400);}
bool SameRole(CRole* r,const Member& m){return r&&r->GetObjID()==m.id&&r->GetSessionID()==m.session;}
bool ReadyForEntry(CRole* r){return r&&r->GetState()==rsPlaying&&!r->IsDead()&&!r->IsCasting()&&!r->IsFreeMode()&&r->GetMoveState()!=CMS_STALL&&!r->GetTrade()->IsTrading();}
#include "ws_rift_rules.inc"
// Reserved rift slot 2045 formerly held a plain day, consulted by no
// operation. Preserve existing unclaimed receipts in slot 2044. A tagged
// positive int stores day, daily key flag and two weeks of best clear ranks.
struct Ledger {
 int day,current,previous,claimed;
 void Save(CRole* role)const{
  role->SetVariable(PendingDay,(1<<29)|(day&65535)|(current<<16)|(previous<<22)|(claimed<<28));
 }
};
Ledger ReadLedger(CRole* role){
 const auto today=CalendarDay();
 const int raw=role->GetVariable(PendingDay);
 Ledger x{today,0,0,0};
 if(!(raw&(1<<29)))return x;
 const int day=raw&65535;
 const int elapsed=(today+3)/7-(day+3)/7; // Unix epoch Thursday, Monday rollover.
 const int best=(raw>>16)&63,old=(raw>>22)&63;
 if(best>40||old>40||day>today)return x;
 if(!elapsed){x.current=best;x.previous=old;}
 if(elapsed==1)x.previous=best;
 if(day==today)x.claimed=(raw>>28)&1;
 return x;
}
int Rank(int level,int quality){return (level-35)+quality+1;}
int Score(int rank){return rank?3500+(rank-1)*100:0;}
void RecordClear(CRole* role,int level,int quality){
 auto ledger=ReadLedger(role);
 ledger.current=(std::max)(ledger.current,Rank(level,quality));
 ledger.Save(role);
}
// ItemSource 60021: only the five stone levels with an authored shop source.
// Zero prices disable offers. Purchase quotes expire on the world thread.
constexpr int Market=901950,BuyBase=901951;
constexpr int TokenStart=91000000,TokenEnd=91999999;
const std::array<int,5>& Prices(){
 static const auto prices=[](){
  std::array<int,5> x{};
  std::ifstream f("commonconfig/setting/ws_rift_shop.txt");
  for(auto& v:x)if(!(f>>v)||v<0||v>12000000)return std::array<int,5>{};
  f>>std::ws;if(!f.eof())x.fill(0);
  return x;
 }();
 return prices;
}
struct Quote{UINT32 session,npc;int index,token;INT64 expires;};
std::map<UINT32,Quote> quotes;
int Buy(CRole* role,int index){
 const auto& recipe=Recipes[index];const int gold=Prices()[index];
 auto* bag=role->GetItemBag();const auto* data=GetItemData(recipe.input);
 if(!data||gold<=0||role->GetLevel()<recipe.level||data->m_byDurType!=DURTYPE_STACK)return errItemCannotUse;
 if(bag->GetMoney(MONEYTYPE_02,TRUE)<gold)return errItemNotEnoughMoneytype02;
 UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);int slot=-1;INT64 own=0,weight=0;
 for(int c=0;c<CONSLOT_COUNT;++c)for(int i=0;i<sizes[c];++i){
  const auto* item=bag->GetItem(UINT8(c),UINT8(i));
  if(!item){if(c==CONSLOT_DEFAULT&&slot<0&&i<SlotLimit)slot=i;continue;}
  if(item->m_pTemplate->m_nTemplateID==recipe.input)own+=(std::max)(0,item->m_iteminfo.m_nCurDur);
  if(c==CONSLOT_DEFAULT)weight+=item->GetWeight();
 }
 if(slot<0)return errItemBagFull;
 if(data->m_nMaxOwn>0&&own>=data->m_nMaxOwn)return errItemCannotUse;
 if(weight+data->m_nWeight>role->GetAttr(catBagWeightLmt))return errItemBagTooHeavy;
 auto& manager=CItemMgr::GetInstance();auto* stone=manager.GenerateItem(data,1);if(!stone)return errItemUnknown;
 stone->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
 int result=bag->AddItemToDefaultCon(stone,CONSLOT_DEFAULT,UINT8(slot),ITEMLOG_EXCHANGE);
 if(result!=errSuccess){manager.DestroyItem(stone);return result;}
 result=bag->SubMoney(MONEYTYPE_02,gold,MONEYLOG_EXCHANGE,Appraiser);
 if(result!=errSuccess){
  LOG_CHECK_ERROR(bag->DeleteItemPos(CONSLOT_DEFAULT,UINT8(slot),1,ITEMLOG_EXCHANGE,Appraiser)==errSuccess);
  return result;
 }
 bag->CheckWeight();LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE));return errSuccess;
}
int Shop(CRole* role,CNpc* npc,int option){
 if(!ReadyForEntry(role))return errItemCannotUse;
 const auto now=CGameWorld::GetInstance().GetGameFrame();
 std::erase_if(quotes,[now](const auto& x){return x.second.expires<=now;});
 auto previous=quotes.extract(role->GetObjID());
 std::string text=Text(u8"<#Dft>【无相秘境】无相钥石商店。每次购买一枚绑定的未鉴定钥石。");
 if(option==Market){
  for(int i=0;i<5;++i)if(Prices()[i]>0&&role->GetLevel()>=Recipes[i].level){
   char line[128]{};
   snprintf(line,sizeof(line),Text(u8"<#SO:%d>%d级钥石（%d金币）<#SO/>"),BuyBase+i,Recipes[i].level,Prices()[i]);
   text+=line;
  }
 }else if(option>=BuyBase&&option<BuyBase+5){
  static int next=TokenStart;
  if(next>=TokenEnd)next=TokenStart;
  const int i=option-BuyBase;
  if(Prices()[i]<=0||role->GetLevel()<Recipes[i].level)return errItemCannotUse;
  const int token=++next;
  quotes.emplace(role->GetObjID(),Quote{role->GetSessionID(),npc->GetObjID(),i,token,now+30*GAME_FPS});
  char line[144]{};
  snprintf(line,sizeof(line),Text(u8"<#SO:%d>确认支付%d金币购买%d级钥石<#SO/>"),token,Prices()[i],Recipes[i].level);
  text+=line;
 }else{
  if(previous.empty()||previous.mapped().session!=role->GetSessionID()||previous.mapped().npc!=npc->GetObjID()||
     previous.mapped().token!=option)return errItemCannotUse;
  const int result=Buy(role,previous.mapped().index);
  if(result==errSuccess)Say(role,npc,u8"绑定钥石已放入普通背包。");
  return result;
 }
 CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text.c_str());return errSuccess;
}
void AddRiftServices(CRole* role,std::string& text){
 const auto ledger=ReadLedger(role);
 char summary[224]{};
 const int week=(CalendarDay()+3)/7;
 auto best=[&](int day,int tier){
  auto& b=ReadBoard(day);auto it=b.find(role->GetObjID());
  return it==b.end()?Score(tier):it->second.points;
 };
 snprintf(summary,sizeof(summary),Text(u8"本周最高评分%d，上周待领评分%d。每周一更新。"),
  best(week,ledger.current),ledger.previous?best(week-1,ledger.previous):0);
 text+=summary;text+=Text(u8"<#SO:902000>全服挑战周榜<#SO/>");
 for(int i=0;i<5;++i)if(Prices()[i]>0&&role->GetLevel()>=Recipes[i].level){
  text+=Text(u8"<#SO:901950>购买钥石<#SO/>");break;
 }
 if(!role->GetActivityRewardByIndex(1))text+=Text(u8"<#SO:901941>领取90点活跃酬勤礼盒<#SO/>");
 if(!ledger.claimed)text+=Text(u8"<#SO:901920>领取每日钥石<#SO/>");
 if(ledger.previous)text+=Text(u8"<#SO:901921>领取上周奖励<#SO/>");
 if(role->GetVariable(PendingLevel))text+=Text(u8"<#SO:901922>领取秘境通关奖励<#SO/>");
}
bool SpentToday(CRole* r){for(int m=41;m<=47;++m)if(r->GetDungeonEnterCount(m))return true;return r->GetDungeonEnterCount(72)!=0;}
bool FullParty(CScene* s,const Run& run){
 const auto& q=run.request;auto& world=CGameWorld::GetInstance();
 if(run.admitted.size()!=q.members.size())return false;
 if(q.team){auto* t=world.FindTeam(q.team);if(!t||t->GetLeaderID()!=q.owner||t->GetMemberCount()!=int(q.members.size()))return false;}
 else if(q.members.size()!=1)return false;
 for(const auto& m:q.members){auto* r=world.FindValidRole(m.id);if(!SameRole(r,m)||r->GetTeamID()!=q.team||r->GetScene()!=s||r->GetState()!=rsPlaying)return false;}
 return true;
}
bool JumpInto(CRole* r,const Config& c,int instance=0){const auto& p=c.points.front();return CGameWorld::GetInstance().JumpTo(r,c.map,instance,p.x*POINT_PER_CM,p.y*POINT_PER_CM,p.z*POINT_PER_CM,r->GetFaceDirection());}
bool UsableContent(const Config& c){
 for(int id:{2846,2847,2848,2849,2850,2851,2857,2858,2859,2860,2867,2805})
  if(!CDataManager<NPC_DATA>::GetInstance().GetData(id))return false;
 if(!CDataManager<DUNGEON_DATA>::GetInstance().GetData(c.map)||!CDataManager<NPC_DATA>::GetInstance().GetData(c.normal)||
  !CDataManager<NPC_DATA>::GetInstance().GetData(c.boss)||!CDataManager<NPC_DATA>::GetInstance().GetData(Entrance))return false;
 for(const int id:{2831,2832,2833,2834,2835,2836,2837,2838,2839,2840,2841,2842,2843,2844,2845,2852,2853,2854,2855,2856,2937,2938,2939,2940})
  if(!CDataManager<NPC_DATA>::GetInstance().GetData(id))return false;
 auto* data=CSceneFileMgr::GetInstance().GetStaticData(c.map);if(!data)return false;
 for(const auto& p:c.points){const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;if(!data->GetLowerGrid(p.x*POINT_PER_CM,p.y*POINT_PER_CM,(p.z+64)*POINT_PER_CM,zone,grid)||!zone||!grid||!data->CheckGrid(p.x*POINT_PER_CM,p.y*POINT_PER_CM,(p.z+64)*POINT_PER_CM))return false;}
 return true;
}
constexpr int EntryTicket=91195;
int TicketSlot(CRole* role){
 for(int slot=0;slot<SlotLimit;++slot){
  const auto* item=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(slot));
  if(item&&item->m_pTemplate&&item->m_pTemplate->m_nTemplateID==EntryTicket&&
     item->m_pTemplate->m_byDurType==DURTYPE_STACK&&item->m_iteminfo.m_nCurDur>=1)return slot;
 }
 return -1;
}
// World thread only. Validate every member before the first deletion and
// undo any successful ticket deductions if another item transaction fails.
bool Pay(CRole* leader,const Request& q){
 struct Charge{CRole* role;UINT8 slot;BOOL bound;};
 std::vector<Charge> charges;
 if(ContentData().ticket)for(const auto& member:q.members){
  auto* role=CGameWorld::GetInstance().FindValidRole(member.id);
  if(!SameRole(role,member))return false;
  int slot=TicketSlot(role);if(slot<0)return false;
  const auto* ticket=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(slot));
  charges.push_back({role,static_cast<UINT8>(slot),ticket->m_iteminfo.m_byBindType==BINDTYPE_BINDED});
 }
 size_t paid=0;
 for(const auto& entry:charges){
  if(entry.role->GetItemBag()->DeleteItemPos(CONSLOT_DEFAULT,entry.slot,1,ITEMLOG_IDENTIFY,Entrance)!=errSuccess)break;
  ++paid;
 }
 if(paid==charges.size()&&leader->GetItemBag()->DeleteItemPos(CONSLOT_DEFAULT,static_cast<UINT8>(q.slot),1,ITEMLOG_IDENTIFY,Entrance)==errSuccess)return true;
 while(paid){
  const auto& x=charges[--paid];
  LOG_CHECK_ERROR(x.role->GetItemBag()->AddItem(EntryTicket,1,ITEMLOG_IDENTIFY,Entrance,x.bound)==errSuccess);
 }
 return false;
}
void Start(CRole* role,CNpc* npc,int slot){
 auto& world=CGameWorld::GetInstance();const auto now=world.GetGameFrame();
 std::erase_if(pending,[now](const auto& x){return x.second.expires<=now;});
 std::erase_if(arrivals,[now](const auto& x){return x.second.expires<=now;});
 if(pending.contains(role->GetObjID())){Say(role,npc,u8"正在开启秘境，请稍候。");return;}
 const auto* item=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(slot));
 auto offer=offers.extract(role->GetObjID());
 if(!item||offer.empty()||offer.mapped().expires<=now||offer.mapped().npc!=npc->GetObjID()||
    offer.mapped().session!=role->GetSessionID()||!offer.mapped().guids.contains(slot)||
    offer.mapped().guids.at(slot)!=item->m_iteminfo.m_llGuid){
  Say(role,npc,u8"钥石已变动或菜单过期，请重新查看秘境大门。");return;
 }
 const auto* r=item&&item->m_pTemplate&&item->m_pTemplate->m_byType==ITEMTYPE_QUEST?FindStone(item->m_pTemplate->m_nTemplateID):nullptr;
 const auto roll=r?Describe(r,item->m_iteminfo.m_llGuid):Roll{};const auto* c=roll.arena;
 if(!c||AllRules().empty()||!UsableContent(*c)){Say(role,npc,u8"当前钥石不符合要求，或秘境暂不可用。");return;}
 Request q{role->GetTeamID(),role->GetObjID(),Instance(role->GetScene()),item->m_iteminfo.m_llGuid,slot,CalendarDay(),now+25*GAME_FPS,c,{},roll.quality,roll.affix};
 auto* team=world.FindTeam(q.team);
 if(q.team&&(!team||team->GetLeaderID()!=role->GetObjID()||team->GetMemberCount()>3)){Say(role,npc,u8"秘境支持1至3人，请由队长开启。");return;}
 auto add=[&](CRole* member){
  if(!ReadyForEntry(member)||member->GetScene()!=role->GetScene()||member->GetTeamID()!=q.team||member->CanInteract(npc)!=errSuccess||
   member->GetLevel()<r->level||member->GetLevel()>100||SpentToday(member)||member->GetVariable(PendingLevel))return false;
  if(ContentData().ticket&&TicketSlot(member)<0)return false;
  q.members.push_back({member->GetObjID(),member->GetSessionID()});return true;
 };
 if(team){for(int i=0;i<team->GetMaxMemberCount();++i){auto id=team->GetMemberTable(i).dwRoleID;if(id&&!add(world.FindValidRole(id))){Say(role,npc,u8"请确认全队在大门附近、等级、入场凭证和今日挑战次数。请先领取待领秘境奖励，并结束交易、摆摊或施法。");return;}}}
 else if(!add(role)){Say(role,npc,u8"请确认等级、入场凭证、今日挑战次数和待领秘境奖励，并结束交易、摆摊或施法。");return;}
 if(q.members.empty()||(team&&q.members.size()!=size_t(team->GetMemberCount())))return;
 pending.emplace(role->GetObjID(),std::move(q));
 if(!JumpInto(role,*c)){pending.erase(role->GetObjID());Say(role,npc,u8"无法开启秘境，本次未消耗钥石。");}
}
bool Scale(CNpc* npc,const Config& c,bool boss,int affix,int quality){
 if(!npc->SetLevel(c.route->level))return false;auto& a=npc->GetAttrList();
 auto set=[&](int key,int value){a.AddAttrBase(npc,key,value-a.ForceGetAttr(key));};
 const int attack=affix==1?Power[quality]:0;
 const int armor=affix==2?Power[quality]:0;
 const int hp=affix==3?Health[quality]:0;
 // Scale only instance enemies. Ordinary physical rolls still use accuracy vs agility.
 set(catAgility,boss?8:6);
 set(catMaxHp,(boss?c.bossHp:c.hp)+hp);
 set(catPhyAtk,c.attack*(boss?2:1)+attack);set(catMaxPhyAtk,c.maxAttack*(boss?2:1)+attack);
 set(catMagAtk,c.attack*(boss?2:1));set(catMaxMagAtk,c.maxAttack*(boss?2:1));
 set(catPhyDef,c.defense+armor);set(catMaxPhyDef,c.defense+armor);set(catMagDef,c.defense);set(catMaxMagDef,c.defense);
 npc->SetHp(a.ForceGetAttr(catMaxHp));npc->SetGenerateDrop(FALSE);return true;
}
bool SpawnWave(CScene* scene,Run& run,bool boss){
 const auto& c=*run.request.config;
 const int event=Special(run.request.guid);
 const int lords=event==5?2:1;
 const int last=boss?lords+(Has(run,6016)?2:0):Has(run,6011)?c.guards*2:Has(run,11012)?(std::max)(1,c.guards/2):c.guards;
 for(int i=1;i<=last;++i){
  const int point=boss?(i==1?c.guards+1:1+(i-2)%c.guards):1+(i-1)%c.guards;
  const auto& p=c.points[point];
  int id=boss?Lords[event]:c.normal;
  if(!boss&&event>=1&&event<=4)id=Lords[event]-4+(i-1)%4;
  if(!boss)id=GuardTemplate(run,i,id);
  if(!boss&&i==1&&SelectLaw(run,3011,3020))id=2805;
  if(boss&&Has(run,5063))id=2849;
  if(boss&&i>lords)id=2805;
  auto* n=scene->SpawnNpc(id,p.x*POINT_PER_CM,p.y*POINT_PER_CM,p.z*POINT_PER_CM,0,0,nullptr);
  if(!n||!Scale(n,c,boss&&i<=lords,0,0))return false;
  MonsterLaws(n,run,boss&&i<=lords);
  if(!boss&&i==1)run.elite=n->GetObjID();
  run.living.insert(n->GetObjID());
 }
 ++run.wave;return true;
}
void PruneTraps(CScene* scene,Run& run,INT64 now){
 std::erase_if(run.traps,[&](const Run::Trap& trap){
  auto* current=CGameWorld::GetInstance().FindNpc(trap.id);
  if(!current||current!=trap.actor||current->GetScene()!=scene||current->IsDead())return true;
  if(now<trap.until)return false;
  current->DeleteSelf();return true;
 });
}
void HazardPulse(CScene* scene,Run& run,INT64 now){
 PruneTraps(scene,run,now);
 if(!run.active||run.complete||run.living.empty()||now<run.trapAt)return;
 const auto& c=*run.request.config;
 const int count=(run.wave==1?3:1)+(Has(run,6014)?3:0);
 run.trapAt=now+((run.wave==1?40:20)-3*run.request.quality)*GAME_FPS;
 const auto seed=StoneMix(run.request.guid+run.pulse++);
 for(int i=0;i<count;++i){
  const int type=Has(run,5073)?2848:2937+int(StoneMix(seed+i)%4);
  const auto& p=c.points[1+(seed%c.guards+i)%c.guards];
  auto* actor=scene->SpawnNpc(type,p.x*POINT_PER_CM,p.y*POINT_PER_CM,p.z*POINT_PER_CM,0,0,nullptr);
  if(!actor)continue;
  if(!Scale(actor,c,false,0,0)){actor->DeleteSelf();continue;}
  if(int trap=SelectLaw(run,5071,5073)){
   auto* target=CGameWorld::GetInstance().FindValidRole(run.request.owner);
   if(target&&target->GetScene()==scene)NativeCast(actor,target,trap==5071?26750:trap==5072?5165:4209);
  }
  run.traps.push_back({actor->GetObjID(),actor,now+7*GAME_FPS});
 }
}
void Clear(CScene* scene,Run& run){
 if(run.complete||!run.active||run.wave!=2||!run.living.empty()||!FullParty(scene,run))return;
 auto& world=CGameWorld::GetInstance();
 for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);if(r->IsDead())return;}
 // Share one immutable score for all teammates. Only validated kills count.
 const INT64 remaining=(std::max)(INT64(0),run.expires-INT64(world.GetGameFrame()))/GAME_FPS;
 run.clearPoints=FinalScore(run)+int(2*(5*run.creditedKills+10*remaining));
 run.complete=true;PruneTraps(scene,run,INT64_MAX);ClearLaws(scene,run);AwardDrop(scene,run);
 for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);r->SetVariable(PendingLevel,10*run.request.config->route->level+run.request.quality);RecordClear(r,run.request.config->route->level,run.request.quality);SaveBoard(r,run);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);r->Say(r->GetObjID(),cltTvShow,(std::string(Text(u8"无相秘境已通关！本次评分 "))+std::to_string(run.clearPoints)+Text(u8"。秘境大门可领奖，51级起可向神秘学者领取本周评分奖励。")).c_str());}
 scene->Close(120*GAME_FPS);
}
int Claim(CRole* role){
 if(!ReadyForEntry(role))return errItemCannotUse;
 // Accept existing v103/v122 receipts as white tier.
 const int receipt=role->GetVariable(PendingLevel);
 const auto* r=FindLevel(receipt<100?receipt:receipt/10);
 const int quality=receipt<100?0:receipt%10;
 if(!r||quality>4)return errItemCannotUse;
 const auto prize=Material(r->level,quality);
 auto* bag=role->GetItemBag();const int result=bag->AddItem(prize.item,prize.count,ITEMLOG_QUEST_REWARD,Entrance,TRUE);
 if(result!=errSuccess)return result;
 // A pending receipt survives a full bag, normal disconnect and day rollover.
 role->SetVariable(PendingLevel,0);
 if(r->progress)role->SetVariable(r->progress,(std::max)(1,role->GetVariable(r->progress)));
 LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE));return errSuccess;
}
int ServiceReward(CRole* role,CNpc* npc,int option){
 if(!ReadyForEntry(role)||role->GetLevel()<30)return errItemCannotUse;
 if(option==AppraiserClaim){
  const int result=Claim(role);
  if(result==errSuccess)Say(role,npc,u8"秘境通关奖励已到账。");
  return result;
 }
 auto ledger=ReadLedger(role);
 int item=0,count=1;
 if(option==WeeklyPrize){
  if(!ledger.previous){Say(role,npc,u8"暂无可领取的上周挑战奖励。");return errSuccess;}
  // Rebuilt weekly policy: repeat the material tier of the best clear once.
  const auto prize=Material(35+5*((ledger.previous-1)/5),(ledger.previous-1)%5);
  item=prize.item;count=prize.count;ledger.previous=0;
 }else{
  if(ledger.claimed){Say(role,npc,u8"阁下今日已领取过秘境钥石啦。");return errSuccess;}
  if(option==DailyKey){
   std::string menu=Text(u8"<#Dft>【无相秘境】每日限领一枚绑定钥石，鉴定后可用。请选择等级。");
   for(int i=0;i<8;++i){
    const int level=35+5*i;
    if(level>role->GetLevel()&&i!=0)break;
    char line[96]{};snprintf(line,sizeof(line),Text(u8"<#SO:%d>领取%d级钥石<#SO/>"),DailySelect+i,level);
    menu+=line;
   }
   CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),menu.c_str());
   return errSuccess;
  }
  const int index=option-DailySelect;
  if(index<0||index>=8||(index&&role->GetLevel()<35+5*index))return errItemCannotUse;
  item=Recipes[index].input;ledger.claimed=1;
 }
 // Failed inventory transactions leave the persisted entitlement intact.
 const int result=role->GetItemBag()->AddItem(item,count,ITEMLOG_QUEST_REWARD,Appraiser,TRUE);
 if(result!=errSuccess)return result;
 ledger.Save(role);
 LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE));
 Say(role,npc,option==WeeklyPrize?u8"上周秘境挑战奖励已到账。":u8"领取秘境钥石成功！请再次与我对话鉴定钥石。");
 return errSuccess;
}
bool AtExit(CRole* role,CNpc* npc){
 if(!role||!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=Entrance||!role->GetScene()||role->GetScene()!=npc->GetScene())return false;
 if(role->GetScene()->GetSceneTempID()==Lobby)return true;
 auto i=instances.find(Instance(role->GetScene()));
 return i!=instances.end()&&i->second.exit==npc->GetObjID()&&i->second.admitted.contains(role->GetObjID())&&
  std::any_of(i->second.request.members.begin(),i->second.request.members.end(),[role](const Member& m){return SameRole(role,m);});
}
const char* EntranceText(CRole* role,CNpc* npc,std::string& out,int requestedPage=0){
 if(!AtExit(role,npc))return nullptr;
 out=Text(u8"<#Dft>【无相秘境】支持1至3人，每日一次。开启后全员到齐才消耗队长的一枚钥石；战斗开始后失败或退出不返还。消灭两波敌人后可领取对应材料奖励。\n");
 out+=Text(u8"<#SO:902000>全服挑战周榜<#SO/>");
 if(ContentData().ticket)out+=Text(u8"每人需一张副本入场券，次数与魔虫窟共用。入场券可从90点活跃酬勤礼盒中获得。");
 if(role->GetVariable(PendingLevel))out+=Text(u8"<#SO:901600>领取已通关秘境奖励<#SO/>");
 if(role->GetScene()->GetSceneTempID()!=Lobby){
  auto it=instances.find(Instance(role->GetScene()));
  if(it!=instances.end()){
   const auto& run=it->second;
   if(!run.complete&&Has(run,6017))out+=Text(u8"<#SO:902161>启动狩魔陷阱<#SO/>");
   if(run.complete&&!Has(run,11011))out+=Text(u8"<#SO:902162>拜访秘境商人<#SO/>");
   out+=Summary(run.laws);
  }
  out+=Text(u8"<#SO:901601>离开本次秘境<#SO/>");return out.c_str();}
 const auto now=CGameWorld::GetInstance().GetGameFrame();
 std::erase_if(offers,[now](const auto& x){return x.second.expires<=now;});
 auto& offer=offers[role->GetObjID()];
 offer={role->GetSessionID(),npc->GetObjID(),now+120*GAME_FPS,{}};
 std::vector<std::pair<int,int>> stones;
 for(int slot=0;slot<SlotLimit;++slot){const auto* i=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(slot));if(!i||!i->m_pTemplate||i->m_pTemplate->m_byType!=ITEMTYPE_QUEST)continue;const auto* r=FindStone(i->m_pTemplate->m_nTemplateID);if(!r)continue;
  stones.emplace_back(slot,r->level);
 }
 if(stones.empty()){
  out+=Text(u8"普通背包中没有已鉴定的35至70级钥石。");
  return out.c_str();
 }
 const int count=static_cast<int>(stones.size());
 const int pages=(count+StonesPerPage-1)/StonesPerPage;
 const int page=std::clamp(requestedPage,0,pages-1);
 for(int i=page*StonesPerPage;i<(std::min)(count,(page+1)*StonesPerPage);++i){
  const auto [slot,level]=stones[i];
  const auto* stone=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(slot));
  const auto roll=Describe(FindLevel(level),stone->m_iteminfo.m_llGuid);
  if(!roll.arena){out+=Text(u8"秘境配置未就绪。");break;}
  offer.guids.emplace(slot,stone->m_iteminfo.m_llGuid);
  const auto prize=Material(level,roll.quality);
  char choice[260]{};
  snprintf(choice,sizeof(choice),Text(u8"<#SO:%d>第%d格·%d级%s·%s（%s×%d）查看法则<#SO/>"),901700+slot,slot+1,level,Text(QualityNames[roll.quality]),Text(MapNames[roll.arena->map-41]),Text(prize.item==140001?u8"碎裂":prize.item==140002?u8"完整":u8"无瑕"),prize.count);
  out+=choice;
 }
 AppendPageNavigation(out,EntrancePageBase,page,pages);
 return out.c_str();
}
bool EntranceOption(CRole* role,CNpc* npc,int option,int& result){
 if(option==902161||option==902162){
  result=errNpcNotFound;
  if(!AtExit(role,npc)||role->GetScene()->GetSceneTempID()==Lobby||role->CanInteract(npc)!=errSuccess)return true;
  auto& run=instances.at(Instance(role->GetScene()));
  if(option==902162&&run.complete&&!Has(run,11011)){result=Shop(role,npc,Market);return true;}
  if(option!=902161||!Has(run,6017)||run.complete)return true;
  auto& world=CGameWorld::GetInstance();result=errSuccess;
  if(run.leverAt>world.GetGameFrame()){Say(role,npc,u8"狩魔陷阱尚在冷却。");return true;}
  const auto targets=run.living;
  for(auto id:targets){
   auto* n=world.FindNpc(id);
   if(n&&n->GetScene()==role->GetScene()&&NativeCast(role,n,26701))run.leverAt=world.GetGameFrame()+30*GAME_FPS;
  }
  return true;
 }
 if(option>=901700&&option<901700+SlotLimit){
  result=errItemCannotUse;
  if(!Here(role,npc,Entrance)||role->CanInteract(npc)!=errSuccess)return true;
  const int slot=option-901700;
  const auto offer=offers.find(role->GetObjID());
  const auto* item=role->GetItemBag()->GetItem(CONSLOT_DEFAULT,UINT8(slot));
  if(!item||!item->m_pTemplate||offer==offers.end()||!offer->second.guids.contains(slot)||offer->second.guids.at(slot)!=item->m_iteminfo.m_llGuid)return true;
  const auto* r=FindStone(item->m_pTemplate->m_nTemplateID);if(!r)return true;
  const auto roll=Describe(r,item->m_iteminfo.m_llGuid);if(!roll.arena)return true;
  Run preview{};preview.request.config=roll.arena;preview.request.quality=roll.quality;
  preview.laws=Laws(item->m_iteminfo.m_llGuid,roll.quality);
  if(preview.laws.empty())return true;
  auto description=Summary(preview.laws);
  char text[960]{};
  snprintf(text,sizeof(text),Text(u8"<#Dft>【无相秘境】%d级 · %s色 · %s\n挑战评分 %d    限时 %d 秒\n%s\n通关后请在出口领取材料。<#SO:%d>确认消耗第%d格钥石并挑战<#SO/><#SO:902160>返回秘境大门<#SO/>"),
   r->level,Text(QualityNames[roll.quality]),Text(MapNames[roll.arena->map-41]),FinalScore(preview),TimeLimit(preview),description.c_str(),EnterBase+slot,slot+1);
  CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text);result=errSuccess;return true;
 }
 const bool page=option>=EntrancePageBase&&option<EntrancePageBase+StonePageCount;
 if(!(option>=EnterBase&&option<EnterBase+SlotLimit)&&option!=ClaimOption&&option!=LeaveOption&&!page)return false;
 if(!AtExit(role,npc)){result=errNpcNotFound;return true;}
 result=role->CanInteract(npc);if(result!=errSuccess)return true;
 if(page){
  if(role->GetScene()->GetSceneTempID()!=Lobby){result=errNpcNotFound;return true;}
  std::string dialog;
  CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),EntranceText(role,npc,dialog,option-EntrancePageBase));
 }
 else if(option==ClaimOption){result=Claim(role);if(result==errSuccess)Say(role,npc,u8"秘境材料奖励已到账，挑战进度已保存。");}
 else if(option==LeaveOption){if(role->GetScene()->GetSceneTempID()!=Lobby)role->JumpToReturnPos();}
 else if(role->GetScene()->GetSceneTempID()==Lobby)Start(role,npc,option-EnterBase);
 return true;
}
}

#include "ws_wing_trial.inc"
#include "ws_sabac_event.inc"
#include "ws_tomb.inc"
#include "ws_guild_events.inc"
#include "ws_grain.inc"
void RoleEntered(CRole* role,CScene* scene){
    cqyh::brother::Enter(role);
    cqyh::brother::OnEntry(role,scene);
 if(scene&&scene->GetSceneTempID()==228&&role&&role->GetGuildID()==scene->GetSceneID()){auto* g=guild_events::Home(role);if(g&&g->GetVariable(110)>guild_events::Now())guild_week::Record(role,554);}
 sabac_event::Enter(role,scene);
 if(scene->GetSceneTempID()==wing_trial::Map){wing_trial::Enter(role,scene);return;}
 if(!BasicMap(scene->GetSceneTempID()))return;
 auto& world=CGameWorld::GetInstance();auto now=world.GetGameFrame();
 // In-instance relocation can re-enter this hook through the normal scene API.
 // Only a previously admitted role from the original session can keep its place.
 if(auto run=instances.find(Instance(scene));run!=instances.end()){
  const auto& state=run->second;
  if(state.request.day==CalendarDay()&&state.request.team==role->GetTeamID()&&
     state.admitted.contains(role->GetObjID())&&
     std::any_of(state.request.members.begin(),state.request.members.end(),
                 [role](const Member& member){return SameRole(role,member);}))return;
 }
 if(auto t=arrivals.extract(role->GetObjID());!t.empty()){
  const auto& a=t.mapped();auto run=instances.find(Instance(scene));
  if(a.expires>now&&a.instance==Instance(scene)&&SameRole(role,a.member)&&role->GetTeamID()==a.team&&run!=instances.end()&&run->second.request.day==CalendarDay())run->second.admitted.insert(role->GetObjID());
  else role->JumpToReturnPos();return;
 }
 auto ticket=pending.extract(role->GetObjID());if(ticket.empty()){role->JumpToReturnPos();return;}
 auto q=std::move(ticket.mapped());
 auto abort=[&](){if(!instances.contains(Instance(scene)))scene->Close(1);role->JumpToReturnPos();};
 if(q.day!=CalendarDay()||q.expires<=now||q.config->map!=scene->GetSceneTempID()||instances.contains(Instance(scene))||role->GetTeamID()!=q.team){abort();return;}
 if(q.team){auto* t=world.FindTeam(q.team);if(!t||t->GetLeaderID()!=role->GetObjID()||t->GetMemberCount()!=int(q.members.size())){abort();return;}}
 for(const auto& m:q.members){auto* r=world.FindValidRole(m.id);if(!SameRole(r,m)||r->GetTeamID()!=q.team||SpentToday(r)||r->GetVariable(PendingLevel)||
  (r!=role&&(!ReadyForEntry(r)||!r->GetScene()||Instance(r->GetScene())!=q.source))){abort();return;}}
 Run run{q,now+q.config->seconds*GAME_FPS,now+25*GAME_FPS,{role->GetObjID()},{},0,0,false,false};run.laws=Laws(q.guid,q.quality);run.expires=now+TimeLimit(run)*GAME_FPS;instances.emplace(Instance(scene),std::move(run));
 for(const auto& m:q.members)if(m.id!=role->GetObjID()){
  auto* r=world.FindValidRole(m.id);arrivals.insert_or_assign(m.id,Admission{m,q.team,Instance(scene),now+25*GAME_FPS});
  if(!JumpInto(r,*q.config,scene->GetSceneID()))arrivals.erase(m.id);
 }
}
void SceneTick(CScene* scene){
 if((CGameWorld::GetInstance().GetGameFrame()+scene->GetSceneID())%GAME_FPS==0){
  sabac_event::Tick(scene);
  tomb::Tick(scene);
  guild_events::Tick(scene);
  guild_beast::Tick(scene);
  gathering::Tick(scene);
 }
 if(scene->GetSceneTempID()==wing_trial::Map){wing_trial::Tick(scene);return;}

 if(!BasicMap(scene->GetSceneTempID()))return;auto& world=CGameWorld::GetInstance();auto now=world.GetGameFrame();if((now+scene->GetSceneID())%GAME_FPS)return;
 auto found=instances.find(Instance(scene));
 auto reject=[&](CRole* role)->BOOL{bool ok=found!=instances.end()&&found->second.admitted.contains(role->GetObjID())&&std::any_of(found->second.request.members.begin(),found->second.request.members.end(),[role](const Member& m){return SameRole(role,m);});if(role->GetState()==rsPlaying&&!ok)role->JumpToReturnPos();return TRUE;};scene->TraverseRole(reject);
 if(found==instances.end())return;auto& run=found->second;
 auto fail=[&](){
  for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);if(SameRole(r,m)&&r->GetScene()==scene)r->Say(r->GetObjID(),cltTvShow,run.active?Text(u8"本次秘境挑战未通关，正在返回无相之境。"):Text(u8"秘境未能开启，本次未消耗钥石，正在返回无相之境。"));}
  ClearLaws(scene,run);instances.erase(found);scene->Close(1);
 };
 if(run.complete)return;
 if(now>=run.expires||run.request.day!=CalendarDay()||(now>=run.joinUntil&&!FullParty(scene,run))){fail();return;}
 if(!run.active){
  if(!FullParty(scene,run))return;
  auto* leader=world.FindValidRole(run.request.owner);
  if(!leader||run.laws.empty()){fail();return;}
  auto* stone=leader->GetItemBag()->GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(run.request.slot));
  if(!stone||stone->m_iteminfo.m_llGuid!=run.request.guid||!stone->m_pTemplate||stone->m_pTemplate->m_nTemplateID!=run.request.config->route->stone){fail();return;}
  for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);if(!ReadyForEntry(r)||r->GetLevel()<run.request.config->route->level||r->GetLevel()>100||SpentToday(r)||r->GetVariable(PendingLevel)){fail();return;}}
  const auto& p=run.request.config->points.back();auto* exit=scene->SpawnNpc(Entrance,p.x*POINT_PER_CM,p.y*POINT_PER_CM,p.z*POINT_PER_CM,0,0,nullptr);
  if(!exit||!SpawnWave(scene,run,false)){fail();return;}run.exit=exit->GetObjID();
  if(!Pay(leader,run.request)){fail();return;}
  run.active=true;run.started=now;run.procAt=now+8*GAME_FPS;
  for(const auto& member:run.request.members)AddPlayerLaws(world.FindValidRole(member.id),run);
  for(const auto& member:run.request.members)cqyh::brother::TeamAward(world.FindValidRole(member.id),4);
  run.trapAt=now+(40-3*run.request.quality)*GAME_FPS;
  for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);r->UpdateDungeonEnterCount(run.request.config->map);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);r->Say(r->GetObjID(),cltTvShow,Text(u8"无相秘境已开启，钥石已消耗。请击败守卫与随后出现的首领。"));}
 }else if(!FullParty(scene,run)){fail();return;}else if(run.wave==1&&run.living.empty()){
  // All three authored rift handlers announce the boss ten seconds before it
  // appears. Keep this deadline local to this run; normal admission, timeout
  // and full-party checks above remain authoritative during the countdown.
  if(!run.bossAt){
   run.bossAt=now+10*GAME_FPS;
   for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);r->Say(r->GetObjID(),cltTvShow,Text(u8"10秒后，妖王将现身于秘境之中，请诸位小心应对！"));}
  }else if(now>=run.bossAt){
   if(!SpawnWave(scene,run,true)){fail();return;}
   run.bossAt=0;run.trapAt=now+(20-3*run.request.quality)*GAME_FPS;
   for(const auto& m:run.request.members){auto* r=world.FindValidRole(m.id);r->Say(r->GetObjID(),cltTvShow,Text(u8"秘境守卫已清除，最终首领出现了！"));}
  }
 }else Clear(scene,run);
 HazardPulse(scene,run,now);RuleTick(scene,run,now);
}
void SceneRemoved(CScene* scene){
 if(scene)sabac_event::Removed(scene);
 if(scene&&scene->GetSceneTempID()==wing_trial::Map){wing_trial::trials.erase(Instance(scene));return;}
 if(scene&&BasicMap(scene->GetSceneTempID())){const auto key=Instance(scene);if(instances.contains(key))ClearLaws(scene,instances.at(key));instances.erase(key);std::erase_if(arrivals,[key](const auto& x){return x.second.instance==key;});}}
void NpcDied(CNpc* npc,CRole* killer,int cause){
    if(cause!=cdrSuicide)cqyh::brother::Kill(killer,npc);
 if(cause!=cdrSuicide)guild_week::Died(npc,killer);
 if(cause!=cdrSuicide)tomb::Died(npc,killer);
 if(cause!=cdrSuicide)guild_beast::Died(npc,killer);
 if(npc&&npc->GetScene()&&npc->GetScene()->GetSceneTempID()==wing_trial::Map){wing_trial::Died(npc,killer,cause);return;}

 if(cause==cdrSuicide||!npc||!killer||!npc->GetScene()||!BasicMap(npc->GetScene()->GetSceneTempID())||npc->GetHostID()||npc->IsPet()||npc->IsSummoned()||!npc->IsDead()||npc->GetHp()>0)return;
 auto* scene=npc->GetScene();auto i=instances.find(Instance(scene));if(i==instances.end())return;auto& run=i->second;
 if(!run.active||run.complete||CGameWorld::GetInstance().GetGameFrame()>=run.expires||!FullParty(scene,run)||killer->GetScene()!=scene||killer->GetTeamID()!=run.request.team||
  !std::any_of(run.request.members.begin(),run.request.members.end(),[killer](const Member& m){return SameRole(killer,m);}))return;
 if(run.wave==2&&run.living.contains(npc->GetObjID())){run.deathX=npc->GetX();run.deathY=npc->GetY();run.deathZ=npc->GetZ();}
 if(!run.living.erase(npc->GetObjID()))return;
 ++run.creditedKills;
 if(run.wave==1&&run.living.size()%4==0){
  char progress[160]{};snprintf(progress,sizeof(progress),Text(u8"无相秘境：剩余守卫%u只。"),static_cast<unsigned>(run.living.size()));
  for(const auto& m:run.request.members){auto* r=CGameWorld::GetInstance().FindValidRole(m.id);r->Say(r->GetObjID(),cltTvShow,progress);}
 }
}

#include "ws_rift_combat.inc"
