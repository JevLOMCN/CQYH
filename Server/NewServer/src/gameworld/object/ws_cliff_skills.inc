// Native monster skills for Dragon Cliff and the Ancient Domain.
// Called from the world thread. Fields own IDs only, never raw actors across frames.
namespace cliff {
int thunderTargets=0; // Only set during synchronous, marked thunder hits.
constexpr int Extra=0x434c4946;
int Kind(CCharacter* c){
 if(!c||c->GetObjType()!=otNpc)return 0;
 auto* n=static_cast<CNpc*>(c);
 return n->GetNpcData()&&!n->IsPet()&&!n->GetHostID()?n->GetNpcData()->nTemplateID:0;
}
bool Snow(int map){return (map>=113&&map<=119)||map==125||map==126;}
bool Local(int map,int id){
 if(map==110)return id==2520;
 return Snow(map)&&((id>=2531&&id<=2547)||id==2553||id==2554||(id>=2571&&id<=2596)||
 (id>=2730&&id<=2736)||(id>=2750&&id<=2753)||id==3361||id==3381||id==3382);
}
struct Zone {
 UINT32 missile,owner;
 int model,skill,radius,width;
 INT64 x,y,dx,dy,next,period,end;
};
struct Fight {
 UINT32 boss=0,stone=0;
 INT64 vortex=0,fire=0,soul=0,ward=0,heal=0,stun=0,seen=0;
 int phases=0;
};
struct Area {std::vector<Zone> zones;Fight giant;};
std::map<UINT64,Area> areas;
void Broadcast(CScene* s,const char8_t* msg){
 auto tell=[&](CRole* r)->BOOL{r->Say(r->GetObjID(),cltTvShow,Text(msg));return TRUE;};
 s->TraverseRole(tell);
}
CNpc* Actor(CScene* s,UINT32 id){
 auto* n=id?CGameWorld::GetInstance().FindNpc(id):nullptr;
 return n&&!n->IsDead()&&!n->IsDeleteSelf()&&n->GetScene()==s?n:nullptr;
}
void Erase(Zone& z,CScene* s){
 if(!z.missile)return;
 auto* m=CGameWorld::GetInstance().FindMissile(z.missile);
 if(m&&m->GetScene()==s&&m->GetOwnerID()==z.owner&&m->GetTemplateID()==z.model)m->DeleteSelf();
}
void Clear(CScene* s,Area& a,UINT32 id){
 std::erase_if(a.zones,[&](Zone& z){if(z.owner!=id)return false;Erase(z,s);return true;});
 auto& g=a.giant;
 if(g.boss!=id)return;
 if(auto* p=Actor(s,g.stone);Kind(p)==2525)p->DeleteSelf();
 if(auto* b=Actor(s,id)){
  if(g.stun)b->DecControlCount(cclStun);
  if(auto* x=b->GetFirstAura(38960))b->RemoveAura(x,TRUE);
 }
 g=Fight{};
}
void Add(CNpc* n,CSpellInstance* cast,CCharacter* pos,int model,int skill,int delay,int interval,int life,int radius,int width=0){
 auto& w=CGameWorld::GetInstance();auto* s=n->GetScene();auto& list=areas[Key(s)].zones;
 if(list.size()>=256)return;
 if(!model){
  auto now=w.GetGameFrame();auto* from=width?n:pos;
  list.push_back({0,n->GetObjID(),0,skill,radius,width,from->GetX(),from->GetY(),
   (pos->GetX()-from->GetX())/POINT_PER_CM,(pos->GetY()-from->GetY())/POINT_PER_CM,
   now+CONVERT_TIME(delay),CONVERT_TIME(interval),now+CONVERT_TIME(life)});
  return;
 }
 auto* data=CDataManager<MISSILE_DATA>::GetInstance().GetData(model);if(!data)return;
 auto* m=w.NewMissile();if(!m)return;
 bool tracks=model==38601||model==59140||model==58450;
 auto* origin=width||tracks||model==43540?n:pos;auto x=origin->GetX(),y=origin->GetY();
 int dir=width&&pos!=n?g_GetDirection(n->GetX(),n->GetY(),pos->GetX(),pos->GetY()):cast->GetScanner().GetDirection();
 if(!(tracks?m->Init(data,n,cast,x,y,origin->GetZ(),pos,CONVERT_TIME(life)):
              m->Init(data,n,cast,x,y,origin->GetZ(),dir,CONVERT_TIME(life)))){m->UnInit();w.DelMissile(m);return;}
 INT64 dx=(pos->GetX()-x)/POINT_PER_CM,dy=(pos->GetY()-y)/POINT_PER_CM;
 if(width&&!dx&&!dy)dx=1;
 auto now=w.GetGameFrame();
 list.push_back({m->GetObjID(),n->GetObjID(),model,skill,radius,width,x,y,dx,dy,now+CONVERT_TIME(delay),CONVERT_TIME(interval),now+CONVERT_TIME(life)});
}
bool Inside(const Zone& z,INT64 x,INT64 y){
 x=(x-z.x)/POINT_PER_CM;y=(y-z.y)/POINT_PER_CM;
 INT64 reach=z.radius<0?-z.radius:z.radius*128; // Negative radius is in cm.
 if(!z.width)return x*x+y*y<=reach*reach;
 INT64 len=z.dx*z.dx+z.dy*z.dy,dot=x*z.dx+y*z.dy,cross=x*z.dy-y*z.dx;
 if(x*x+y*y>reach*reach+INT64(z.width)*z.width*4096)return false;
 return dot>=0&&dot*dot<=len*reach*reach&&cross*cross<=len*z.width*z.width*4096;
}
void Prepare(CCharacter* c,CSpellInstance* spell){
 if(!Local(c->GetScene()->GetSceneTempID(),Kind(c))||spell->GetExParam()->m_nX[3]==Extra)return;
 int id=spell->GetID();
 if(id==3945)for(int j=0;j<2;++j)spell->GetData()->m_ExCastPoint[j].m_nExOnCast=105;
 if(id==3933||id==3894||id==3942||id==3977||id==3995||id==3997||id==3982||id==3976||id==4119||id==4106){
  spell->SetAttr(satOnCast,0);return;
 }
 if(id==3890||id==3891||id==3904||id==3905||id==3906||id==4100||id==4101||id==4102||id==4103||id==4105||
    (id>=3929&&id<=3949)||(id>=3974&&id<=3999)||id==4115||(id>=4116&&id<=4120)||id==39500||id==5705||id==5707||id==5710)
  spell->SetAttr(satOnCast,spell->GetAttr(satRangeType)==sprtSingle?105:103);
}
void Committed(CCharacter* c,CSpellInstance* cast){
 auto* s=c->GetScene();if(!Local(s->GetSceneTempID(),Kind(c)))return;
 auto* n=static_cast<CNpc*>(c);int id=cast->GetID();
 auto& w=CGameWorld::GetInstance();auto now=w.GetGameFrame();
 auto* t=w.FindValidCharacter(cast->GetScanner().GetLockedTarget());
 if(!t||t->GetScene()!=s||t->IsDead())t=n;
 if(Kind(n)==2520&&cast->GetExParam()->m_nX[3]!=Extra){
  auto& g=areas[Key(s)].giant;
  if(!g.boss){g.boss=n->GetObjID();g.vortex=now+2*GAME_FPS;g.fire=now+7*GAME_FPS;g.soul=now+13*GAME_FPS;}
  if(g.boss==n->GetObjID())g.seen=now;
 }
 switch(id){
 case 3894:
  for(int j=0;j<3;++j)Add(n,cast,t,38941+j,id,1500+1000*j,0,2000+1000*j,4+4*j,7);
  break;
 case 3892:Add(n,cast,t,38920,id,1000,1000,70000,5);break;
 case 3895:Add(n,cast,t,38950,id,2000,2000,32000,31,5);break;
 case 3933:Aura(n,39330,5000);break;
 case 3942:Add(n,cast,t,39420,id,2000,1000,15000,3);break;
 case 3976:case 4119:Add(n,cast,t,39760,id,1100,0,1500,1);Add(n,cast,t,39761,id,2000,0,15000,3);break;
 case 3977:Add(n,cast,t,39770,id,1000,1000,10000,9,7);break;
 case 3982:case 3997:Add(n,cast,t,id==3982?39821:39971,id,1000,1000,10000,3);break;
 case 3995:Add(n,cast,t,39950,id,1000,1000,5000,7,3);break;
 case 4106:Add(n,cast,t,41060,id,1000,1000,60000,13,5);break;
 }
}
void Trigger(CNpc* n,CRole* r,int id){
 auto* data=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(id,0,0);if(!data)return;
 CSpellCopy copy;data->CopyTo(&copy);
 copy.SetAttr(satCastType,spctPassive);copy.SetAttr(satLockType,spltObject);
 copy.SetAttr(satTargetObjType,1<<otRole);copy.SetAttr(satTargetRelationship,1<<sptrEnemy);
 copy.SetAttr(satSelfCoolDown,0);copy.SetAttr(satEventCoolDown,0);copy.SetAttr(satOnCast,0);
 copy.SetAttr(satMinDistance,0);copy.SetAttr(satMinGrids,0);
 copy.SetAttr(satMaxDistance,128*40);copy.SetAttr(satMaxGrids,40);copy.SetAttr(satOnPrepare,0);copy.SetX(3,Extra);
 n->CastInstantSpell(n,&copy,r,r->GetX(),r->GetY(),r->GetZ());
}
void Break(CScene* s,Fight& g,CNpc* b,bool broken){
 if(auto* p=Actor(s,g.stone);Kind(p)==2525)p->DeleteSelf();
 g.stone=0;g.ward=0;
 if(auto* a=b->GetFirstAura(38960))b->RemoveAura(a,TRUE);
 if(broken){
  b->IncControlCount(cclStun);Aura(b,38962,2000);g.stun=CGameWorld::GetInstance().GetGameFrame()+2*GAME_FPS;
  Broadcast(s,u8"先祖之柱破碎，巨灵已眩晕，趁机进攻！");
 }
}
void Giant(CScene* s,Area& a,INT64 now){
 auto& g=a.giant;if(!g.boss)return;
 auto* b=Actor(s,g.boss);
 if(Kind(b)!=2520){Clear(s,a,g.boss);return;}
 if(g.stun){if(now<g.stun)return;b->DecControlCount(cclStun);g.stun=0;}
 CRole* target=nullptr;INT64 best=INT64(40*128)*40*128;
 auto scan=[&](CRole* r)->BOOL{
  if(!r->IsDead()&&b->CanAttack(r)){
   INT64 dx=(b->GetX()-r->GetX())/POINT_PER_CM,dy=(b->GetY()-r->GetY())/POINT_PER_CM;
   if(dx*dx+dy*dy<=best){best=dx*dx+dy*dy;target=r;}
  }return TRUE;
 };s->TraverseRole(scan);
 if(!target){if(now>g.seen+15*GAME_FPS)Clear(s,a,g.boss);return;}
 auto maxhp=b->GetAttr(catMaxHp);
 if(g.ward){
  auto* p=Actor(s,g.stone);
  if(Kind(p)!=2525||now>=g.ward){Break(s,g,b,Kind(p)!=2525);return;}
  if(now>=g.heal){b->ChangeHp((std::max)(1,maxhp/100),cdrRecovery);g.heal=now+GAME_FPS;}
  return;
 }
 if(g.phases<2&&INT64(b->GetHp())*100<=INT64(maxhp)*(g.phases?30:65)){
  auto* p=s->SpawnNpc(2525,b->GetX()+256*POINT_PER_CM,b->GetY(),b->GetZ(),0,0,nullptr);
  if(p){
   p->SetGenerateDrop(FALSE);g.stone=p->GetObjID();++g.phases;
   g.ward=now+90*GAME_FPS;g.heal=now+GAME_FPS;
   Aura(p,38961,90000);Aura(b,38960,90000);Trigger(b,target,3896);
   Broadcast(s,u8"磐石护体！巨灵正在恢复且免疫伤害，快击碎先祖之柱！");return;
  }
 }
 if(now>=g.vortex){
  g.vortex=now+24*GAME_FPS;Trigger(b,target,3892);
  Broadcast(s,u8"脚下出现远古漩涡，立即离开黑水！");
 }else if(now>=g.fire){
  g.fire=now+32*GAME_FPS;Trigger(b,target,3897);Trigger(b,target,3895);
  Broadcast(s,u8"机关已激活，侧移避开禁域炽焰！");
 }else if(now>=g.soul){
  g.soul=now+20*GAME_FPS;
  auto bite=[&](CRole* r)->BOOL{
   if(!r->IsDead()&&Near(b,r,15)&&b->CanAttack(r)){Aura(r,38930,3000,1,b);Pulse(b,r,3893,true);}
   return TRUE;
  };s->TraverseRole(bite);
 }
}
void Tick(CScene* s){
 auto it=areas.find(Key(s));if(it==areas.end())return;
 auto& w=CGameWorld::GetInstance();auto now=w.GetGameFrame();auto& a=it->second;
 if(a.giant.boss&&(now%GAME_FPS==0||a.giant.stun==now))Giant(s,a,now);
 std::erase_if(a.zones,[&](Zone& z){
  auto* n=Actor(s,z.owner);
  if(!n||now>=z.end){Erase(z,s);return true;}
  if(now<z.next)return false;
  if(z.skill==5843){
   if(Inside(z,n->GetX(),n->GetY()))n->ChangeHp((std::max)(1,n->GetAttr(catMaxHp)/100),cdrRecovery);
   z.next=now+z.period;return false;
  }
  if(z.model==38601||z.model==59140||z.model==58450||z.model==43540){
   auto* m=w.FindMissile(z.missile);
   if(!m||m->GetOwnerID()!=z.owner||m->GetScene()!=s)return true;
   z.x=m->GetX();z.y=m->GetY();
  }
  if(z.skill==3710){
   auto count=[&](CRole* r)->BOOL{
    if(!r->IsDead()&&n->CanAttack(r)&&Inside(z,r->GetX(),r->GetY()))++thunderTargets;
    return TRUE;
   };s->TraverseRole(count);
  }
  auto pulse=[&](CRole* r)->BOOL{
   if(!r->IsDead()&&Inside(z,r->GetX(),r->GetY()))Pulse(n,r,z.skill,z.skill!=3894);
   return TRUE;
  };s->TraverseRole(pulse);
  thunderTargets=0;
  z.next=z.period?now+z.period:z.end;
  return false;
 });
 if(!a.giant.boss&&a.zones.empty())areas.erase(it);
}
void Damage(CCharacter* c,CCharacter* t,int id,INT32& hp){
 auto* s=t->GetScene();int map=s->GetSceneTempID();
 if(map==110){
  auto it=areas.find(Key(s));if(it==areas.end())return;
  auto& g=it->second.giant;
  if(g.ward&&g.boss==t->GetObjID()){hp=0;return;}
  if(g.boss!=c->GetObjID()||t->GetObjType()!=otRole)return;
  if(id==3891&&!t->GetFirstAura(38910))Aura(t,38910,1500,1,c);
  if(id==3893){
   int loss=(std::min)(int(t->GetHp()),int((std::min)(INT64(2000000000),-INT64(hp)*150/100+15)));
   hp=-loss;c->ChangeHp(loss,cdrRecovery);
  }else if(id==3892||id==3895)hp=(std::min)(-1,hp/3);
  else if(id==3894)hp=(std::min)(-1,hp/2);
  return;
 }
 if(!Snow(map))return;
 if(Kind(t)==2534&&t->GetFirstAura(39330))hp/=2;
 if(t->GetObjType()!=otRole||!Local(map,Kind(c)))return;
 if(id==3945||id==3942||id==3997||id==3982||id==4106||id==3977||id==3995)hp=(std::min)(-1,hp/3);
 if(id==3946)Aura(t,39460,11000,1,c);
 if(id==3938)Aura(t,39380,10000,1,c);
}
void Dead(CNpc* n){
 if(!n||!n->GetScene())return;
 auto* s=n->GetScene();auto it=areas.find(Key(s));if(it==areas.end())return;
 auto& a=it->second;
 if(a.giant.stone==n->GetObjID())if(auto* b=Actor(s,a.giant.boss))Break(s,a.giant,b,true);
 Clear(s,a,n->GetObjID());
}
}
