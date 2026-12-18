// Current-client missing Taoist runes. Values not present in the client are
// isolated in taoist_missing_runes.txt; native aura snapshots own rollback.
namespace {
struct MissingRuneConfig {int shenfu,heal,attack,duration;};
const MissingRuneConfig& MissingRunes()
{
    static MissingRuneConfig cfg={0,0,0,0};static bool loaded=false;
    if(loaded)return cfg;loaded=true;CTabFile tab;
    if(!tab.Init("commonconfig/setting/taoist_missing_runes.txt",0))return cfg;
    for(int i=0;i<tab.GetRowCount();++i){int enabled=0;MissingRuneConfig row={};
        if(tab.ReadData("Enabled",i,enabled)&&enabled==1&&tab.ReadData("ShenfuTaoRate",i,row.shenfu)
        &&tab.ReadData("YaoyueHealRate",i,row.heal)&&tab.ReadData("YaoyueAttackRate",i,row.attack)
        &&tab.ReadData("YaoyueDurationMs",i,row.duration)&&row.shenfu>=0&&row.shenfu<=10000
        &&row.heal>=0&&row.heal<=10000&&row.attack>=0&&row.attack<=10000&&row.duration>0&&row.duration<=60000){cfg=row;break;}}
    return cfg;
}
bool RegisteredRunePet(CRole* owner,CNpc* pet)
{
    if(!owner||!pet||owner->IsDead()||owner->IsLoading()||pet->IsDead()||!pet->GetPetAliveFrm()
       ||pet->GetHostID()!=owner->GetObjID()||pet->GetScene()!=owner->GetScene())return false;
    for(int i=0;i<owner->GetPetCount();++i)if(owner->GetPetNpcID(i)==pet->GetObjID())return true;
    return false;
}
void RunePetRefresh(CRole* owner,CNpc* pet)
{
    if(!pet)return;
    const int family=CoreFamily(pet);CSpell* skill=Learned(owner,3001);
    const bool active=RegisteredRunePet(owner,pet)&&family&&skill&&skill->GetRuneSlot()==4;
    const int value=active?static_cast<int>(INT64(g_Max(0,owner->GetAttr(catMaxTaoAtk)))*MissingRunes().shenfu/RATE_MAX):0;
    const int wanted=family==1?30018:30019;
    bool matched=false;
    for(int id:{30018,30019})if(CAuraInstance* old=pet->GetFirstAura(id)){
        if(active&&id==wanted&&old->GetCasterID()==owner->GetObjID()&&old->GetExtraParam()->m_nX[0]==value){matched=true;continue;}
        pet->RemoveAura(old,TRUE);
    }
    if(matched||!active||value<=0)return;
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(wanted)){
        ExtraParam xp={};xp.m_nX[0]=value;pet->AppendAura(aura,owner,owner->GetObjID(),&xp,0,1,3001,skill->GetLevel());}
}
void RuneHeal(CCharacter* caster,CCharacter* target,CSpell* basis,int amount)
{
    if(!caster||!target||!basis||amount<=0||caster->IsDead()||target->IsDead()
       ||target->GetScene()!=caster->GetScene()||target->GetHp()>=target->GetAttr(catMaxHp))return;
    CSpellCopy copy;basis->CopyTo(&copy);
    for(int attr:{satBeforeRoll,satAfterRoll,satBeforeEffect,satAfterEffect,satOnCreateBullet})copy.SetAttr(attr,0);
    copy.SetAttr(satAttackType,spatNone);copy.SetAttr(satJudgeType,spjtDirectly);copy.SetAttr(satSpeed,0);
    CSpellInstance cast;if(cast.Init(&copy,caster,caster->GetObjID(),CGameWorld::GetInstance().GetGameFrame(),target->GetX(),target->GetY(),target->GetZ())!=errSuccess)return;
    if(cast.GetScanner().Init(caster,&copy,caster->GetFaceDirection())!=errSuccess)return;
    if(CBullet* heal=cast.GetScanner().DoSingleBullet(&cast,caster,target,caster,betHeal,TRUE))heal->SetX(amount);
}
std::map<CBullet*,int>& RuneHitHp(){static auto* v=new std::map<CBullet*,int>();return *v;}
void RuneCapture(CBullet* b)
{
    if(!b)return;RuneHitHp().erase(b);
    if(b->GetBulletType()==betDamage&&b->GetTarget()&&!b->GetTarget()->IsDead()&&b->GetTargetHpChangeValue()<0)
        RuneHitHp()[b]=b->GetTarget()->GetHp();
}
void RuneDamage(CBullet* b)
{
    if(!b||b->GetBulletType()!=betDamage||b->GetSpellID()!=3010||b->GetSpellRuneSlot()!=3||b->GetEffectValue()<=0)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());
    CSpell* learned=Learned(owner,3010);if(!learned||learned->GetRuneSlot()!=3)return;
    if(b->GetTarget()&&b->GetTarget()->GetObjType()==otRole)
        b->SetEffectValue(static_cast<int>(INT64(b->GetEffectValue())*cqyh::class_skill::Extra(3010,b->GetSpellLevel(),3,6)/RATE_MAX));
}
void RuneAfterDamage(CBullet* b)
{
    if(!b)return;auto it=RuneHitHp().find(b);if(it==RuneHitHp().end())return;
    const int before=it->second;RuneHitHp().erase(it);CCharacter* target=b->GetTarget();
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());
    if(!caster||!target||before<=target->GetHp()||b->GetTargetHpChangeValue()>=0)return;
    // The target marker is consumed by a real positive hit from any attacker.
    if(CAuraInstance* lost=target->GetFirstAura(30101)){
        const UINT32 cd=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,30101);
        if(caster->GetCoolDown().CheckReady(cd)){
            CSpell* basis=CSpellConfig::GetInstance().FindSpellTemplate(3010,lost->GetSpellLevel(),3);
            RuneHeal(caster,caster,basis,g_Max(0,lost->GetExtraParam()->m_nX[0]));INT32 delay=CONVERT_TIME(500);caster->AddCooldown(cd,delay);}}
    if(CSpell* skill=Learned(caster,3010))if(b->GetSpellID()==3010&&b->GetSpellRuneSlot()==skill->GetRuneSlot()){
        const int rune=b->GetSpellRuneSlot(),rank=b->GetSpellLevel();
        if(rune==3&&!target->IsDead()){
            if(CAura* bleed=CSpellConfig::GetInstance().FindAuraTemplate(30102)){
                CAuraInstance* prior=Owned(target,30102,caster->GetObjID());
                const int stacks=prior?g_Min(5,prior->GetStackCount()+1):1;
                if(prior)target->RemoveAura(prior,TRUE);
                ExtraParam xp={};xp.m_nX[0]=cqyh::class_skill::Extra(3010,rank,3,5)*stacks;
                if(CAuraInstance* a=target->AppendAura(bleed,caster,caster->GetObjID(),&xp,CONVERT_TIME(4000),1,3010,rank))a->SetStackCount(stacks);}
            if(target->GetObjType()==otRole)if(CAura* lost=CSpellConfig::GetInstance().FindAuraTemplate(30101)){
                if(CAuraInstance* old=Owned(target,30101,caster->GetObjID()))target->RemoveAura(old,TRUE);
                ExtraParam xp={};xp.m_nX[0]=g_Max(0,skill->GetExParam()->m_nX[1]);
                target->AppendAura(lost,caster,caster->GetObjID(),&xp,CONVERT_TIME(g_Max(1,skill->GetExParam()->m_nX[3])*1000),1,3010,rank);}}
        if(rune==4){
            int stacks=1;if(CAuraInstance* old=caster->GetFirstAura(30103)){int n=0;old->GetExtraData(0,n);stacks=g_Min(5,n+1);caster->RemoveAura(old,TRUE);}
            if(CAura* hp=CSpellConfig::GetInstance().FindAuraTemplate(30103)){
                ExtraParam xp={};xp.m_nX[0]=stacks<=2?skill->GetExParam()->m_nX[stacks+1]:cqyh::class_skill::Extra(3010,rank,4,stacks+2);
                if(CAuraInstance* a=caster->AppendAura(hp,caster,caster->GetObjID(),&xp,CONVERT_TIME(10000),1,3010,rank))a->SetExtraData(0,stacks);}}
    }
    if(caster->GetObjType()!=otNpc||!caster->GetHostID()||!target->IsDead()||target->GetHostID()
       ||!cqyh::class_skill::HasMonsterFamily(target,0,true))return;
    CNpc* pet=static_cast<CNpc*>(caster);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    CSpell* skill=Learned(owner,3012);if(!skill||skill->GetRuneSlot()!=2||!RegisteredRunePet(owner,pet))return;
    const auto& cfg=MissingRunes();RuneHeal(pet,pet,skill,static_cast<int>(INT64(pet->GetAttr(catMaxHp))*cfg.heal/RATE_MAX));
    if(CAuraInstance* old=pet->GetFirstAura(30122))pet->RemoveAura(old,TRUE);
    if(CAura* anger=CSpellConfig::GetInstance().FindAuraTemplate(30122)){
        ExtraParam xp={};xp.m_nX[0]=static_cast<int>(INT64(pet->GetAttr(catPhyAtk))*cfg.attack/RATE_MAX);
        xp.m_nX[1]=static_cast<int>(INT64(pet->GetAttr(catMaxPhyAtk))*cfg.attack/RATE_MAX);
        xp.m_nX[2]=static_cast<int>(INT64(pet->GetAttr(catMagAtk))*cfg.attack/RATE_MAX);
        xp.m_nX[3]=static_cast<int>(INT64(pet->GetAttr(catMaxMagAtk))*cfg.attack/RATE_MAX);
        if(cfg.duration>0)pet->AppendAura(anger,owner,owner->GetObjID(),&xp,CONVERT_TIME(cfg.duration),1,3012,skill->GetLevel());}
}
}
