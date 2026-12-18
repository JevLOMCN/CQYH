// Included after the run registry and before admission. Data is immutable after startup.
struct Rule{
 int id,weight,tier,rate,points;
 std::string name;
 std::vector<int> items;
};
using Catalog=std::map<int,Rule>;
const Catalog& AllRules(){
 static const Catalog result=[](){
  Catalog rules;std::ifstream file("commonconfig/setting/ws_rift_rules.txt");
  std::string line;
  while(std::getline(file,line)){
   if(line.empty()||line[0]=='#')continue;
   std::istringstream input(line);Rule r{};int count;
   if(!(input>>r.id>>r.name>>r.weight>>r.tier>>r.rate>>r.points>>count)||r.id<=0||r.id>11023||
     r.weight<0||r.weight>100||r.tier<0||r.tier>5||count<0||count>256||
     r.rate < -10000||r.rate>10000||r.points < -10000||r.points>10000||r.name.size()>64||r.name.find_first_of("<>")!=std::string::npos)return Catalog{};
   for(int n=0;n<count;++n){int item;if(!(input>>item)||item<=0)return Catalog{};if(GetItemData(item))r.items.push_back(item);}
   input>>std::ws;
   if(!input.eof()||!rules.emplace(r.id,std::move(r)).second)return Catalog{};
  }
  if(rules.size()!=171)return Catalog{};
  return rules;
 }();return result;
}
std::vector<int> Laws(UINT64 guid,int quality){
 const auto& data=AllRules();std::vector<int> out;
 if(data.empty())return out;
 auto random=[guid](int salt){return StoneMix(guid^(UINT64(salt)*0x55f54c24b62961c5ULL));};
 auto draw=[&](int low,int high,int salt){
  int total=0;std::vector<const Rule*> choices;
  for(auto it=data.lower_bound(low);it!=data.end()&&it->first<=high;++it){
   const auto& r=it->second;
   if(r.tier>quality+1||!r.weight||r.id==6015||r.id==5014||r.id==5024||r.id==5034||r.id==5044)continue;
   total+=r.weight;choices.push_back(&r);
  }
  if(!total)return;
  int pick=int(random(salt)%total);
  for(auto* rule:choices){if(pick<rule->weight){out.push_back(rule->id);return;}pick-=rule->weight;}
 };
 draw(1,7,33);
 int theme=out.empty()?0:out.front();
 if(theme==5&&random(101)%2==0)draw(1021,1026,34);
 else if(theme==6&&random(101)%2==0)draw(1011,1016,34);
 else if(theme==4&&random(101)%2==0)draw(1051,1055,34);
 else draw(1011,1055,34);
 const int special=Special(guid);
 constexpr int events[]={0,5014,5024,5034,5044,6015};
 if(special)out.push_back(events[special]);
 else if(theme>=1&&theme<=4&&random(102)%2==0)draw(5001+10*theme,5003+10*theme,35);
 else draw(5011,5073,35);
 if(random(100)%2==0)draw(2011,2105,36);else draw(3011,3063,36);
 if(quality>=1)draw(4011,4031,37);
 if(quality>=2){
  switch(random(38)%3){
   case 0:draw(6011,6017,39);break;
   case 1:draw(9011,9103,39);break;
   default:draw(11011,11023,39);break;
  }
 }
 if(random(40)%100<UINT64((theme==7?10:0)+quality*5))draw(10001,10045,41);
 return out;
}
int SelectLaw(const Run& r,int first,int last){
 for(int id:r.laws)if(id>=first&&id<=last)return id;
 return 0;
}
bool Has(const Run& r,int id){return SelectLaw(r,id,id)!=0;}
int TimeLimit(const Run& r){
 const int t=SelectLaw(r,9011,9103);
 return (std::max)(60,r.request.config->seconds+(t==9013?600:t==9011?-480:t==9103?-900:t?-600:0));
}
int FinalScore(const Run& r){
 int rate=10000,value=(r.request.config->route->level+r.request.quality)*100;
 for(int id:r.laws){const auto& rule=AllRules().at(id);rate+=rule.rate;value+=rule.points;}
 return (std::max)(1,int(INT64(value)*rate/10000));
}
std::string Summary(const std::vector<int>& laws){
 std::string text;
 for(int id:laws){
  if(!text.empty())text+=Text(u8"、");
  text+=AllRules().at(id).name;
 }
 return text;
}
// Weekly append-only receipts are local to this single world. Only completed
// runs enter the board. Keep best score per role, then earliest clear.
struct Standing{UINT32 id;int points,level,map;INT64 time;std::string name;};
using Board=std::map<UINT32,Standing>;
std::map<int,Board> boards;
std::string Filename(int week){return "ws_rift_week_"+std::to_string(week)+".tsv";}
bool Better(const Standing& a,const Standing& b){
 return a.points!=b.points?a.points>b.points:a.time!=b.time?a.time<b.time:a.id<b.id;
}
void Put(Board& board,const Standing& s){
 auto i=board.find(s.id);if(i==board.end()||Better(s,i->second))board[s.id]=s;
}
Board& ReadBoard(int week){
 if(!boards.contains(week)){
  auto& board=boards[week];std::ifstream f(Filename(week));std::string line;
  while(std::getline(f,line)){
   std::istringstream input(line);Standing row{};
   if(!(input>>row.id>>row.points>>row.level>>row.map>>row.time)||!row.id||!BasicMap(row.map)||!FindLevel(row.level)||row.points<=0)continue;
   std::getline(input>>std::ws,row.name);
   if(!row.name.empty()&&row.name.size()<=64&&row.name.find_first_of("<>\r\n\t")==std::string::npos)Put(board,row);
  }
 }
 return boards.at(week);
}
void SaveBoard(CRole* role,const Run& r){
 const int week=(CalendarDay()+3)/7;
 std::erase_if(boards,[week](const auto& pair){return pair.first<week-1;});
 auto& board=ReadBoard(week);
 Standing s{role->GetObjID(),r.clearPoints,r.request.config->route->level,r.request.config->map,CGameWorld::GetInstance().GetGameTime(),role->GetName()};
 for(auto& ch:s.name)if(ch=='<'||ch=='>'||static_cast<unsigned char>(ch)<32)ch='_';
 if(auto old=board.find(s.id);old!=board.end()&&!Better(s,old->second))return;
 std::ofstream f(Filename(week),std::ios::app);
 f<<s.id<<'\t'<<s.points<<'\t'<<s.level<<'\t'<<s.map<<'\t'<<s.time<<'\t'<<s.name<<std::endl;
 LOG_CHECK_ERROR(f.good());Put(board,s);
}
void ShowBoard(CRole* role,CNpc* npc,int option){
 int previous=option>=902080;
 const auto& b=ReadBoard((CalendarDay()+3)/7-previous);
 std::vector<Standing> rows;
 for(const auto& [_,row]:b)rows.push_back(row);
 std::sort(rows.begin(),rows.end(),Better);
 const int base=previous?902080:902000;
 const int pages=(std::max)(1,(std::min)(80,int((rows.size()+5)/6)));
 const int page=std::clamp(option-base,0,pages-1);
 std::string text=Text(previous?u8"<#Dft>【无相秘境】上周全服榜":u8"<#Dft>【无相秘境】本周全服榜");
 const auto me=std::find_if(rows.begin(),rows.end(),[role](const auto& s){return s.id==role->GetObjID();});
 text+=Text(u8"    我的名次  ")+(me==rows.end()?std::string(Text(u8"未上榜")):std::to_string(me-rows.begin()+1));
 text+=Text(u8"    第 ")+std::to_string(page+1)+"/"+std::to_string(pages)+Text(u8" 页\n");
 if(rows.empty())text+=Text(u8"该周暂无通关记录。");
 for(int i=page*6;i<(std::min)(int(rows.size()),page*6+6);++i){
  const auto& s=rows[i];char line[180]{};
  snprintf(line,sizeof(line),Text(u8"%02d    %s    %d分    %d级 · %s\n"),i+1,s.name.c_str(),s.points,s.level,Text(MapNames[s.map-41]));text+=line;
 }
 AppendPageNavigation(text,base,page,pages);
 text+=Text(previous?u8"<#SO:902000>本周榜<#SO/>":u8"<#SO:902080>上周榜<#SO/>");
 text+=Text(u8"<#SO:902160>返回秘境面板<#SO/>");
 CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text.c_str());
}

void AddPlayerLaws(CRole* role,Run& run){
 auto& changes=run.changes[role->GetObjID()];
 auto mod=[&](int attr,int delta){
  if(!delta)return;
  role->GetAttrList().AddAttrBase(role,attr,delta);
  changes.emplace_back(attr,delta);
 };
 const int id=SelectLaw(run,2011,2105);
 const int group=id/10,level=id%10;
 const int magnitude=level==1?10:level==2?25:50;
 if(group==201)mod(catMaxHp,-role->GetAttr(catMaxHp)*level/10);
 if(group==202){
  // Never zero physical accuracy. Keep the exact change for departure.
  const int acc=role->GetAttr(catAccurate);
  if(acc>1)mod(catAccurate,-(std::min)(acc-1,(acc*level+9)/10));
 }
 if(group==203){mod(catAgility,-(std::min)(role->GetAttr(catAgility),30+level*20));mod(catMagDodge,-role->GetAttr(catMagDodge)/2);}
 if(group==204)mod(catHolyDmg,magnitude);
 if((group>=205&&group<=209)||group==210){
  const int attr=catPhyAtk+2*(group==210?level-1:group-205);
  for(int a=attr;a<=attr+1;a++)mod(a,group==210?-role->GetAttr(a)/2:magnitude);
 }
 if(Has(run,4011)){mod(catDrugHpRecovery,-5000);mod(catDrugMpRecovery,-5000);}
 if(Has(run,4015))mod(catRunSpeed,-role->GetAttr(catRunSpeed)/5);
 if(Has(run,4031)){
  int boost=5*int(run.admitted.size());
  for(int a=catPhyDef;a<=catMaxArcheryAtk;++a)mod(a,boost);
 }
 if(role->GetHp()>role->GetAttr(catMaxHp))role->SetHp(role->GetAttr(catMaxHp));
}
void RemovePlayerLaws(CRole* role,Run& run){
 auto saved=run.changes.extract(role->GetObjID());if(saved.empty())return;
 for(const auto& [attr,value]:saved.mapped())role->GetAttrList().AddAttrBase(role,attr,-value);
}
void ClearLaws(CScene* scene,Run& run){
 for(const auto& member:run.request.members){
  auto* role=CGameWorld::GetInstance().FindValidRole(member.id);
  if(SameRole(role,member)&&role->GetScene()==scene)RemovePlayerLaws(role,run);
 }
}
int GuardTemplate(const Run& run,int i,int fallback){
 auto law=SelectLaw(run,5011,5063);
 if(Has(run,6012)&&i%2==0)return 2832;
 if(Has(run,6013)&&i%2==0)return 2831;
 switch(law){
 case 5011:case 5021:case 5031:return 2831+5*((law-5011)/10);
 case 5012:case 5022:case 5032:return 2832+5*((law-5012)/10);
 case 5013:case 5023:case 5033:return 2833+5*((law-5013)/10)+i%2;
 case 5041:return i%3==2?2857:2850+i%3;
 case 5042:return 2852+i%2;
 case 5043:return i%3==0?2855:2854;
 case 5051:return 2858+i%2;case 5052:return 2860;
 case 5061:return 2867;case 5062:return 2846;
 default:return fallback;
 }
}
void MonsterLaws(CNpc* n,const Run& run,bool boss){
 auto& attrs=n->GetAttrList();
 auto add=[&](int key,int value){attrs.AddAttrBase(n,key,value);};
 int id=SelectLaw(run,1011,1055),level=id%10;
 if(id>=1011&&id<=1046){
  constexpr int keys[]={catPhyAtk,catMagAtk,catPhyDef,catMagDef};
  constexpr int delta[]={0,5,10,20,30,40},magic[]={0,5,10,15,20,30};
  const int base=keys[id/10-101];
  for(int attr=base;attr<=base+1;++attr)add(attr,level==6?-n->GetAttr(attr)/5:base==catMagDef?magic[level]:delta[level]);
 }
 if(id>=1051&&id<=1055){constexpr int hp[]={0,100,300,500,800,1000};add(catMaxHp,hp[level]);n->SetHp(n->GetAttr(catMaxHp));}
 int hard=SelectLaw(run,9101,9103);
 if(hard&&(!boss||hard==9103))for(int a=catPhyDef;a<=catMaxMagDef;++a)add(a,hard==9101?10:20);
}
bool NativeCast(CCharacter* actor,CCharacter* target,int spell){
 auto* skill=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(spell,0,0);
 if(!skill||!actor||!target||actor->IsDead()||target->IsDead()||actor->GetScene()!=target->GetScene())return false;
 return actor->CastInstantSpell(actor,skill,target,target->GetX(),target->GetY(),target->GetZ())==errSuccess;
}
void RuleTick(CScene* scene,Run& run,INT64 now){
 if(!run.active||run.complete||run.living.empty())return;
 auto& world=CGameWorld::GetInstance();
 if(Has(run,4012))for(const auto& m:run.request.members){
  auto* role=world.FindValidRole(m.id);if(!SameRole(role,m)||role->IsDead()||role->GetScene()!=scene)continue;
  auto pos=std::make_pair(role->GetX(),role->GetY());
  auto& old=run.positions[m.id];
  if(old.first&&old!=pos&&role->GetHp()>1)role->ChangeHp(-(std::min)(role->GetHp()-1,(std::max)(1,role->GetAttr(catMaxHp)/200)),cdrSpell);
  old=pos;
 }
 const int rage=SelectLaw(run,11021,11023);
 if(rage&&run.wave==1){
  int rate=(std::min)(int((now-run.started)/(GAME_FPS*(rage==11023?60:120)))*(rage==11022?15:10),(rage-11021)*30+120);
  if(rate>run.rage){
   const auto& cfg=*run.request.config;
   for(auto id:run.living){
    auto* n=world.FindNpc(id);if(!n||n->IsDead()||n->GetScene()!=scene)continue;
    for(int a=catPhyAtk;a<=catMaxMagAtk;++a){
     const int amount=(a==catPhyAtk||a==catMagAtk)?cfg.attack:cfg.maxAttack;
     n->GetAttrList().AddAttrBase(n,a,amount*rate/100-amount*run.rage/100);
    }
   }
   run.rage=rate;
  }
 }
 int trigger=SelectLaw(run,3011,3020);
 if(!trigger||now<run.procAt)return;
 run.procAt=now+12*GAME_FPS;
 constexpr int spells[]={5291,26710,26720,4209,26730,26740,5837,26700,5193,5010};
 for(auto id:run.living){
  if(run.wave==1&&id!=run.elite)continue;
  auto* n=world.FindNpc(id);if(!n||n->GetScene()!=scene||n->IsDead())continue;
  for(const auto& member:run.request.members){
   auto* role=world.FindValidRole(member.id);
   if(SameRole(role,member)&&role->GetScene()==scene&&n->CanAttack(role)&&NativeCast(n,role,spells[trigger-3011]))break;
  }
 }
}
void AwardDrop(CScene* scene,Run& run){
 // Exactly one roll per instance; the normal native world drop path owns
 // generation, caps, the exclusion window and pickup.
 auto& q=run.request;
 auto spawn=[&](int item,int count){
  if(item<=0||count<=0)return;
  LOG_CHECK_ERROR(CDropGenerator::GetInstance().GenerateDrop(scene->GetServerGroup(),item,count,scene,
    run.deathX,run.deathY,run.deathZ,q.owner,FALSE));
 };
 int hard=SelectLaw(run,9101,9103);
 if(hard){
  const int index=(q.config->route->level-35)/5;
  spawn(Recipes[index].input,hard==9101?1:hard-9101+g_Random(2));
 }
 int bonus=SelectLaw(run,4021,4023);
 int chance=Has(run,4015)?10:bonus?5*(bonus-4020):0;
 int loot=SelectLaw(run,10001,10045);
 if(!loot&&chance&&g_Random(100)<chance)loot=10031;
 if(!loot)return;
 const auto& rule=AllRules().at(loot);
 int odds=100;
 if(loot==10002||loot==10012||loot==10015||loot==10022)odds=75;
 if(loot==10004||loot==10005||loot==10014||loot==10025)odds=25;
 if(loot==10040)odds=5;
 if(g_Random(100)>=odds+chance)return;
 
 if(!rule.items.empty())spawn(rule.items[g_Random(int(rule.items.size()))],loot==10024?2:1);
}

