// World thread only. Every encounter is local to a scene instance and a spawn.
namespace boss_fields {
struct Plan {int family,first,second,third;};
Plan Lookup(int id){
 switch(id){
 case 350:case 5706:return {350,6518};
 case 1584:case 5268:case 5646:case 5701:return {5268,5892};
 case 5278:case 5647:case 5702:case 2431:case 3371:
 case 5331:case 5332:case 5333:case 5334:case 5335:return {5278,3710,3712};
 case 5297:case 5650:case 5704:case 2432:case 5101:return {5297,5790,5794};
 case 5287:case 5648:case 5703:case 5632:return {5287,5911,5914};
 case 5283:case 5651:case 5709:return {5283,5922,5923,5921};
 case 5273:return {5273,5928,5930};
 case 5657:return {5657,3824};
 case 5306:case 5707:return {5306,3832};
 case 5148:return {5148,5843,5844,5845};
 case 5500:case 5708:case 5241:return {5500,5672};
 case 5637:return {5637,5509};
 case 5376:return {5376,5935};
 case 3370:return {3370,3769};
 case 3374:return {3374,3644};
 case 3375:case 5635:return {3375,3831};
 case 3359:case 3379:return {3359};
 case 3380:return {3380};
 case 2708:return {2708,3838,3840};
 case 5751:return {5751,3860,3861};
 case 5761:return {5761,3884};
 case 5841:return {5841,4754,4756};
 case 5842:return {5842};
 case 2967:return {2967,4354};
 case 2791:return {2791,4329,4326};
 case 2766:case 2788:return {2788,4023};
 case 2767:case 2789:return {2789,4042};
 case 2768:return {2768,4014};
 case 2730:return {2730,4106};
 case 2430:case 2433:case 5705:case 2968:case 5634:return {id};
 default:return {};
 }
}
int Kind(CCharacter* c){
 if(auto i=cliff::Kind(c))return i;
 if(!c||c->GetObjType()!=otNpc)return 0;
 auto* n=static_cast<CNpc*>(c);
 if(!n->GetNpcData()||n->IsPet())return 0;
 int i=n->GetNpcData()->nTemplateID;
 return i==2968||i==959||i==2721||i==2722?i:0;
}
struct Fight {
 INT64 seen=0,next=0,shield=0,immune=0,hatch=0,storm=0,trail=0,roar=0;
 int phase=0,step=0;
 std::vector<UINT32> adds,marked;
};
std::map<UINT64,std::map<UINT32,Fight>> areas;
Fight& Touch(CCharacter* n,INT64 now){
 auto& g=areas[Key(n->GetScene())][n->GetObjID()];
 g.seen=now;if(!g.next)g.next=now+5*GAME_FPS;
 return g;
}
void Summon(CNpc* n,Fight& g,CRole* t,int kind,int count){
 auto* s=n->GetScene();
 for(int j=0;j<16&&count>0&&g.adds.size()<18;++j){
  static constexpr int grid[][2]={{2,0},{-2,0},{0,2},{0,-2},{2,2},{-2,-2},{2,-2},{-2,2}};
  auto& p=grid[j%8];int k=j/8+(kind==9288||kind==9289?3:1);
  INT64 x=n->GetX()+k*p[0]*GRID_WIDTH,y=n->GetY()+k*p[1]*GRID_WIDTH;
  const ZONE_DATA* z=nullptr;const GRID_DATA* cell=nullptr;
  if(!s->GetLowerGrid(x,y,n->GetZ()+GRID_WIDTH,z,cell)||!cell||cell->bBlockMove||cell->bOutOfPoly)continue;
  if(std::any_of(g.adds.begin(),g.adds.end(),[&](UINT32 id){auto* a=cliff::Actor(s,id);return a&&a->GetX()==x&&a->GetY()==y;}))continue;
  auto* a=s->SpawnNpc(kind,x,y,cell->uHighLayer*GRID_LAYER_HEIGHT,n->GetFaceDirection(),n->GetObjID(),nullptr);
  if(!a)continue;
  a->SetIsSummoned(TRUE);a->SetGenerateDrop(FALSE);g.adds.push_back(a->GetObjID());--count;
  if(kind!=9289&&a->CanAttack(t)){a->GetThreatList().ModifyThreatValue(t,100);if(auto* ai=a->GetAIProcessor())ai->SetTargetID(t->GetObjID());}
 }
}
void Prepare(CCharacter* c,CSpellInstance* cast){
 if(cast->GetExParam()->m_nX[3]==cliff::Extra)return;
 int i=Kind(c),id=cast->GetID();
 if(!Lookup(i).family&&i!=959&&i!=2721&&i!=2722)return;
 switch(id){
 case 3858:case 3859:case 3880:case 3887:case 4755:case 5931:case 3868:case 3894:
  cast->SetAttr(satOnCast,0);break;
 case 6523:case 6519:case 6520:case 6521:case 5166:case 3973:case 5500:case 5507:case 5504:case 5506:
 case 5887:case 5926:case 5927:case 5889:case 5916:case 5917:case 3821:case 3822:case 3823:case 3825:
 case 3874:case 3876:case 3879:case 3881:case 3882:case 3883:case 3888:case 5933:case 5934:
 case 3890:case 3891:case 4320:case 4323:case 4324:case 4325:case 4356:case 4357:case 4358:
 case 4011:case 4012:case 4021:case 4022:case 4040:case 4041:
  if(!cast->GetAttr(satOnCast))cast->SetAttr(satOnCast,cast->GetAttr(satRangeType)==sprtSingle?105:103);
 }
}
void Committed(CCharacter* c,CSpellInstance* cast){
 int i=Kind(c),id=cast->GetID();auto plan=Lookup(i);
 if(!plan.family&&i!=2722)return;
 auto* n=static_cast<CNpc*>(c);auto* s=n->GetScene();auto& w=CGameWorld::GetInstance();
 auto now=w.GetGameFrame();auto* t=w.FindValidCharacter(cast->GetScanner().GetLockedTarget());
 if((!t||t==n)&&n->GetAIProcessor())t=w.FindValidCharacter(n->GetAIProcessor()->GetTargetID());
 if(!t||t->GetScene()!=s||t->IsDead())t=n;
 if(i==3380 && (id==3891 || id==3894) && cast->GetExParam()->m_nX[3]!=FieldMark)
  INF("WS giant scene=%d npc=%u skill=%d target=%u frame=%d",s->GetSceneTempID(),n->GetObjID(),id,t->GetObjID(),int(now));
 if(plan.first&&cast->GetExParam()->m_nX[3]!=cliff::Extra&&t!=n)Touch(n,now);
 auto field=[&](int model,int delay,int period,int life,int radius,int width=0){
  cliff::Add(n,cast,t,model,id,delay,period,life,radius,width);
 };
 switch(id){
 case 3894:for(int j=0;j<3;++j)field(38941+j,1500+1000*j,0,2000+1000*j,4+4*j,7);break;
 case 3769:field(37690,1000,1000,6000,-300);break;
 case 3644:field(36440,250,0,500,3);break;
 case 5892:field(58920,250,500,1500,14,4);break;
 case 3710:field(37100,2000,0,2250,-300);break;
 case 3712:field(37120,1000,1000,4250,1);break;
 case 5790:field(57901,500,1000,3000,-450);break;
 case 5794:field(57940,1000,1000,4250,-300);break;
 case 5911:field(59110,500,500,6250,-200);break;
 case 5914:field(59140,500,1000,6000,-156);break;
 case 5922:for(int j=0;j<3;++j)field(59220+j,3000-750*j,0,3250-750*j,3);break;
 case 5923:field(59231,500,500,3000,5);break;
 case 5921:field(59210,375,375,5000,-200);break;
 case 5931:field(59311,2000,0,2250,3);break;
 case 5928:{
  auto& g=areas[Key(s)][n->GetObjID()];g.roar=now+10*GAME_FPS;
  if(s->GetSceneTempID()==55)s->SetWeather(swtEclipse,10*GAME_FPS);
  cliff::Add(n,cast,n,59282,id,10000,0,10000,5);break;
 }
 case 5930:Aura(n,59300,4375);areas[Key(s)][n->GetObjID()].immune=now+CONVERT_TIME(4375);break;
 case 3824:field(38240,1000,0,1200,3);break;
 case 3832:cliff::Add(n,cast,n,38320,id,2000,3000,45000,9);break;
 case 5843:cliff::Add(n,cast,n,58430,id,3000,1000,30000,-400);break;
 case 5844:field(58440,500,1000,6000,-300);break;
 case 5845:field(58450,1000,1000,10000,-96);break;
 case 5672:field(56730,2500,0,2750,7);break;
 case 5509:if(i==5637)field(55090,500,500,5000,4);break;
 case 5935:field(59350,750,0,1000,3);break;
 case 3840:Aura(n,38400,90000);areas[Key(s)][n->GetObjID()].shield=now+90*GAME_FPS;break;
 case 3858:field(38580,1000,1000,3250,4,3);break;
 case 3859:field(38590,0,2000,60000,2);break;
 case 3860:{
  auto& g=areas[Key(s)][n->GetObjID()];
  if(g.storm&&now>=g.storm)field(38601,500,1000,15000,2);
  else {field(38600,2000,0,2000,2);g.storm=now+2*GAME_FPS;}
  break;
 }
 case 3862:field(38620,0,1000,5000,2);break;
 case 3880:field(38800,2000,2000,30250,13,5);break;
 case 3887:field(38870,1000,0,1500,3);break;
 case 4754:Aura(n,47540,10000);break;
 case 4755:field(47550,1500,0,1700,3);break;
 case 4756:field(47560,3000,3000,60250,5);break;
 case 4348:field(43480,1000,0,2000,5);break;
 case 4354:field(43540,500,1000,5000,3);break;
 case 4014:case 4023:case 4042:field(id==4042?40400:40140,1000,1000,10250,3);break;
 case 4103:field(41030,1000,0,1500,8,5);break;
 case 4107:field(41071,1000,1000,15000,3);break;
 case 3868:cliff::Add(n,cast,n,0,id,500,1000,6000,3);break;
 case 4795:case 4329:case 4326:field(0,1000,1000,6000,3);break;
 case 4798:cliff::Add(n,cast,n,0,id,1500,1000,4000,20);break;
 case 3831:field(0,500,0,1000,5,3);break;
 case 6518:case 3838:if(t!=n)Pulse(n,t,id,true);break;
 }
}
void Damage(CCharacter* c,CCharacter* t,int id,int attack,INT32& hp){
 auto now=CGameWorld::GetInstance().GetGameFrame();
 auto p=Lookup(cliff::Kind(t));
 if(p.first&&(c->GetObjType()==otRole||p.family==5273)){
  auto& g=Touch(t,now);
  if(g.roar>now||(g.immune>now&&attack==spatMag)){hp=0;return;}
  if(g.shield>now&&t->GetFirstAura(38400)){
   hp/=100;g.shield-=3*GAME_FPS;
   if(g.shield<=now){t->RemoveAura(t->GetFirstAura(38400),TRUE);g.shield=0;}
   else t->GetFirstAura(38400)->ResetFrm(int(g.shield-now),0,TRUE);
  }
  if(p.family==5841&&t->GetFirstAura(47540)&&hp<0){
   hp/=2;if(hp<0&&!c->IsDead()){c->SetLastCasterID(t->GetObjID());c->DirectlyHpChange(hp/2);}
  }
  return;
 }
 if(t->GetObjType()!=otRole)return;
 if(auto* wound=t->GetFirstAura(65180);wound&&cliff::Kind(c))
  hp=int((std::max)(-INT64(2000000000),INT64(hp)-INT64(t->GetAttr(catMaxHp))*wound->GetStackCount()/100));
 auto caster=Lookup(Kind(c));if(!caster.family)return;
 if(caster.first&&(id==3709||id==3715||id==3716||id==3717||id==3867||id==5887||id==5889))Touch(c,now);
 switch(id){
 case 3858:case 3859:case 3860:case 3862:Aura(t,38580,20000,1,c);break;
 case 4753:Aura(t,47530,30000,1,c);break;
 case 4756:Aura(t,47560,19000,1,c);break;
 case 4791:case 4792:case 4793:Aura(t,47910,60000,1,c);break;
 case 4795:Aura(t,47950,45000,1,c);break;
 case 3881:Aura(t,38810,10000,1,c);break;
 case 6518:Aura(t,65181,5000,1,c);Aura(t,65180,20000,1,c);break;
 case 3710:
  if(cliff::thunderTargets>1)
   hp=int((std::max)(-INT64(2000000000),INT64(hp)*(100+10*(cliff::thunderTargets-1))/100));
  if(rand()%100>=20)break;[[fallthrough]];
 case 4357:case 4014:case 4023:case 4042:case 3831:case 3865:case 5922:
  if(!t->GetFirstAura(43570))Aura(t,43570,id==4357?5000:id==3831?3000:1500,1,c);break;
 case 3891:if(!t->GetFirstAura(38910))Aura(t,38910,1500,1,c);break;
 case 5911:Aura(t,59100,6000,1,c);break;
 }
 if(auto* a=t->GetFirstAura(47950);a&&a->GetCasterID()==c->GetObjID())
  hp=int((std::max)(-INT64(2000000000),INT64(hp)*(100+5*a->GetStackCount())/100));
 if(id==5922)hp=(std::min)(-1,hp/3); // native lance impact also applies 59223
 if(t->GetFirstAura(38810)&&Kind(c)==5761)hp+=hp/10;
}
void Clear(CScene* s,UINT32 id,Fight& g){
 for(auto a:g.adds)if(auto* m=cliff::Actor(s,a);m&&m->GetHostID()==id)m->DeleteSelf();
 if(auto* b=cliff::Actor(s,id))if(auto* x=b->GetFirstAura(38400))b->RemoveAura(x,TRUE);
}
void Dead(CNpc* n){
 if(!n||!n->GetScene())return;
 auto* s=n->GetScene();auto a=areas.find(Key(s));if(a==areas.end())return;
 auto f=a->second.find(n->GetObjID());if(f==a->second.end())return;
 Clear(s,f->first,f->second);a->second.erase(f);
}
void Tick(CScene* s){
 auto now=CGameWorld::GetInstance().GetGameFrame();if(now%GAME_FPS)return;
 auto a=areas.find(Key(s));if(a==areas.end())return;
 std::erase_if(a->second,[&](auto& entry){
  auto& [owner,g]=entry;auto* n=cliff::Actor(s,owner);
  if(!n||now-g.seen>=15*GAME_FPS){
   Clear(s,owner,g);if(n)cliff::Dead(n);return true;
  }
  auto p=Lookup(Kind(n));
  std::erase_if(g.adds,[&](UINT32 id){return !cliff::Actor(s,id);});
  bool wave=p.family==2708&&g.phase<2&&INT64(n->GetHp())*100<=INT64(n->GetAttr(catMaxHp))*(g.phase?33:66);
  if(g.roar>now){
   for(auto id:g.adds){
    auto* m=cliff::Actor(s,id);if(!m||m->GetHostID()!=owner||!m->GetNpcData())continue;
    bool heal=m->GetNpcData()->nTemplateID==9289;
    CCharacter* aim=n;
    if(!heal){
     auto pick=[&](CRole* r)->BOOL{if(!r->IsDead()&&n->CanAttack(r)&&Near(n,r,20)&&aim==n)aim=r;return TRUE;};
     s->TraverseRole(pick);if(aim==n)continue;
    }
    if(Near(m,aim,2)){
     if(heal)n->ChangeHp((std::max)(1,n->GetAttr(catMaxHp)/50),cdrRecovery);
     else Pulse(n,aim,6043,true);
     m->DeleteSelf();
    }else if(m->GetMoveTimer()<=now)m->MoveTo(aim->GetX(),aim->GetY());
   }
  }
  if(g.trail>now){
   for(auto who:g.marked){
    auto* r=CGameWorld::GetInstance().FindValidCharacter(who);
    if(r&&r->GetObjType()==otRole&&r->GetScene()==s&&!r->IsDead()&&n->CanAttack(r)&&Near(n,r,24))
     cliff::Trigger(n,static_cast<CRole*>(r),3712);
   }
  }
  if(g.roar<=now&&(!g.storm||now<g.storm)&&!wave&&now<g.next&&(!g.hatch||now<g.hatch))return false;
  std::vector<CRole*> targets;
  auto scan=[&](CRole* r)->BOOL{
   if(!r->IsDead()&&Near(n,r,20)&&n->CanAttack(r))targets.push_back(r);
   return TRUE;
  };s->TraverseRole(scan);
  if(targets.empty())return false;
  auto* t=targets[rand()%targets.size()];
  if(g.roar>now&&(g.roar-now)%(2*GAME_FPS)==0){
   Summon(n,g,t,9288,2);Summon(n,g,t,9289,1);
  }
  if(g.storm&&now>=g.storm){
   for(size_t j=0;j<targets.size()&&j<3;++j)cliff::Trigger(n,targets[j],3860);
   g.storm=0;
  }
  if(wave){++g.phase;cliff::Trigger(n,t,3841);Summon(n,g,t,959,6);}
  if(g.hatch&&now>=g.hatch){
   g.hatch=0;
   for(auto id:g.adds)if(auto* m=cliff::Actor(s,id);m&&m->GetNpcData()){
    int k=m->GetNpcData()->nTemplateID;
    if(k==2463||k==2464){if(k==2463)cliff::Trigger(n,t,3862);else Pulse(n,t,3865,true);m->DeleteSelf();}
   }
  }
  if(now<g.next)return false;
  int seq[]={p.first,p.second,p.third};int skill=seq[g.step++%(p.third?3:p.second?2:1)];
  g.next=now+GAME_FPS*(skill==3832?48:skill==3884||skill==4106?32:skill==4798?24:10);
  if(skill==3840&&g.shield>now)return false;
  if(skill==6518){
   auto dist=[&](CRole* r){INT64 x=(n->GetX()-r->GetX())/POINT_PER_CM,y=(n->GetY()-r->GetY())/POINT_PER_CM;return x*x+y*y;};
   for(auto* r:targets)if(dist(r)>dist(t))t=r;
   n->JumpTo(t->GetX(),t->GetY(),t->GetZ(),n->GetFaceDirection());
  }
  if(skill==3712){g.trail=now+6*GAME_FPS;g.marked.clear();}
  if(skill==5922){
   cliff::Trigger(n,t,skill);
   auto* other=t;
   for(auto* r:targets)if(r!=t){other=r;break;}
   cliff::Trigger(n,other,skill);
  }else if(skill==3838||skill==3712||skill==3860){
   for(int j=0;j<(skill==3712?10:3)&&!targets.empty();++j){
    auto k=rand()%targets.size();
    if(skill==3712)g.marked.push_back(targets[k]->GetObjID());
    cliff::Trigger(n,targets[k],skill);targets.erase(targets.begin()+k);
   }
  }else cliff::Trigger(n,t,skill);
  if(skill==5843&&(s->GetWeather()==swtRain||s->GetWeather()==swtSnow))Summon(n,g,t,4060,4);
  if(skill==3884){Summon(n,g,t,2721,1);Summon(n,g,t,2722,1);}
  if(skill==3861){
   if(g.adds.empty())Summon(n,g,t,2460,3);
   Summon(n,g,t,2463,1);Summon(n,g,t,2464,1);g.hatch=now+5*GAME_FPS;
  }
  return false;
 });
 if(a->second.empty())areas.erase(a);
}
}
