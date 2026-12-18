// Included only by mount_effects.cpp. All timers are per live role; no actor
// pointers are retained in fields or delayed hits. Native auras own rollback.
namespace {
int Tune(const char* key,int fallback) {
    static const auto settings=[] {
        std::map<std::string,int> result;std::ifstream f("commonconfig/setting/ws_mount_effects.txt");
        std::string s,k,tail;int v;
        while(std::getline(f,s)){if(s.empty()||s[0]=='#')continue;std::istringstream row(s);
            if(row>>k>>v&&!(row>>tail)&&v>=0&&v<=14400000&&
                (k.find("chance")==std::string::npos||v<=100)&&
                (k.find("cooldown")==std::string::npos||v>=1000))result[k]=v;
            else WRN("WS mount effects invalid setting: %s",s.c_str());}
        return result;
    }();
    auto i=settings.find(key);return i==settings.end()?fallback:i->second;
}
struct CounterTrigger {
    UINT32 caster=0;
    int cast=0, effect=0;
    INT64 frame=0;
    unsigned effects=0;
};
struct PegasusDestination {
    int scene, level, x, y, z;
    const char8_t* name;
};
// These five Mafa Transit Station(6528) destinations are the existing public
// cities and use their authored world anchors, not arbitrary input positions.
constexpr std::array<PegasusDestination,5> PegasusCities{{
    {143,1,62700,47900,43776,u8"比奇城"},
    {147,1,39100,55300,6144,u8"盟重土城"},
    {102,40,37019,46522,7026,u8"白日门城"},
    {231,44,45798,40458,9322,u8"魔龙城"},
    {50,46,54578,27153,4163,u8"苍月岛"},
}};
constexpr int PegasusFirstOption=901151;
constexpr int PegasusCancelOption=PegasusFirstOption+static_cast<int>(PegasusCities.size());
constexpr int PegasusSpell=45986;
constexpr int PegasusCooldown=7200000;
struct MountState {
    CRole* owner=nullptr;CScene* scene=nullptr;INT64 x=0,y=0,z=0;int entered=0,moved=0,weather=0,shield=0,fire=0,cycle=0,quiet=0,riding=0,serial=0;
    std::array<CounterTrigger,8> counters{};
    unsigned nextCounter=0;
    CScene* pegasusOrigin=nullptr;
    INT64 pegasusMenuUntil=0, pegasusArrivalUntil=0;
    const PegasusDestination* pegasusArrival=nullptr;
};
std::map<UINT32,MountState>& MountStates(){static auto* states=new std::map<UINT32,MountState>;return *states;}
MountState& Runtime(CRole* role){auto& s=MountStates()[role->GetObjID()];if(s.owner!=role){s=MountState{};s.owner=role;}return s;}
bool Ready(CRole* role,int key,int ms,bool reserve=true) {
    auto id=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,key);
    if(!role->GetCoolDown().CheckReady(id))return false;
    if(reserve){int frames=CONVERT_TIME(ms);role->AddCooldown(id,frames);}
    return true;
}
CAuraInstance* AuraTo(CRole* source,CCharacter* target,int id,int ms,int x1=0,int x2=0) {
    auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);if(!info||!target||target->IsDead())return nullptr;
    const int type=info->GetAttr(aatType);
    auto* a=target->GetAuraList().BeginAura(type);
    while((a=target->GetAuraList().NextAura(type,a))!=nullptr)
        if(a->GetID()==id&&a->GetCasterID()==source->GetObjID()&&!a->NeedRemove()) {
            // Refresh finite allied auras without adding another attribute layer.
            if(a->GetRemainFrm()<unsigned(CONVERT_TIME(ms)/2))a->ResetFrm(CONVERT_TIME(ms),0,TRUE);
            return a;
        }
    ExtraParam p={};p.m_nX[0]=x1;p.m_nX[1]=x2;
    return target->AppendAura(info,source,source->GetObjID(),&p,CONVERT_TIME(ms),1,0,0);
}
template<class F> void Near(CRole* role,int grids,bool friendly,F visit) {
    if(!role->GetRegion())return;CTargetScanner scan;
    if(!scan.Init(role,sprtGridRect,grids*2+1,0,0,role->GetFaceDirection(),(1<<otRole)|(1<<otNpc),
        friendly?((1<<sptrSelf)|(1<<sptrFriendly)):(1<<sptrEnemy),7,FALSE,FALSE,FALSE,0))return;
    scan.SetCenterPt(role->GetX(),role->GetY(),role->GetZ());scan.SetTargetPt(role->GetX(),role->GetY(),role->GetZ());
    scan.Scan(role->GetRegion(),role);scan.BeginTarget();int count=0;
    while(auto* n=scan.NextTarget()) {
        auto* target=CGameWorld::GetInstance().FindValidCharacter(n->dwTargetID);
        if(!target||target->IsDead()||target->GetScene()!=role->GetScene())continue;
        if(!friendly&&(!role->CanAttack(target)||target==role))continue;
        if(friendly&&target->GetObjType()!=otRole)continue;
        visit(target);if(++count>=32)break;
    }
}
bool Damage(CRole* role,CCharacter* target,int visual,int amount) {
    if(!target||target->IsDead()||target->GetScene()!=role->GetScene()||!role->CanAttack(target))return false;
    auto* base=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(visual,0,0);
    if(!base)base=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(45871,0,0);
    if(!base)return false;CSpellCopy copy;base->CopyTo(&copy);
    copy.SetAttr(satCastType,spctPassive);copy.SetAttr(satLockType,spltObject);
    copy.SetAttr(satAttackType,spatMag);copy.SetAttr(satJudgeType,spjtDirectly);
    copy.SetAttr(satTargetObjType,(1<<otRole)|(1<<otNpc));copy.SetAttr(satTargetRelationship,1<<sptrEnemy);
    copy.SetAttr(satRangeType,sprtSingle);copy.SetAttr(satMaxTargetCount,1);
    copy.SetAttr(satMaxDistance,GRID_WIDTH/POINT_PER_CM*32);copy.SetAttr(satMaxGrids,32);
    copy.SetAttr(satOnCast,MountNodeSingleDamage);copy.SetAttr(satBeforeEffect,0);copy.SetAttr(satAfterEffect,0);
    copy.SetAttr(satSelfCoolDown,0);copy.SetAttr(satEventCoolDown,0);copy.SetAttr(satIgnoreDefense,1);
    // CSpell::SetX uses zero-based storage, unlike numbered X1/X4 MDF names.
    copy.SetX(0,amount);copy.SetX(3,MountDamageSignature);
    return role->CastInstantSpell(role,&copy,target,target->GetX(),target->GetY(),target->GetZ())==errSuccess;
}
void Ground(CRole* role,int fieldID,int amount,int lifetime,INT64 x,INT64 y,INT64 z) {
    auto* data=CDataManager<MISSILE_DATA>::GetInstance().GetData(fieldID);
    auto* base=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(45872,0,0);
    if(!data||!base)return;CSpellCopy copy;base->CopyTo(&copy);
    copy.SetAttr(satAttackType,spatMag);copy.SetAttr(satJudgeType,spjtDirectly);
    copy.SetAttr(satTargetObjType,(1<<otRole)|(1<<otNpc));copy.SetAttr(satTargetRelationship,1<<sptrEnemy);
    copy.SetAttr(satIgnoreDefense,1);copy.SetAttr(satBeforeEffect,0);copy.SetAttr(satAfterEffect,0);
    copy.SetX(0,amount);copy.SetX(1,fieldID);copy.SetX(3,MountDamageSignature);
    CSpellInstance instance;
    if(instance.Init(&copy,role,role->GetObjID(),CGameWorld::GetInstance().GetGameFrame(),x,y,z)!=errSuccess)return;
    instance.GetScanner().Init(role,&copy,role->GetFaceDirection());
    instance.GetScanner().SetCenterPt(x,y,z);
    instance.GetScanner().SetTargetPt(x,y,z);
    auto* field=CGameWorld::GetInstance().NewMissile();if(!field)return;
    if(!field->Init(data,role,&instance,x,y,z,role->GetFaceDirection(),CONVERT_TIME(lifetime))) {
        field->UnInit();CGameWorld::GetInstance().DelMissile(field);
    }
}
bool Effective(CRole* role,int mount){return role&&role->GetCurrentMountID()!=0&&role->GetFlag().CheckFlag(cfOnMount)&&Active(role,role->GetCurrentMountID()).count(mount)!=0;}
const char* PegasusText(const char8_t* text){return reinterpret_cast<const char*>(text);}
void PegasusNotice(CRole* role,const char8_t* text){role->Say(role->GetObjID(),cltNormal,PegasusText(text));}
// A rejected menu cast in the earlier build saved only COOLDOWN_SPELL.
// Successful travel has always reserved event 45998 as well. Repair that
// orphan only with the paired zero-self-CD data, never a real travel cooldown.
void RepairPegasusOrphanCooldown(CRole* role){
    if(!role->GetSpellBook().GetSpellSet(PegasusSpell))return;
    auto* spell=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(PegasusSpell,0,0);
    if(!spell||spell->GetAttr(satSelfCoolDown)!=0)return;
    const auto own=MakeCoolDownID(COOLDOWN_SPELL,PegasusSpell);
    if(!role->GetCoolDown().CheckReady(own)&&Ready(role,45998,PegasusCooldown,false))
        role->ResetCooldown(own); // Native owner notification and ordinary save.
}
bool PegasusReady(CRole* role){
    return Ready(role,45998,PegasusCooldown,false)&&
        role->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_SPELL,PegasusSpell));
}
bool CanUsePegasus(CRole* role){
    if(role->GetState()!=rsPlaying||role->IsLoading()||role->IsDead()||!role->CanTeleport()||!Effective(role,51))return false;
    auto* scene=role->GetScene();
    const auto* data=scene?scene->GetSceneData():nullptr;
    return data&&!data->bCannotUseScroll&&(data->nType==estStatic||data->nType==estLine||data->nType==estUnique);
}
void ClosePegasusMenu(MountState& state){state.pegasusMenuUntil=0;state.pegasusOrigin=nullptr;}
void FinishPegasusTravel(CRole* role){
    Ready(role,45998,PegasusCooldown);
    int frames=CONVERT_TIME(PegasusCooldown);
    role->AddCooldown(MakeCoolDownID(COOLDOWN_SPELL,PegasusSpell),frames);
    Timed(role,45989,5000);
}
void CheckPegasusArrival(CRole* role,MountState& state){
    if(!state.pegasusArrival)return;
    auto* target=std::exchange(state.pegasusArrival,nullptr);
    auto* scene=role->GetScene();
    if(CGameWorld::GetInstance().GetGameFrame()>state.pegasusArrivalUntil||!scene||scene->GetSceneTempID()!=target->scene)return;
    // The native transfer can adjust the destination by a walkable grid.
    if(g_Abs(role->GetX()-target->x*POINT_PER_CM)>4*GRID_WIDTH||
       g_Abs(role->GetY()-target->y*POINT_PER_CM)>4*GRID_WIDTH)return;
    FinishPegasusTravel(role);
}
bool OpenPegasusMenu(CRole* role){
    if(!CanUsePegasus(role)){PegasusNotice(role,u8"当前无法使用天马行空。");return false;}
    if(!PegasusReady(role)){PegasusNotice(role,u8"天马行空尚未冷却。");return false;}
    std::string content=PegasusText(u8"<#Dft>天马行空：请选择目的地。成功传送后进入2小时冷却。<br>");
    for(std::size_t i=0;i<PegasusCities.size();++i){
        const auto& city=PegasusCities[i];
        content+="<#SO:"+std::to_string(PegasusFirstOption+i)+">"+PegasusText(city.name);
        if(city.level>1)content+=PegasusText(u8"（")+std::to_string(city.level)+PegasusText(u8"级）");
        content+="<#SO/>";
    }
    content+="<#SO:"+std::to_string(PegasusCancelOption)+PegasusText(u8">取消<#SO/>");
    if(!CCliMessageHandler::GetInstance().DoOpenDialog(role,0,content.c_str()))return false;
    auto& state=Runtime(role);
    state.pegasusOrigin=role->GetScene();
    state.pegasusMenuUntil=CGameWorld::GetInstance().GetGameFrame()+CONVERT_TIME(30000);
    return true;
}
constexpr unsigned ThunderCounter=1, IceCounter=2;
void RememberCounter(CRole* role,CBullet* bullet) {
    if(!role->GetCurrentMountID()||!role->GetFlag().CheckFlag(cfOnMount)||
       (bullet->GetSpellID()>=45870&&bullet->GetSpellID()<=45999)||
       bullet->GetSpellExParam()->m_nX[3]==MountDamageSignature||
       bullet->GetEffectFlag().CheckFlag(sfbMiss)||bullet->GetEffectFlag().CheckFlag(sfbDodge)||
       bullet->GetEffectFlag().CheckFlag(sfbImmune))return;
    const auto active=Active(role,role->GetCurrentMountID());
    const unsigned effects=(active.count(7)?ThunderCounter:0)|(active.count(38)?IceCounter:0);
    if(!effects)return;
    auto& state=Runtime(role);
    state.counters[state.nextCounter++%state.counters.size()]={bullet->GetCasterID(),bullet->GetCastSerial(),
        bullet->GetEffectSerial(),CGameWorld::GetInstance().GetGameFrame(),effects};
}
unsigned TakeCounter(CRole* role,CBullet* bullet) {
    const auto found=MountStates().find(role->GetObjID());
    if(found==MountStates().end()||found->second.owner!=role)return 0;
    const auto frame=CGameWorld::GetInstance().GetGameFrame();
    for(auto& trigger:found->second.counters){
        if(!trigger.effects||trigger.frame!=frame||trigger.caster!=bullet->GetCasterID()||
           trigger.cast!=bullet->GetCastSerial()||trigger.effect!=bullet->GetEffectSerial())continue;
        return std::exchange(trigger.effects,0);
    }
    return 0;
}
void ExtendedRefresh(CRole* role) {
    const auto a=Active(role,role->GetCurrentMountID());const bool riding=role->GetCurrentMountID()!=0;
    auto& s=Runtime(role);
    if(s.riding!=role->GetCurrentMountID()){
        s.riding=role->GetCurrentMountID();s.scene=role->GetScene();s.entered=s.moved=CGameWorld::GetInstance().GetGameFrame();
        s.weather=s.entered+CONVERT_TIME(10000);s.shield=s.entered+CONVERT_TIME(5000);s.fire=s.cycle=0;
        s.x=role->GetX();s.y=role->GetY();s.z=role->GetZ();s.serial=role->GetSpellSerial();
    }
    for(auto pair:{std::pair<int,int>{29,45932},{35,45945},{41,45963},{48,45985}}) {
        if(riding&&a.count(pair.first)){
            if(pair.first==29){Timed(role,pair.second,1987200000,Tune("cloud_max_hp",100));Remove(role,45928);}
            else Apply(role,pair.second);
            if(pair.first==41)Remove(role,45964);
        }
        else Remove(role,pair.second);
    }
    // Active abilities are temporary; passive Buff IDs need no fake spell book row.
    for(auto pair:{std::pair<int,int>{22,45878},{51,45986}}) {
        const bool eligible=pair.first==22?role->GetCurrentMountID()==22:riding&&a.count(pair.first);
        auto* known=role->GetSpellBook().GetSpellSet(pair.second);
        if(eligible&&!known)role->LearnSpell(pair.second,0,FALSE,TRUE);
        else if(!eligible&&known)role->RemoveSpell(pair.second);
    }
    if(!riding){Remove(role,45879);Remove(role,45889);Remove(role,45906);}
    if(!a.count(14))Remove(role,45889);
}
bool ExtendedOutgoing(CBullet* bullet) {
    if(bullet->GetSpellExParam()->m_nX[3]==MountDamageSignature) {
        bullet->SetEffectValue((std::max)(0,bullet->GetSpellExParam()->m_nX[0]));return true;
    }
    auto* role=CGameWorld::GetInstance().FindValidRole(bullet->GetCasterID());
    auto* target=bullet->GetTarget();
    if(role&&target&&target->GetObjType()==otNpc&&!target->GetHostID()&&Find(role,45967))
        bullet->SetEffectValue(int((std::min)(INT64(INT_MAX),INT64(bullet->GetEffectValue())*110/100)));
    return false;
}
void ExtendedTick(CRole* role) {
    RepairPegasusOrphanCooldown(role);
    auto& s=Runtime(role);const int now=CGameWorld::GetInstance().GetGameFrame();
    CheckPegasusArrival(role,s);
    if(s.scene!=role->GetScene()) {
        const bool keepPegasusMenu=s.pegasusOrigin==role->GetScene();
        const INT64 menuDeadline=keepPegasusMenu?s.pegasusMenuUntil:0;
        s=MountState{};s.owner=role;s.scene=role->GetScene();s.entered=s.moved=now;
        if(keepPegasusMenu){s.pegasusOrigin=s.scene;s.pegasusMenuUntil=menuDeadline;}
        s.weather=now+CONVERT_TIME(10000);s.shield=now+CONVERT_TIME(5000);
        s.x=role->GetX();s.y=role->GetY();s.z=role->GetZ();s.serial=role->GetSpellSerial();
    }
    const INT64 previousX=s.x,previousY=s.y,previousZ=s.z;
    const bool moved=s.x!=role->GetX()||s.y!=role->GetY();
    if(moved){s.moved=now;s.x=role->GetX();s.y=role->GetY();s.z=role->GetZ();}
    const auto active=Active(role,role->GetCurrentMountID());if(!role->GetCurrentMountID())return;
    if(active.count(8)&&now-s.entered>=CONVERT_TIME(10000)) {
        if(!Find(role,45879)){
            const int walk=-(std::min)(6,(std::max)(0,role->GetAttr(catWalkSpeed)-2))*63;
            const int run=-(std::min)(6,(std::max)(0,role->GetAttr(catRunSpeed)-2))*63;
            Timed(role,45879,5000,walk,run);Timed(role,45883,5000);s.entered=now+CONVERT_TIME(5000);
        }
    }
    if(auto* baize=Find(role,45870)) {
        const int interval=CONVERT_TIME(Find(role,45879)?1000:2000);
        if(baize->GetIntervalFrm()!=interval)baize->ResetIntervalFrm(interval,TRUE);
    }
    if(active.count(11)&&moved&&now>=s.fire&&
       (role->GetMoveState()==CMS_RUN||role->GetMoveState()==CMS_WALK)){
        if(g_Abs(s.x-previousX)<=3*GRID_WIDTH&&g_Abs(s.y-previousY)<=3*GRID_WIDTH){
            Ground(role,45882,15,2000,previousX,previousY,previousZ);s.fire=now+CONVERT_TIME(1000);
        }
    }
    if(active.count(14)) {
        const bool action=s.serial!=role->GetSpellSerial();s.serial=role->GetSpellSerial();
        if(action)s.moved=now;
        if((moved||action)&&Find(role,45889)){
            Remove(role,45889);int frames=CONVERT_TIME(30000);
            role->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,45887),frames);
        }
        if(now-s.moved>=CONVERT_TIME(3000)&&!Find(role,45889)&&Ready(role,45887,30000,false)) {
            Timed(role,45889,10000);Ready(role,45887,40000); // ten seconds stealth, then thirty seconds recovery
        }
    }
    if(active.count(16)&&Ready(role,45905,30000,false)) {
        auto* shield=AuraTo(role,role,45906,30000);
        if(shield){role->SetDamageAbsorb(0);shield->SetExtraData(0,300);Ready(role,45905,30000);}
    }
    if(active.count(18)&&now>=s.cycle) {
        s.quiet^=1;s.cycle=now+CONVERT_TIME(30000);Remove(role,s.quiet?45909:45908);
        const int aura=s.quiet?45908:45909;Timed(role,aura,30000);
        Near(role,3,true,[&](CCharacter* target){if(target!=role)AuraTo(role,target,s.quiet?45911:45912,30000);});
    }
    if(active.count(20))Near(role,3,true,[&](CCharacter* target){if(target->GetFlag().CheckFlag(cfOnMount))AuraTo(role,target,45919,2000);});
    if(active.count(29)&&now>=s.weather){
        s.weather=now+CONVERT_TIME(20000);
        Near(role,2,true,[&](CCharacter* target){AuraTo(role,target,45926,5000,30);});Timed(role,45933,3000);
    }
    if(active.count(34)&&now>=s.shield){s.shield=now+CONVERT_TIME(10000);Near(role,3,true,[&](CCharacter* target){AuraTo(role,target,45935,20000);});Timed(role,45937,2000);}
}
void ExtendedDismount(CRole* role,const std::set<int>& a) {
    auto& s=Runtime(role);s.entered=CGameWorld::GetInstance().GetGameFrame();
    ClosePegasusMenu(s);
    // Transfer HP effects before removing the mounted aura: preserve HP while
    // changing owners, then let normal maximum-HP withdrawal clamp on expiry.
    if(a.count(29))Timed(role,45928,30000,Tune("cloud_max_hp",100));
    if(a.count(41))Timed(role,45964,15000);
    for(int id:{45879,45883,45889,45906,45908,45909,45932,45945,45963,45985})Remove(role,id);
    if(a.count(20))Timed(role,45919,10000);
    if(a.count(29))Timed(role,45927,10000,5);
    if(a.count(34))Timed(role,45935,20000);
    if(a.count(35))Timed(role,45946,20000);
    if(a.count(36)&&Ready(role,45952,180000))Ground(role,45952,0,10000,role->GetX(),role->GetY(),role->GetZ());
    if(a.count(44))Timed(role,45967,30000);
    if(a.count(47)&&Ready(role,45974,120000))Timed(role,45973,10000);
    if(a.count(51)&&Ready(role,45986,120000))Timed(role,45987,20000);
    ExtendedRefresh(role);
}
}
void Forget(CRole* role){if(role)MountStates().erase(role->GetObjID());}
bool SelectPegasusDestination(CRole* role,int option){
    if(option<PegasusFirstOption||option>PegasusCancelOption)return false;
    if(!role)return true;
    auto& state=Runtime(role);
    if(option==PegasusCancelOption){ClosePegasusMenu(state);return true;}
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    if(!state.pegasusMenuUntil||now>state.pegasusMenuUntil||state.pegasusOrigin!=role->GetScene()||!CanUsePegasus(role)){
        ClosePegasusMenu(state);
        PegasusNotice(role,u8"天马行空选择已失效，请重新施放。");return true;
    }
    if(!PegasusReady(role)){ClosePegasusMenu(state);PegasusNotice(role,u8"天马行空尚未冷却。");return true;}
    const auto& city=PegasusCities[option-PegasusFirstOption];
    const auto* data=CDataManager<SCENE_DATA>::GetInstance().GetData(city.scene);
    if(!data){PegasusNotice(role,u8"目的地暂不可用。");return true;}
    const int level=role->GetLevel();
    if(level<(std::max)({city.level,data->nMinPlayerLevel,data->nMinPortalLevel})||
       (data->nMaxPlayerLevel>0&&level>data->nMaxPlayerLevel)||
       (data->nMaxPortalLevel>0&&level>data->nMaxPortalLevel)){
        PegasusNotice(role,u8"角色等级不满足目的地的传送条件。");return true;
    }
    ClosePegasusMenu(state);
    if(!CGameWorld::GetInstance().JumpTo(role,city.scene,0,city.x*POINT_PER_CM,city.y*POINT_PER_CM,city.z*POINT_PER_CM,role->GetFaceDirection())){
        if(role->GetState()==rsInJump)role->SetState(rsPlaying);
        PegasusNotice(role,u8"暂时无法传送至该地点。");return true;
    }
    if(role->GetState()==rsPlaying)FinishPegasusTravel(role);
    else {
        state.pegasusArrival=&city;
        state.pegasusArrivalUntil=now+CONVERT_TIME(90000);
    }
    return true;
}
int OnCast(CCharacter* character,int family) {
    if(!character||character->GetObjType()!=otRole||character->IsDead())return mrcFalse;
    auto* role=static_cast<CRole*>(character);
    if(family==45873){
        auto* aura=role->GetPendingAura();if(!aura||aura->GetID()!=45873||!Effective(role,6))return mrcFalse;
        role->ChangeHp(5,cdrRecovery);role->ChangeMp(5);return mrcTrue;
    }
    auto* cast=role->GetPendingSpell();if(!cast)return mrcFalse;
    if(family==45878) {
        if(role->GetCurrentMountID()!=22)return mrcFalse;
        if(!Ready(role,45878,20000,false))return mrcFalse;
        const INT64 x=cast->GetScanner().GetTargetX(),y=cast->GetScanner().GetTargetY();
        if(g_Abs(x-role->GetX())>6*GRID_WIDTH||g_Abs(y-role->GetY())>6*GRID_WIDTH||!role->BlinkTo(x,y))return mrcFalse;
        Ready(role,45878,20000);Remove(role,45889);Timed(role,45921,5100,Tune("rabbit_heal_tick",5));return mrcTrue;
    }
    if(family==PegasusSpell)return OpenPegasusMenu(role)?mrcTrue:mrcFalse;
    return mrcFalse;
}
void Incoming(CBullet* bullet) {
    if(!bullet||bullet->GetBulletType()!=betDamage||bullet->GetEffectValue()<=0)return;
    auto* target=bullet->GetTarget();if(!target||target->GetObjType()!=otRole)return;
    auto* role=static_cast<CRole*>(target);
    RememberCounter(role,bullet);
    if(auto* shield=Find(role,45906)) {
        if(role->GetRemainAbsorb()>0){Remove(role,45906);return;} // a newer native absorption shield replaces it
        int remaining=0;if(shield->GetExtraData(0,remaining)&&remaining>0) {
            int absorb=int((std::min)(INT64(remaining),INT64(bullet->GetEffectValue())*20/100));
            bullet->SetEffectValue(bullet->GetEffectValue()-absorb);shield->SetExtraData(0,remaining-absorb);
            if(remaining<=absorb)Remove(role,45906);
        }
    }
}
int BeforeHpLoss(CCharacter* target,int change) {
    if(!target||target->GetObjType()!=otRole||change>=0||target->IsDead())return change;
    auto* role=static_cast<CRole*>(target);
    if(role->GetState()!=rsPlaying||role->IsLoading()||role->GetHp()<=0)return change;
    if(change<=-role->GetHp()&&Effective(role,48)&&!Find(role,45977)&&!Find(role,45978)&&Ready(role,45978,14400000)) {
        Timed(role,45977,14400000);
        Timed(role,45984,1000);
        return (std::max)(1,int(role->GetAttr(catMaxHp)/2))-role->GetHp();
    }
    return change;
}
int DotDamage(CCharacter* source,int aura,int resist,int value) {
    if(!source||source->GetObjType()!=otRole||value<=0)return value;auto* role=static_cast<CRole*>(source);
    const int strength=Find(role,45946)?60:Find(role,45945)?30:0;
    static const auto bleed=[] {std::set<int> ids{15474};std::ifstream f("commonconfig/setting/ws_mount_bleed.txt");std::string s;int id;
        while(std::getline(f,s)){std::istringstream row(s);if(row>>id&&id>0)ids.insert(id);}return ids;}();
    return strength&&(resist==aurtBurn||bleed.count(aura))?int((std::min)(INT64(INT_MAX),INT64(value)*(100+strength)/100)):value;
}
void Resolved(CBullet* bullet) {
    if(!bullet||bullet->GetBulletType()!=betDamage||bullet->GetEffectFlag().CheckFlag(sfbMiss)||bullet->GetEffectFlag().CheckFlag(sfbDodge)||bullet->GetEffectFlag().CheckFlag(sfbImmune))return;
    const bool swamp=bullet->GetSpellExParam()->m_nX[3]==MountDamageSignature&&bullet->GetSpellExParam()->m_nX[1]==45952;
    auto* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    auto* source=actor&&actor->GetObjType()==otRole?static_cast<CRole*>(actor):nullptr;auto* target=bullet->GetTarget();
    if(!actor||!target||target->IsDead())return;
    if(source&&swamp)AuraTo(source,target,45955,5000);
    if(source&&bullet->GetTargetHpChangeValue()<0&&bullet->GetSpellExParam()->m_nX[3]!=MountDamageSignature&&bullet->GetSpellID()<45870)
        if(Find(source,45973)) {Remove(source,45973);AuraTo(source,target,45975,6000,Tune("scorpion_poison_tick",5));}
    if(source&&bullet->GetSpellExParam()->m_nX[3]!=MountDamageSignature&&bullet->GetSpellID()==45956&&g_Random(100)<Tune("dragon_freeze_chance",20))AuraTo(source,target,45959,2000);
    if(source&&bullet->GetSpellID()==45976&&g_Random(100)<Tune("phoenix_burn_chance",20))AuraTo(source,target,45982,10000,20);
    if(target->GetObjType()!=otRole)return;
    auto* victim=static_cast<CRole*>(target);
    const unsigned counters=TakeCounter(victim,bullet);
    if(!counters||actor->IsDead()||actor==victim||!victim->CanAttack(actor))return;
    if((counters&ThunderCounter)&&Ready(victim,45874,20000))Damage(victim,actor,45871,20);
    if((counters&IceCounter)&&Ready(victim,45948,Tune("ice_retaliate_cooldown_ms",20000))) {
        if(Damage(victim,actor,45956,Tune("ice_retaliate_damage",20)))AuraTo(victim,actor,45949,2100);
    }
}
int HolyComponent(CCharacter* source,CCharacter* target,int value) {
    if(source&&source->GetObjType()==otRole) {
        auto* role=static_cast<CRole*>(source);
        if(auto* a=Find(role,45969))value+=std::clamp(a->GetExtraParam()->m_nX[0],0,10000);
        if(Find(role,45987))value+=Tune("pegasus_holy",10);
    }
    int defense=0;
    if(target)for(int id:{45935,45987}) {
        auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);if(!info)continue;
        auto* a=target->GetAuraList().BeginAura(info->GetAttr(aatType));
        while((a=target->GetAuraList().NextAura(info->GetAttr(aatType),a))!=nullptr)
            if(a->GetID()==id&&!a->NeedRemove())defense=(std::max)(defense,Tune("holy_defense",10));
    }
    return (std::max)(0,value-defense);
}
