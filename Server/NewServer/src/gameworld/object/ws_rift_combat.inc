void RoleLeaving(CRole* role,CScene* scene){
 if(role&&scene&&scene->GetSceneTempID()==94)if(auto* p=sabac_event::Player(role))p->buff=0;
 if(!role||!scene||!BasicMap(scene->GetSceneTempID()))return;
 auto it=instances.find(Instance(scene));
 if(it!=instances.end())RemovePlayerLaws(role,it->second);
}
void ResolveDamage(CBullet* bullet){
 if(!bullet||bullet->GetEffectValue()<=0)return;
 auto* target=bullet->GetTarget();auto* scene=target?target->GetScene():nullptr;
 if(scene&&scene->GetSceneTempID()==94){
  auto* a=CGameWorld::GetInstance().FindValidRole(bullet->GetCasterID());
  if(a)if(auto* p=sabac_event::Player(a);p&&p->buff>sabac_event::Clock())bullet->SetEffectValue(int((std::min)(INT64(2147483647),INT64(bullet->GetEffectValue())*130/100)));
 }
 tomb::Damage(bullet,scene);
 // Feather storms use three timed strikes. The meteor channel has 30
 // ticks, not 30 full attacks. Only scale hits from this run's active enemy.
 if(scene&&scene->GetSceneTempID()==wing_trial::Map){
  const auto run=wing_trial::trials.find(Instance(scene));
  if(run==wing_trial::trials.end()||run->second.enemy!=bullet->GetCasterID()||
     run->second.entry.who.id!=target->GetObjID())return;
  const int spell=bullet->GetSpellID();
  int pct=100;
  if(spell==4407)pct=10;
  if(spell==4403||spell==4411){
   const int part=bullet->GetEffectSerial();
   if(part>=0&&part<3)pct=25+part*15;
  }
  if(pct!=100)bullet->SetEffectValue((std::max)(1,int(INT64(bullet->GetEffectValue())*pct/100)));
  return;
 }
 if(!scene||!BasicMap(scene->GetSceneTempID()))return;
 auto it=instances.find(Instance(scene));if(it==instances.end())return;
 auto& run=it->second;if(!run.active||run.complete)return;
 auto* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
 if(!caster||caster->GetScene()!=scene)return;
 const bool distant=caster->GetDistance3D(target)>INT64(3*GRID_WIDTH)*(3*GRID_WIDTH);
 const bool physical=IsPhysicalSpellAttack(bullet->GetSpellAttr(satAttackType));
 int rate=100;
 const int defense=SelectLaw(run,3021,3063);
 if(run.living.contains(target->GetObjID())){
  const int kind=defense/10,step=defense%10;
  if((kind==302&&distant)||(kind==303&&!distant)||(kind==304&&physical)||(kind==305&&!physical))rate-=25*step;
  if(run.admitted.contains(caster->GetObjID())&&Has(run,physical?4014:4013)&&caster->GetHp()>1)
   caster->ChangeHp(-(std::min)(caster->GetHp()-1,(std::max)(1,int(bullet->GetEffectValue()/10))),cdrSpell);
 }else if(run.admitted.contains(target->GetObjID())&&run.living.contains(caster->GetObjID())){
  if(distant&&defense/10==306)rate+=25*(1+defense%10);
  int bounty=SelectLaw(run,4021,4023);if(bounty)rate+=10*(bounty-4020);
 }
 if(rate!=100)bullet->SetEffectValue(int((std::min)(INT64(2147483647),INT64(bullet->GetEffectValue())*rate/100)));
}


