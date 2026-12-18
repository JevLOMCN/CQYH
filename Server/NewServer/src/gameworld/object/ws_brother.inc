#include <filesystem>
#include <iomanip>
#include "ws_brother.h"
#include "money_def.h"
#include "ws_brother_command.inc"
namespace cqyh::brother {
namespace ledger {
using Id=UINT32;
struct Entry{Id leader=0;int points=0,last=0,until=0,transfer=0,week=0,earned=0;std::string name;};
using Book=std::map<Id,Entry>;
struct Realm{bool loaded=false;Book rows;};
std::map<int,Realm> realms;
std::string Path(int realm){return "reports/ws-brother-"+std::to_string(realm)+".txt";}
int Now(){return int(CGameWorld::GetInstance().GetGameTime());}
Book* Read(CRole* r){
 if(!r)return nullptr;
 auto server=r->GetServerGroup();auto& state=realms[server];
 if(!state.loaded){
  auto path=Path(server);std::error_code ec;
  if(std::filesystem::exists(path,ec)){
   std::ifstream in(path);std::string tag;int count;
   if(!(in>>tag>>count)||tag!="BR1"||count<0||count>100000)return nullptr;
   Book test;
   for(int i=0;i<count;++i){
    Id uid=0;Entry a;
    if(!(in>>uid>>a.leader>>a.points>>a.last>>a.until>>a.transfer>>a.week>>a.earned>>std::quoted(a.name))||!uid||a.points<0||a.points>10000000||!test.emplace(uid,a).second)return nullptr;
   }
   for(auto& [id,e]:test)if(e.leader&&(!test.contains(e.leader)||test.at(e.leader).leader!=e.leader))return nullptr;
   state.rows.swap(test);
  }else if(ec)return nullptr;
  state.loaded=true;
 }
 return &state.rows;
}
bool Save(CRole* r,Book& next){
 auto path=Path(r->GetServerGroup()),tmp=path+".tmp";auto b=Read(r);if(!b)return false;
 std::ofstream out(tmp,std::ios::trunc);
 out<<"BR1 "<<next.size()<<"\n";
 for(auto& [id,e]:next)out<<id<<' '<<e.leader<<' '<<e.points<<' '<<e.last<<' '<<e.until<<' '<<e.transfer<<' '<<e.week<<' '<<e.earned<<' '<<std::quoted(e.name)<<'\n';
 out.close();
 if(!out||!MoveFileExA(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return false;
 b->swap(next);return true;
}
Id Lead(CRole* r){auto b=Read(r);return b&&b->contains(r->GetObjID())?b->at(r->GetObjID()).leader:0;}
void Sync(CRole* r){
 auto b=Read(r);if(!b||!b->contains(r->GetObjID()))return;
 int points=b->at(r->GetObjID()).points;
 if(r->GetVariable(1067)!=points){r->SetVariable(1067,points);CCliMessageHandler::GetInstance().DoUpdateRoleVariable(r,1067);}
}
const char* T(const char8_t* p){return reinterpret_cast<const char*>(p);}
bool Here(CRole* r,CNpc* n){return n&&r&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==4811&&r->GetScene()&&n->GetScene()==r->GetScene()&&(r->GetScene()->GetSceneTempID()==143||r->GetScene()->GetSceneTempID()==147);}
struct Invite{Id head;int until;};
std::map<Id,Invite> invitations;
}
bool Same(CRole* a,CRole* b){return a&&b&&a!=b&&a->GetServerGroup()==b->GetServerGroup()&&ledger::Lead(a)&&ledger::Lead(a)==ledger::Lead(b);}
int Members(CRole* r){auto l=ledger::Lead(r);int sum=0;if(l)for(auto& [id,e]:*ledger::Read(r))sum+=e.leader==l;return sum;}
int Total(CRole* r){auto l=ledger::Lead(r);int sum=0;if(l)for(auto& [id,e]:*ledger::Read(r))if(e.leader==l)sum+=e.points;return sum;}
bool CreditWine(CRole* a,CRole* b){
 if(!Same(a,b))return false;
 auto next=*ledger::Read(a);
 for(auto r:{a,b}){auto& e=next[r->GetObjID()];if(e.points>9999900)return false;e.points+=100;}
 if(!ledger::Save(a,next))return false;
 ledger::Sync(a);ledger::Sync(b);return true;
}
void Enter(CRole* r){
 using namespace ledger;
 auto head=Lead(r);if(!head){Sync(r);return;}
 auto next=*Read(r);auto now=Now();auto uid=r->GetObjID();
 if(now-next[uid].last>300){
  next[uid].last=now;next[uid].name=r->GetName();
  if(head!=uid&&now-next[head].last>=604800&&!CGameWorld::GetInstance().FindValidRole(head)){
   Id successor=uid;
   for(auto& [id,e]:next)if(e.leader==head&&id!=head&&id<successor)successor=id;
   for(auto& [id,e]:next)if(e.leader==head){e.leader=successor;e.transfer=now;}
  }
  Save(r,next);
 }
 Sync(r);
}
void Award(CRole* r,int amount){
 using namespace ledger;
 if(!Lead(r))return;
 auto next=*Read(r);auto& e=next[r->GetObjID()];int week=((Now()+CGameWorld::GetInstance().GetTimeZone())/86400+3)/7;
 if(week!=e.week){e.earned=0;e.week=week;}
 amount=(std::min)({amount,1000-e.earned,10000000-e.points});if(amount<=0)return;
 e.points+=amount;e.earned+=amount;if(Save(r,next))Sync(r);
}
bool Together(CRole* r){
 if(!r||!r->GetScene()||!r->GetTeamID()||!ledger::Lead(r))return false;
 auto& world=CGameWorld::GetInstance();auto team=world.FindTeam(r->GetTeamID());
 if(!team)return false;
 for(int i=0;i<team->GetMaxMemberCount();++i){
  auto id=team->GetMemberTable(i).dwRoleID;if(!id||id==r->GetObjID())continue;
  auto other=world.FindValidRole(id);
  if(other&&other->GetTeamID()==r->GetTeamID()&&other->GetScene()==r->GetScene()&&Same(r,other))return true;
 }
 return false;
}
void TeamAward(CRole* r,int task){
 if(task>=4&&task<=11&&Together(r))Award(r,50);
}
void OnEntry(CRole* r,CScene* scene){
 if(!r||!scene||scene->GetSceneTempID()!=72||!Together(r))return;
 // Shared entry can deliver separate callbacks. Credit each present brother once per instance.
 auto& world=CGameWorld::GetInstance();auto team=world.FindTeam(r->GetTeamID());
 if(!team)return;
 for(int i=0;i<team->GetMaxMemberCount();++i){
  auto id=team->GetMemberTable(i).dwRoleID;if(!id)continue;
  auto m=world.FindValidRole(id);
  if(!m||m->GetScene()!=scene||m->GetTeamID()!=r->GetTeamID()||(m!=r&&!Same(r,m)))continue;
  int day=(ledger::Now()+world.GetTimeZone())/86400;
  int stamp=day*128+int(m->GetDungeonEnterCount(72));
  if(!m->GetDungeonEnterCount(72)||m->GetVariable(1889)==stamp)continue;
  m->SetVariable(1889,stamp);TeamAward(m,4);CCliMessageHandler::GetInstance().DoSaveRole(m,FALSE);
 }
}
void Kill(CRole* r,CNpc* n){
 if(!r||!n||n->IsPet()||n->IsSummoned()||n->GetHostID()||!n->IsDead()||!ledger::Lead(r))return;
 if(n->GetScene()&&n->GetScene()==r->GetScene()&&n->GetScene()->GetSceneTempID()==229&&n->GetNpcData()&&n->GetQuality()==nqElite){
  int elites=r->GetVariable(1890)+1;r->SetVariable(1890,elites%5);
  if(elites>=5)Award(r,10);
 }
 int count=r->GetVariable(1885)+1;
 r->SetVariable(1885,count%1000);if(count>=1000)Award(r,10);
}

const char* Dialog(CRole* r,CNpc* n,std::string& s){
 using namespace ledger;if(!Here(r,n))return nullptr;
 auto b=Read(r);if(!b)return T(u8"兄弟会记录暂不可用，请稍后再试。");
 auto me=r->GetObjID(),head=Lead(r);
 if(!head){
  s=T(u8"阁下似乎仍在孤身奋勇，是否有意自建或加入兄弟会？<#SO:877001>使用金兰谱创建兄弟会<#SO/><#SO:877002>寻找兄弟会<#SO/>");
  if(auto i=invitations.find(me);i!=invitations.end()&&i->second.until>=Now()&&b->contains(i->second.head)){
   s+=T(u8"<br>邀请人：");s+=b->at(i->second.head).name;s+=T(u8"<#SO:877004>同意结义<#SO/><#SO:877005>拒绝邀请<#SO/>");
  }
 }else{
  s=T(u8"阁下找我有何事？<br>大哥：");s+=b->at(head).name;
  s+=T(u8"<br>个人情谊 ")+std::to_string(b->at(me).points)+T(u8"，本会情谊 ")+std::to_string(Total(r));
  s+=T(u8"<#SO:877006>查看兄弟<#SO/><#SO:877007>领取情谊奖励<#SO/><#SO:877100>兄弟令制作、修复与进阶<#SO/>");
  if(head==me)s+=T(u8"<#SO:877003>邀请同队成员结义<#SO/><#SO:877008>兄弟让贤<#SO/><#SO:877009>解散兄弟会<#SO/>");
  else s+=T(u8"<#SO:877010>退出兄弟会<#SO/>");
 }
 s+=T(u8"<#PC:rlActivity23><#UI:OpenRankListEx>查看本轮排行<#UI/><#INS:S108>关于兄弟会<#INS/>");return s.c_str();
}
bool Select(CRole* r,CNpc* n,int option,int& result){
 using namespace ledger;
 if(option<877000||option>=877200)return false;
 result=errNpcNotFound;if(!Here(r,n))return true;
 result=r->CanInteract(n);if(result!=errSuccess)return true;
 if(r->IsDead()||r->GetMoveState()==CMS_STALL||r->GetTrade()->IsTrading()){result=errItemCannotUse;return true;}
 if(option>=877100)return Command(r,n,option,result);
 auto& h=CCliMessageHandler::GetInstance();
 auto show=[&](const std::string& s){h.DoOpenDialog(r,n->GetObjID(),s.c_str());return true;};
 auto say=[&](const char8_t* msg){return show(T(msg));};
 auto b=Read(r);if(!b)return say(u8"兄弟会记录暂不可用。");
 auto uid=r->GetObjID(),head=Lead(r);int now=Now(),op=option-877000;
 auto& world=CGameWorld::GetInstance();auto team=world.FindTeam(r->GetTeamID());
 auto next=*b;auto& me=next[uid];me.name=r->GetName();
 auto save=[&](){
  if(!Save(r,next))return say(u8"保存失败，操作未生效。");
  Sync(r);h.DoSaveRole(r,FALSE);std::string text;Dialog(r,n,text);return show(text);
 };
 if(!op){std::string text;Dialog(r,n,text);return show(text);}
 if(!head){
  if(op==5){invitations.erase(uid);return say(u8"已拒绝邀请。");}
  if(op==2){
   std::string a=T(u8"请与下列大哥组队，由大哥在结义官处邀请你，收到邀请后再来找我确认。");
   for(auto& [id,e]:*b)if(id==e.leader&&world.FindValidRole(id)&&a.size()<480)a+="<br>"+e.name;
   return show(a);
  }
  if(me.until>now)return say(u8"离开兄弟会不足24小时，暂时无法加入。");
  if(op==1)return say(u8"创建将消耗一本金兰谱，并由你担任大哥。<#SO:877011>确认创建<#SO/><#SO:877000>取消<#SO/>");
  if(op==11){
   auto* bag=r->GetItemBag();
   if(bag->GetItemCount(80013,FALSE)<1||bag->DeleteItemId(80013,1,ITEMLOG_EXCHANGE,FALSE,4811)!=errSuccess)return say(u8"请先到主城杂货店购买金兰谱。");
   me.leader=uid;me.last=now;
   if(!Save(r,next)){bag->AddItem(80013,1,ITEMLOG_EXCHANGE,4811,FALSE);return say(u8"创建失败，金兰谱已退回。");}
   invitations.erase(uid);Sync(r);h.DoSaveRole(r,FALSE);return say(u8"兄弟会创建成功，请与希望结拜的玩家组队后再来招募。");
  }
  if(op==4){
   auto p=invitations.extract(uid);if(!p||p.mapped().until<now)return say(u8"邀请已失效。");
   auto leader=world.FindValidRole(p.mapped().head);
   if(!leader||!team||leader->GetTeamID()!=r->GetTeamID()||leader->GetScene()!=r->GetScene()||Lead(leader)!=p.mapped().head||Members(leader)>=10)return say(u8"请确认大哥仍在同队同场景且兄弟会未满。");
   me.leader=p.mapped().head;me.last=now;return save();
  }
  return say(u8"请先创建或加入兄弟会。");
 }
 if(op==6){
  std::string a=T(u8"本会兄弟及个人情谊");
  for(auto& [id,e]:*b)if(e.leader==head)a+="<br>"+e.name+" "+std::to_string(e.points);
  return show(a);
 }
 if(op==3&&head==uid){
  if(!team||Members(r)>=10)return say(u8"请先组队并确认兄弟会未满。");
  int sent=0;std::erase_if(invitations,[now](const auto& p){return p.second.until<now;});
  for(int i=0;i<team->GetMaxMemberCount();i++){
   Id id=team->GetMemberTable(i).dwRoleID;if(!id||uid==id)continue;
   auto m=world.FindValidRole(id);if(!m||m->GetScene()!=r->GetScene()||Lead(m)||m->GetTeamID()!=r->GetTeamID())continue;
   invitations[id]={uid,now+120};++sent;
   m->Say(id,cltTvShow,T(u8"队友邀请你结拜，请在两分钟内与兄弟结义官对话确认。"));
  }
  return sent?say(u8"已发出邀请，请队友在结义官处确认。"):say(u8"同一场景内没有可邀请的队友。");
 }
 if(op==7)return say(u8"情谊奖励每种仅可领取一次。<#SO:877021>志同道合：兄弟协助令图纸<#SO/><#SO:877022>肝胆相照：兄弟召唤令图纸<#SO/><#SO:877023>情同手足：兄弟同心令图纸<#SO/>");
 if(op>=21&&op<=23){
  constexpr int threshold[]={4000,30000,50000},items[]={22002,22001,22003};int i=op-21;
  if(Total(r)<threshold[i])return show(T(u8"兄弟会总情谊需达到 ")+std::to_string(threshold[i]));
  int mask=r->GetVariable(1886);
  if(mask&(1<<i))return say(u8"已领取过这份奖励。");
  result=r->GetItemBag()->AddItem(items[i],1,ITEMLOG_QUEST_REWARD,4811,TRUE);
  if(result==errSuccess){r->SetVariable(1886,mask|(1<<i));h.DoSaveRole(r,FALSE);return say(u8"图纸已放入背包。");}
  return true;
 }
 if(op==8&&uid==head){
  std::string a=T(u8"请选择接任大哥的兄弟。");int j=0;
  for(auto& [id,e]:next)if(e.leader==head&&id!=head)a+="<#SO:"+std::to_string(877030+j++)+">"+e.name+"<#SO/>";
  return j?show(a):say(u8"尚无其他兄弟。");
 }
 if(op>=30&&op<40&&uid==head){
  if(me.transfer&&now-me.transfer<86400)return say(u8"上次让贤不足24小时。");
  int j=0;Id to=0;for(auto& [id,e]:next)if(e.leader==head&&id!=head&&j++==op-30)to=id;
  if(!to)return say(u8"请重新选择。");
  for(auto& [id,e]:next)if(e.leader==uid){e.leader=to;e.transfer=now;}
  return save();
 }
 if((op==9&&head==uid)||(op==10&&head!=uid))
  return say(u8"离开将清空个人情谊，24小时内不能再加入。<#SO:877012>确认退出或解散<#SO/><#SO:877000>取消<#SO/>");
 if(op==12){
  bool dismiss=uid==head;
  if(dismiss&&Members(r)>1)return say(u8"请先让贤或由其他成员自行退出。");
  me.until=now+86400;me.points=0;me.leader=0;me.transfer=0;
  if(!Save(r,next))return say(u8"保存失败。");
  r->SetVariable(1885,0);Sync(r);h.DoSaveRole(r,FALSE);return say(u8"已离开兄弟会。");
 }
 return say(u8"请重新打开结义官对话。");
}
}
