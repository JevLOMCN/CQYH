// Ordinary local Sabac tournament. Mutations run on the game world thread.
namespace sabac_event {
constexpr int Honor=1953,Hall=95,Field=94,Start=72000,Length=1200;
struct Rates { int kill=5,advance=20,cups=2; };
const Rates& Rewards(){
 static const Rates rates=[]{
  Rates x; std::ifstream in("commonconfig/setting/ws_sabac_event.txt");
  if(!(in>>x.kill>>x.advance>>x.cups)||x.kill<0||x.kill>10000||x.advance<0||x.advance>10000||x.cups<0||x.cups>100)return Rates{};
  return x;
 }();
 return rates;
}
struct Fighter {
 UINT32 team=0;
 int job=0,power=0,points=0,owed=0,cups=0,buff=0;
 bool entered=false,top=false,champ=false;
};
struct Squad {
 std::vector<UINT32> ids;
 int field=-1,kills=0,lives=30,won=0,deadline=0;
 INT64 power=0;
 bool playing=true;
};
struct Room {
 int scene=0,lockUntil=0,bonus=0,next=0;
 UINT32 owner=0;
 bool spawned=false;
};
struct Season {
 int day=0,round=0,last=-1;
 std::map<UINT32,Fighter> players;
 std::map<UINT32,Squad> teams;
 Room fields[4];
 std::map<UINT32,Room> dreams;
} event;
struct Spot {int x,y,z;};
constexpr Spot gates[]={{1031,546,6448},{1089,548,6352},{1061,576,6352}};
constexpr Spot lobby={1010,143,4240},outside={927,506,6400};
constexpr Spot door[]={{1012,121,4544},{1043,425,9360},{1021,151,2064}};
constexpr Spot boss[]={{1018,121,4544},{1049,425,9360},{1027,151,2064}};
constexpr int bosses[]={5306,5283,5657};
int Clock(){auto& w=CGameWorld::GetInstance();return int((INT64(w.GetGameTime())+w.GetTimeZone())%86400);}
bool Scheduled(int day){int wd=(day+4)%7;return wd==1||wd==3;}
bool Registration(int day,int now){return Scheduled(day)&&now>=Start-Length&&now<Start;}
bool Battle(){return event.day==CalendarDay()&&event.round>=1&&event.round<=3&&Clock()>=Start+(event.round-1)*Length&&Clock()<Start+event.round*Length;}
bool Jump(CRole* r,int map,int scene,Spot p){
 return CGameWorld::GetInstance().JumpTo(r,map,scene,INT64(p.x*128+64)*POINT_PER_CM,INT64(p.y*128+64)*POINT_PER_CM,INT64(p.z)*POINT_PER_CM,r->GetFaceDirection());
}
void Back(CRole* r){
 if(r->IsDead())r->Revive(crtAtCurrentPos,RATE_MAX);
 if(!Jump(r,Hall,0,lobby))r->JumpToReturnPos();
}
Fighter* Player(CRole* r){
 auto it=event.players.find(r->GetObjID());
 return event.day==CalendarDay()&&it!=event.players.end()?&it->second:nullptr;
}
void Tell(CRole* r,const char* t){r->Say(r->GetObjID(),cltTvShow,t);}
void Pay(CRole* r,Fighter& p){
 if(!ReadyForEntry(r))return;
 bool changed=false;
 if(p.owed&&r->GetVariable(Honor)<=2000000000-p.owed){
  r->SetVariable(Honor,r->GetVariable(Honor)+p.owed);p.owed=0;changed=true;
 }
 if(p.cups&&r->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT)>0&&r->GetItemBag()->AddItem(90222,p.cups,ITEMLOG_QUEST_REWARD,6388,TRUE)==errSuccess){p.cups=0;changed=true;}
 if(p.top&&r->GetTitle().AddTitle(122)){p.top=false;changed=true;}
 if(p.champ&&r->GetTitle().AddTitle(123)){p.champ=false;changed=true;}
 if(changed)CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
}
void Award(Squad& t,bool advance){
 int value=advance?Rewards().advance:Rewards().kill;
 for(auto id:t.ids){
  auto& p=event.players.at(id);
  p.points+=value;p.owed+=value;
  if(advance)p.cups+=Rewards().cups;
  if(auto* r=CGameWorld::GetInstance().FindValidRole(id)){
   Pay(r,p);char buf[192];
   snprintf(buf,sizeof(buf),Text(u8"武道会%s，荣誉 +%d，奖杯 +%d。背包满请当日找道哥补领。"),advance?Text(u8"晋级"):Text(u8"击杀"),value,advance?Rewards().cups:0);
   Tell(r,buf);
  }
 }
}
void Register(CRole* r,CNpc* n){
 if(!Registration(CalendarDay(),Clock())){Say(r,n,u8"仅周一、周三19:40至20:00报名。");return;}
 if(event.day!=CalendarDay()){event=Season{};event.day=CalendarDay();}
 auto& w=CGameWorld::GetInstance();auto tid=r->GetTeamID();auto* team=w.FindTeam(tid);
 if(!tid||!team||team->GetLeaderID()!=r->GetObjID()||team->GetMemberCount()<5||event.teams.count(tid)){
  Say(r,n,u8"请由未报名的五人及以上队伍的队长报名。");return;
 }
 Squad t;std::vector<CRole*> members;
 for(int i=0;i<team->GetMaxMemberCount();++i){
  auto id=team->GetMemberTable(i).dwRoleID;if(!id)continue;
  auto* m=w.FindValidRole(id);
  if(!ReadyForEntry(m)||m->GetTeamID()!=tid||m->GetLevel()<30||m->GetScene()!=r->GetScene()||Player(m)||m->GetItemBag()->GetMoney(MONEYTYPE_02)<50000){
   Say(r,n,u8"全员须在备战厅、达到30级、未报名且各备5万金币。");return;
  }
  t.ids.push_back(id);members.push_back(m);t.power+=m->GetPow();
 }
 if(int(members.size())!=team->GetMemberCount())return;
 int paid=0;
 for(auto* m:members){
  if(m->GetItemBag()->SubMoney(MONEYTYPE_02,50000,MONEYLOG_QUEST_REWARD,6388)!=errSuccess){
   while(paid)members[--paid]->GetItemBag()->AddMoney(MONEYTYPE_02,50000,MONEYLOG_QUEST_REWARD,6388);
   Say(r,n,u8"报名扣费失败，已撤销本次报名。");return;
  }
  ++paid;
 }
 event.teams[tid]=t;
 for(auto* m:members){
  event.players[m->GetObjID()]={tid,int(m->GetClass()),m->GetPow()};
  CCliMessageHandler::GetInstance().DoSaveRole(m,FALSE);
  Tell(m,Text(u8"报名成功，请全员于20点前在备战厅等候传送。"));
 }
}
bool NearSpot(CRole* r,Spot p,int radius){
 INT64 x=r->GetX()/POINT_PER_CM-128*p.x-64,y=r->GetY()/POINT_PER_CM-128*p.y-64;
 return x*x+y*y<=INT64(radius)*radius*128*128;
}
bool Active(CRole* r,Fighter* p){
 if(!p||!Battle()||!r->GetScene()||r->GetScene()->GetSceneTempID()!=Field)return false;
 auto& t=event.teams.at(p->team);
 return t.playing&&t.field>=0&&p->entered&&event.fields[t.field].scene==r->GetScene()->GetSceneID();
}
bool Opponents(CRole* a,CRole* b){
 auto* x=Player(a);auto* y=Player(b);
 return Active(a,x)&&Active(b,y)&&a->GetScene()==b->GetScene()&&x->team!=y->team;
}
void Killed(CRole* a,CRole* b){
 if(!Opponents(a,b))return;
 auto& t=event.teams.at(Player(a)->team);++t.kills;Award(t,false);
}
void Send(CRole* r,int gate,bool dream){
 auto* p=Player(r);
 if(!p||!ReadyForEntry(r)||p->team!=r->GetTeamID()){Tell(r,Text(u8"请使用报名时的队伍进入。"));return;}
 auto& t=event.teams.at(p->team);
 if(dream?(!t.won||t.playing||Clock()>=t.deadline):(!Battle()||!t.playing||t.field<0)){
  Tell(r,Text(u8"当前没有入场资格或入口已关闭。"));return;
 }
 auto& room=dream?event.dreams[p->team]:event.fields[t.field];
 if(!room.scene&&room.lockUntil>Clock())return;
 if(!dream&&p->entered&&t.lives<=0){Tell(r,Text(u8"本轮复活次数已用完。"));return;}
 if(!room.scene){room.owner=r->GetObjID();room.lockUntil=Clock()+8;}
 int index=t.won-1;
 if(!Jump(r,dream?98-index:Field,room.scene,dream?door[index]:gates[gate])){
  room.lockUntil=0;Tell(r,Text(u8"传送失败，请稍后重试。"));
 }
}
void Enter(CRole* r,CScene* s){
 int map=s->GetSceneTempID();
 if(map!=Field&&(map<96||map>98))return;
 auto* p=Player(r);
 if(!p||p->team!=r->GetTeamID()){Back(r);return;}
 auto& t=event.teams.at(p->team);bool dream=map!=Field;
 if(dream?(t.playing||!t.won||map!=99-t.won||Clock()>=t.deadline):(!Battle()||!t.playing||t.field<0||(p->entered&&!t.lives))){Back(r);return;}
 auto& room=dream?event.dreams[p->team]:event.fields[t.field];
 if(!room.scene&&room.owner==r->GetObjID())room.scene=s->GetSceneID();
 if(room.scene!=s->GetSceneID()){Back(r);return;}
 if(dream){
  if(!room.spawned){
   int i=t.won-1;auto pos=boss[i];
   auto* npc=s->SpawnNpc(bosses[i],(128*pos.x+64)*POINT_PER_CM,(128*pos.y+64)*POINT_PER_CM,pos.z*POINT_PER_CM,0,0,nullptr);
   if(!npc){Back(r);return;}
   room.spawned=true;
   auto& attrs=npc->GetAttrList();
   attrs.AddAttrBase(npc,catMaxHp,-int(INT64(attrs.ForceGetAttr(catMaxHp))*4/5));
   npc->SetHp(attrs.ForceGetAttr(catMaxHp));
  }
 }else{
  if(p->entered)--t.lives;
  p->entered=true;
  Tell(r,Text(u8"五分钟后可占领皇宫。结束时先看占领，再比击杀数和战力。"));
 }
}
void Titles(){
 std::vector<UINT32> ranking;
 for(auto& [id,p]:event.players)if(p.points>0)ranking.push_back(id);
 std::sort(ranking.begin(),ranking.end(),[](UINT32 a,UINT32 b){
  auto& x=event.players.at(a);auto& y=event.players.at(b);
  return x.points!=y.points?x.points>y.points:x.power!=y.power?x.power>y.power:a<b;
 });
 std::map<int,int> jobs;
 for(auto id:ranking){
  auto& p=event.players.at(id);p.top=++jobs[p.job]<=5;p.champ=ranking.front()==id;
  if(auto* r=CGameWorld::GetInstance().FindValidRole(id))Pay(r,p);
 }
}
void Next(int now){
 auto& w=CGameWorld::GetInstance();
 std::vector<UINT32> pool;
 if(event.round){
  for(int i=0;i<(4>>(event.round-1));++i){
   UINT32 leader=0,holder=0;bool contested=false;auto& room=event.fields[i];
   for(auto& [id,t]:event.teams){
    if(!t.playing||t.field!=i)continue;
    if(!room.scene||!std::any_of(t.ids.begin(),t.ids.end(),[](UINT32 uid){return event.players.at(uid).entered;}))continue;
    if(!leader||t.kills>event.teams.at(leader).kills||(t.kills==event.teams.at(leader).kills&&t.power>event.teams.at(leader).power))leader=id;
    for(auto uid:t.ids){
     auto* r=w.FindValidRole(uid);
     if(!r||r->IsDead()||!r->GetScene()||r->GetScene()->GetSceneTempID()!=Field||r->GetScene()->GetSceneID()!=room.scene||!NearSpot(r,{1061,548,6352},5))continue;
     if(holder&&holder!=id)contested=true;
     holder=id;
    }
   }
   if(holder&&!contested)leader=holder;
   for(auto& [id,t]:event.teams){
    if(!t.playing||t.field!=i)continue;
    if(id==leader){++t.won;Award(t,true);}
    t.playing=id==leader&&event.round<3;
    if(!t.playing&&t.won)t.deadline=Start+Length*event.round+600;
    for(auto uid:t.ids)if(auto* r=w.FindValidRole(uid);r&&r->GetScene()){
     if(r->GetScene()->GetSceneTempID()==Field)Back(r);
     Tell(r,id==leader?Text(u8"本轮获胜！请在备战厅等候下一轮或向杰爷进入龙卫梦境。"):Text(u8"本轮结束，已晋级过的队伍可在十分钟内找杰爷进入龙卫梦境。"));
    }
   }
  }
 }
 for(auto& [id,t]:event.teams)if(t.playing){
  if(!event.round){
   int here=0;
   for(auto uid:t.ids)if(auto* r=w.FindValidRole(uid);r&&r->GetTeamID()==id&&r->GetScene()&&r->GetScene()->GetSceneTempID()==Hall)++here;
   if(!here){t.playing=false;continue;}
  }
  pool.push_back(id);
 }
 ++event.round;
 if(event.round==4){Titles();return;}
 for(auto& f:event.fields)f=Room{};
 int rooms=4>>(event.round-1);
 for(int i=int(pool.size());i>1;--i)std::swap(pool[i-1],pool[g_Random(i)]);
 int j=0;
 for(auto id:pool){
  auto& t=event.teams.at(id);t.field=j++%rooms;t.lives=30;t.kills=0;
  for(auto uid:t.ids){auto& p=event.players.at(uid);p.entered=false;p.buff=0;}
 }
}
void Removed(CScene* s){
 int map=s->GetSceneTempID();
 if(map==Field)for(auto& f:event.fields)if(f.scene==s->GetSceneID())f=Room{};
 if(map>=96&&map<=98)for(auto& [id,f]:event.dreams)
  if(f.scene==s->GetSceneID()&&map==99-event.teams.at(id).won){f.scene=0;f.lockUntil=0;}
}
void Tick(CScene* s){
 int map=s->GetSceneTempID(),now=Clock();
 if(map==147){
  static UINT64 last=0;
  if(last!=Instance(s)&&s->SpawnNpc(6387,118698*POINT_PER_CM,64865*POINT_PER_CM,outside.z*POINT_PER_CM,0,0,nullptr))last=Instance(s);
 }
 if(!event.teams.empty()&&event.day==CalendarDay()&&event.last!=now){
  event.last=now;
  while(event.round<4&&now>=Start+event.round*Length)Next(now);
  for(auto& [uid,p]:event.players)if(auto* r=CGameWorld::GetInstance().FindValidRole(uid);r&&r->GetScene()){
   if((p.owed||p.cups||p.top||p.champ)&&now%15==0)Pay(r,p);
   if(Battle()&&!p.entered&&event.teams.at(p.team).playing&&r->GetScene()->GetSceneTempID()==Hall&&r->GetTeamID()==p.team&&ReadyForEntry(r))
    Send(r,int(p.team%3),false);
  }
 }
 if(map!=Field&&(map<96||map>98))return;
 std::vector<CRole*> out;
 auto visit=[&](CRole* r)->BOOL{
  auto* p=Player(r);
  if(!p||r->IsDead()||p->team!=r->GetTeamID()||(map==Field&&!Active(r,p)))out.push_back(r);
  else if(map==Field){
   auto& t=event.teams.at(p->team);auto& f=event.fields[t.field];
   if(now>=f.next){
    f.bonus=1+g_Random(3);f.next=now+120;
    auto notify=[&](CRole* a)->BOOL{Tell(a,f.bonus==1?Text(u8"正门出现机缘，靠近可提升伤害。"):f.bonus==2?Text(u8"东门出现机缘，靠近可提升伤害。"):Text(u8"西门出现机缘，靠近可提升伤害。"));return TRUE;};s->TraverseRole(notify);
   }
   if(f.bonus&&NearSpot(r,gates[f.bonus-1],3)){p->buff=now+60;f.bonus=0;Tell(r,Text(u8"武道机缘，60秒内伤害提高30%。"));}
  }
  return TRUE;
 };s->TraverseRole(visit);
 for(auto* r:out)Back(r);
}
int Who(CRole* r,CNpc* n){
 if(!r||!n||!n->GetNpcData()||!r->GetScene()||r->GetScene()!=n->GetScene())return 0;
 int id=n->GetNpcData()->nTemplateID,map=r->GetScene()->GetSceneTempID();
 return ((map==147||map==102)&&id==6387)||(map==95&&(id==6388||id==6385))?id:0;
}
const char* Dialog(CRole* r,CNpc* n,std::string& text){
 switch(Who(r,n)){
 case 6387:return Text(u8"道可道，非常道，我就是道哥！请问勇士你是否想去武道会历练一番？<#SO:870701>进入武道会备战厅<#SO/><#INS:S55>关于武道会<#INS/>");
 case 6388:return Text(u8"周一、周三19:40至20:00，全员30级起，至少5人，每人5万金币。<#SO:870702>队长报名并缴费<#SO/><#SO:870703>进入武道会战场<#SO/><#SO:870704>查询战绩与补领奖励<#SO/><#SO:870705>离开备战厅<#SO/><#INS:S55>关于武道会<#INS/>");
 case 6385:return Text(u8"我旁边那哥们自称是道哥，这年头，有地位的都称爷！没错，我就是杰爷！<#SO:870704>荣誉与奖杯<#SO/><#SO:870706>进入龙卫梦境<#SO/><#INS:S56>关于获胜奖励<#INS/>");
 default:return nullptr;
 }
}
bool Select(CRole* r,CNpc* n,int op,int& result){
 if(op<870701||op>870709)return false;
 result=errNpcNotFound;int id=Who(r,n);
 if(!id||r->CanInteract(n)!=errSuccess||!ReadyForEntry(r))return true;
 result=errSuccess;
 if(id==6387){
  if(op==870701){
   if(r->GetLevel()<30)Say(r,n,u8"请达到30级后再来。");
   else if(!Jump(r,Hall,0,lobby))Say(r,n,u8"备战厅暂不可进入。");
  }
 }else if(op==870704){
  auto* p=Player(r);if(p)Pay(r,*p);
  auto* t=p?&event.teams.at(p->team):nullptr;
  char buf[240];snprintf(buf,sizeof(buf),Text(u8"荣誉 %d，当前积分 %d，队伍击杀 %d，剩余复活 %d 次，待发奖杯 %d 个。"),r->GetVariable(Honor),p?p->points:0,t?t->kills:0,t?t->lives:0,p?p->cups:0);
  CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),buf);
 }else if(id==6385){
  if(op==870706)Send(r,0,true);
 }else if(op==870702)Register(r,n);
 else if(op==870703)Say(r,n,u8"勇士，请选择你要去哪个门！<#SO:870707>正门<#SO/><#SO:870708>东门<#SO/><#SO:870709>西门<#SO/>");
 else if(op==870705)Jump(r,147,0,outside);
 else if(op>=870707)Send(r,op-870707,false);
 return true;
}
}
bool TournamentOpponents(CRole* a,CRole* b){return sabac_event::Opponents(a,b);}
void TournamentKill(CRole* a,CRole* b){sabac_event::Killed(a,b);}
