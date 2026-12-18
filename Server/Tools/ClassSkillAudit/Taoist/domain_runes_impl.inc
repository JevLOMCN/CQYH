// Included in the isolated next-version Taoist TU, never the frozen live TU.
namespace {
constexpr int DomainAreaMarker=-30221;
struct DomainRuneRow {int flat,rate,chance,areaFlat,areaRate,node;};
const std::vector<DomainRuneRow>& DomainRuneRows()
{
    static auto* rows=new std::vector<DomainRuneRow>();static bool loaded=false;
    if(loaded)return *rows;loaded=true;
    CTabFile tab;if(!tab.Init("commonconfig/setting/taoist_domain_runes.txt",0))return *rows;
    std::vector<DomainRuneRow> candidate(4);bool seen[4]={};
    for(int i=0;i<tab.GetRowCount();++i)
    {
        int rank=-1;DomainRuneRow r={};
        if(!tab.ReadData("Rank",i,rank) || rank<0 || rank>3 || seen[rank]
           || !tab.ReadData("PoisonFlat",i,r.flat) || !tab.ReadData("PoisonRate",i,r.rate)
           || !tab.ReadData("AreaChancePerPetLevel",i,r.chance)
           || !tab.ReadData("AreaFlat",i,r.areaFlat) || !tab.ReadData("AreaRate",i,r.areaRate)
           || !tab.ReadData("AreaBeforeEffect",i,r.node)
           || r.flat<0 || r.flat>1000 || r.rate<0 || r.rate>RATE_MAX
           || r.chance<0 || r.chance>RATE_MAX || r.areaFlat<0 || r.areaFlat>1000
           || r.areaRate<0 || r.areaRate>RATE_MAX || r.node<=0)return *rows;
        seen[rank]=true;candidate[rank]=r;
    }
    for(bool present:seen)if(!present)return *rows;
    rows->swap(candidate);return *rows;
}
bool RegisteredCore(CRole* owner,CNpc* pet)
{
    if(!owner || owner->IsDead() || owner->IsLoading() || !pet || !CoreFamily(pet)
       || !pet->IsPet() || pet->IsDead() || pet->GetHostID()!=owner->GetObjID()
       || pet->GetScene()!=owner->GetScene())return false;
    for(int i=0;i<owner->GetPetCount();++i)if(owner->GetPetNpcID(i)==pet->GetObjID())return true;
    return false;
}
bool BothCoreFamilies(CRole* owner)
{
    bool skeleton=false,beast=false;
    for(int i=0;i<owner->GetPetCount();++i)
    {
        CNpc* pet=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!RegisteredCore(owner,pet))continue;
        skeleton|=CoreFamily(pet)==1;beast|=CoreFamily(pet)==2;
    }
    return skeleton && beast;
}
bool PoisonedOrdinary(CCharacter* target,UINT32 owner)
{
    if(!target || target->IsDead() || !cqyh::class_skill::HasMonsterFamily(target,0,true)
       || cqyh::class_skill::NpcQuality(target)!=0)return false;
    for(int id:{30040,30041})if(CAuraInstance* aura=Owned(target,id,owner))
        if(aura->GetRemainFrm()>0)return true;
    return false;
}
bool CoreAttack(int id)
{
    return domain_policy::Primary(id);
}
void DomainTrace(CRole* owner,CBullet* bullet,const char* phase,INT64 before,INT64 after,int chance=-1,int roll=-1)
{
    static int budget=96;const char* user=owner?owner->GetUserName():nullptr;
    if(budget<=0 || !owner || owner->GetObjID()==192 || !user || std::strncmp(user,"wsflow_",7)!=0)return;
    --budget;INF("taoist_domain phase=%s owner=%u actor=%u target=%u spell=%d serial=%d cast=%d effect=%d before=%lld after=%lld chance=%d roll=%d",phase,owner->GetObjID(),bullet->GetCasterID(),bullet->GetTarget()?bullet->GetTarget()->GetObjID():0,bullet->GetSpellID(),bullet->GetSpellSerial(),bullet->GetCastSerial(),bullet->GetEffectSerial(),before,after,chance,roll);
}
std::map<CBullet*,UINT32>& DomainEligibleHits(){static auto* hits=new std::map<CBullet*,UINT32>();return *hits;}
void DomainRuneBeforeDamage(CBullet* bullet)
{
    if(!bullet)return;DomainEligibleHits().erase(bullet);
    if(bullet->GetBulletType()!=betDamage || bullet->GetTargetHpChangeValue()>=0
       || bullet->GetSpellExParam()->m_nX[3]==DomainAreaMarker || !CoreAttack(bullet->GetSpellID()))return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!actor || actor->GetObjType()!=otNpc)return;
    CNpc* pet=static_cast<CNpc*>(actor);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    if(!RegisteredCore(owner,pet) || !PoisonedOrdinary(bullet->GetTarget(),owner->GetObjID()))return;
    CSpell* domain=Learned(owner,3022);
    if(domain && domain->GetRuneSlot()==1)DomainEligibleHits()[bullet]=owner->GetObjID();
}
// Runs at the already integrated post-defense/pre-global Holy hook. Root/rune
// state is read for every hit; removing a rune or losing a pet takes effect now.
void DomainRuneDamage(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage || bullet->GetEffectValue()<=0)return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();if(!actor || !target)return;
    if(bullet->GetSpellExParam()->m_nX[3]==DomainAreaMarker)
    {
        // The dynamic copy is NPC-only; enforce ordinary/wild status here too.
        if(!cqyh::class_skill::HasMonsterFamily(target,0,true) || cqyh::class_skill::NpcQuality(target)!=0)bullet->SetEffectValue(0);
        return;
    }
    if(CSpell* domain=Learned(actor,3022))
        if(domain_policy::Tongtian(domain->GetRuneSlot(),bullet->GetSpellID(),BothCoreFamilies(static_cast<CRole*>(actor))))
        {
            const INT64 before=bullet->GetEffectValue();
            bullet->SetEffectValue(before+g_Max(0,domain->GetExParam()->m_nX[0]));
            DomainTrace(static_cast<CRole*>(actor),bullet,"tongtian",before,bullet->GetEffectValue());
        }
    if(actor->GetObjType()!=otNpc || !CoreAttack(bullet->GetSpellID()))return;
    CNpc* pet=static_cast<CNpc*>(actor);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    if(!RegisteredCore(owner,pet))return;
    // User-authorized minimal reconstruction: only a learned advanced summon
    // and a live registered Beast primary attack; never Skeleton/Moon/area.
    if(CoreFamily(pet)==2 && Learned(owner,3008))
        if(CSpell* strengthened=Learned(owner,3108))
        {
            const INT64 before=bullet->GetEffectValue();
            const int flat=domain_policy::StrengthenFlat(true,true,CoreFamily(pet),bullet->GetSpellID(),strengthened->GetExParam()->m_nX[0]);
            bullet->SetEffectValue(before+flat);DomainTrace(owner,bullet,"strengthen3108",before,bullet->GetEffectValue());
        }
    if(!PoisonedOrdinary(target,owner->GetObjID()))return;
    CSpell* domain=Learned(owner,3022);if(!domain || domain->GetRuneSlot()!=1)return;
    const auto& rows=DomainRuneRows();int rank=domain->GetLevel();if(rows.size()!=4 || rank<0 || rank>3)return;
    const auto& row=rows[rank];
    const INT64 before=bullet->GetEffectValue();
    bullet->SetEffectValue(before*(RATE_MAX+row.rate)/RATE_MAX+row.flat);
    DomainTrace(owner,bullet,"tongling",before,bullet->GetEffectValue());
}
void DomainRuneAfterDamage(CBullet* bullet)
{
    if(!bullet)return;
    auto eligible=DomainEligibleHits().find(bullet);if(eligible==DomainEligibleHits().end())return;
    const UINT32 expectedOwner=eligible->second;DomainEligibleHits().erase(eligible);
    if(bullet->GetTargetHpChangeValue()>=0)return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!actor || actor->GetObjType()!=otNpc)return;
    CNpc* pet=static_cast<CNpc*>(actor);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    CCharacter* target=bullet->GetTarget();
    if(!RegisteredCore(owner,pet) || owner->GetObjID()!=expectedOwner || !target)return;
    CSpell* domain=Learned(owner,3022);if(!domain || domain->GetRuneSlot()!=1)return;
    const auto& rows=DomainRuneRows();const int rank=domain->GetLevel();if(rows.size()!=4 || rank<0 || rank>3)return;
    // One natural roll per primary attack, not per hit of a multi-target spit.
    struct Attack {UINT32 frame;int serial,cast,effect;};
    static std::map<UINT32,Attack> attacks;const UINT32 now=CGameWorld::GetInstance().GetGameFrame();
    for(auto it=attacks.begin();it!=attacks.end();)if(now-it->second.frame>CONVERT_TIME(10000))it=attacks.erase(it);else ++it;
    auto it=attacks.find(pet->GetObjID());
    if(it!=attacks.end() && now-it->second.frame<CONVERT_TIME(1000)
       && it->second.serial==bullet->GetSpellSerial() && it->second.cast==bullet->GetCastSerial()
       && it->second.effect==bullet->GetEffectSerial())return;
    attacks[pet->GetObjID()]={now,bullet->GetSpellSerial(),bullet->GetCastSerial(),bullet->GetEffectSerial()};
    const auto& row=rows[rank];const int chance=domain_policy::AreaChance(row.chance,pet->GetPetLevel());
    if(chance<=0)return;
    const int roll=g_Random(RATE_MAX);DomainTrace(owner,bullet,"area-roll",0,0,chance,roll);
    if(roll>=chance)return;
    CSpell* original=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(bullet->GetSpellID(),bullet->GetSpellLevel(),0);if(!original)return;
    CSpellCopy copy;original->CopyTo(&copy);
    // Preserve the known client attack ID. No invented child spell/template ID.
    for(int attr:{satOnPrepare,satOnCreateBullet,satBeforeRoll,satAfterRoll,satAfterEffect,satCasterCheckNode,satTargetCheckNode})copy.SetAttr(attr,0);
    for(auto& point:copy.GetData()->m_ExCastPoint){point.m_nExCastTime=0;point.m_nExOnCast=0;}
    copy.SetAttr(satOnCast,0);copy.SetAttr(satBeforeEffect,row.node);
    copy.SetAttr(satLockType,spltPos);copy.SetAttr(satRangeType,sprtGridRect);copy.SetAttr(satRangeParam1,3);
    copy.SetAttr(satRangeParam2,0);copy.SetAttr(satUseWeaponRange,0);copy.SetAttr(satIgnoreTargetRadius,1);
    copy.SetAttr(satMaxTargetCount,9);copy.SetAttr(satTargetObjType,2);copy.SetAttr(satTargetRelationship,4);
    copy.SetAttr(satHardTime,0);copy.SetAttr(satSelfCoolDown,0);
    copy.SetX(0,row.areaFlat);copy.SetX(1,row.areaRate);copy.SetX(3,DomainAreaMarker);
    // Emit through the same native scanner/bullet functions as ordinary area
    // effects, without starting another cast or altering the primary cooldown.
    CSpellInstance inst;
    if(!inst.Init(&copy,pet,pet->GetObjID(),now,pet->GetX(),pet->GetY(),pet->GetZ()))return;
    auto& scanner=inst.GetScanner();
    if(!scanner.Init(pet,&copy,pet->GetFaceDirection()))return;
    scanner.SetCenterPt(target->GetX(),target->GetY(),target->GetZ());
    scanner.SetTargetPt(target->GetX(),target->GetY(),target->GetZ());
    if(!scanner.Scan(pet->GetRegion(),pet))return;
    scanner.BeginTarget();int count=0;
    while(TARGET_NODE* node=scanner.NextTarget())
    {
        CCharacter* victim=CGameWorld::GetInstance().FindValidCharacter(node->dwTargetID);
        if(!victim || victim->IsDead() || !cqyh::class_skill::HasMonsterFamily(victim,0,true)
           || cqyh::class_skill::NpcQuality(victim)!=0)continue;
        // Native grid rectangle expands by body radius even when the ignore
        // flag is set. Enforce the stated3x3 cell boundary independently.
        if(g_Abs(victim->GetX()/GRID_WIDTH-target->GetX()/GRID_WIDTH)>1
           || g_Abs(victim->GetY()/GRID_WIDTH-target->GetY()/GRID_WIDTH)>1)continue;
        if(count==0)CCliMessageHandler::GetInstance().DoCharPrepareSpell(pet,&inst,0,target->GetX(),target->GetY(),target->GetZ(),pet->GetWeaponType());
        scanner.DoSingleBullet(&inst,pet,victim,pet,betDamage,node->bIsLocked);
        if(++count>=9)break;
    }
    if(count>0)CCliMessageHandler::GetInstance().DoCharCastSpell(pet,&inst,pet);
}
} // namespace
