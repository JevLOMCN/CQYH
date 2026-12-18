#include "stdafx.h"
#include "sorcerer_auto_skill.h"
#include "role.h"
#include "npc.h"
#include "rogue_instant_self.h"
#include "region.h"
#include "spell.h"
#include "spell_set.h"
#include "spell_instance.h"
#include "aura_instance.h"
#include "game_world.h"
#include "message_handler.h"
#include "c2g_message.h"
#include "trade.h"
#include "stall.h"
#include "sorcerer_cond_switch_policy.h"
#include "sorcerer_spell_policy.h"
#include <map>
#include <array>

namespace cqyh { namespace sorcerer_auto {
namespace {
struct Config { int id, range, interval, buff[3]; bool target; };
// Actual WS AssistSettingList, matching the working C# server's slot103 bits.
const Config configs[] = {
    {3211,8,1000,{32119},true}, {3207,8,1000,{32072},true},
    {3210,8,1000,{32109},true}, {3213,1,1000,{32041,32042},false},
    {3216,8,1000,{},true}, {3215,1,1000,{32150,32151,32152},true},
    {3205,8,1000,{32050,32051,32053},true}, {3209,8,1000,{},true},
    {3202,7,10000,{},true}
};
struct State {
    CRole* owner{}; CScene* scene{};
    int next{}, expires{}; bool pending{}, automatic{};
    ExternalMessage::C2G_CAST_SPELL_EX manual{};
    std::array<int,16> retry{};
};
auto& states = *new std::map<UINT32,State>;
bool replaying = false; // All world/handler execution is on the game thread.
bool Valid(CRole* r) {
    return r && (r->GetClass()==clsSorcerer||r->GetClass()==clsTaoist||r->GetClass()==clsRogue) && r->GetState()==rsPlaying
        && !r->IsLoading() && !r->IsDead() && r->GetHp()>0 && r->GetScene()
        && !r->IsFreeMode() && !r->GetTrade()->IsTrading()
        && r->GetStall()->GetStallState()==essNotOpen;
}
void Complete(CRole* r, State& s) {
    if(s.pending) CCliMessageHandler::GetInstance().DoCastOver(r,s.manual.wSpellID,s.manual.bySerial);
    s.pending=false;
}
bool HasBuff(CCharacter* target,const Config& cfg) {
    for(int type=auetNone;type<auetTotal;++type) {
        auto a=target->GetAuraList().BeginAura(type);
        while((a=target->GetAuraList().NextAura(type,a))!=nullptr) {
            if(a->NeedRemove())continue;
            for(int id:cfg.buff)if(id && a->GetID()==id)return true;
            if(cfg.id==3215 && a->GetID()==32153)return true;
            // Infusion's own status also prevents repeated refresh casts.
            if(cfg.id==3213 && a->GetID()>=32130 && a->GetID()<=32136)return true;
        }
    }
    return false;
}
bool TaoBuff(CCharacter* actor,int id,int first=0,int last=0) {
    for(int type=auetNone;type<auetTotal;++type) {
        auto* a=actor->GetAuraList().BeginAura(type);
        while((a=actor->GetAuraList().NextAura(type,a))!=nullptr)
            if(!a->NeedRemove()&&(a->GetSpellID()==id||(first&&a->GetID()>=first&&a->GetID()<=last)))return true;
    }
    return false;
}
bool TaoPet(CRole* r,int family) {
    for(int i=0;i<r->GetPetCount();++i)if(auto* pet=CGameWorld::GetInstance().FindNpc(r->GetPetNpcID(i))) {
        if(pet->IsDead()||pet->IsDeleteSelf()||pet->GetHostID()!=r->GetObjID()||pet->GetPetAliveFrm()<=0)continue;
        const int type=pet->GetPetType();
        if((family==1&&(type==1||type==5||type==6||type==9))
            ||(family==2&&(type==2||type==4||type==7||type==8))||(family==3&&type>=10&&type<=13))return true;
    }
    return false;
}
bool TryTaoist(CRole* r,State& s,int now) {
    // No automatic producer runs inside manual admission or a real action.
    if(r->IsCasting()||r->GetPendingSpell()||r->HasCachedSpell()||r->GetMoveState()!=CMS_STAND
        ||r->GetMoveTimer()>now||r->GetFlag().CheckFlag(cfOnMount)||!CGameWorld::GetInstance().CanCast())return false;
    const unsigned mask=static_cast<unsigned>(r->GetClientVariable(103));
    // spell, checkbox bit, aura range, missing pet family, normal retry period.
    const int cfg[][6]={{3007,5,30070,30079,0,3000},{3006,6,30060,30069,0,3000},
        {3015,15,30150,30159,0,1000},{3025,9,30250,30257,0,1000},
        {3027,10,30270,30279,0,3000},{3008,7,0,0,1,3000},
        {3003,7,0,0,2,3000},{3024,3,0,0,3,3000},{3002,4,0,0,0,3000},{3004,8,0,0,0,3000}};
    for(unsigned i=0;i<sizeof(cfg)/sizeof(cfg[0]);++i) {
        const auto& c=cfg[i];if(!(mask&(1u<<c[1]))||s.retry[i]>now)continue;
        int id=c[0];if(id==3008&&!r->GetSpellBook().GetMainSpell(3008))id=3019;
        auto* set=r->GetSpellBook().GetSpellSet(id);auto* spell=set?set->GetSpell():nullptr;
        if(!spell||spell->GetAttr(satCastType)!=spctActive||!r->IsSpellCooldownReady(spell))continue;
        if(c[4]&&TaoPet(r,c[4]))continue;
        CCharacter* target=r;
        if(id==3002) {
            target=nullptr;INT64 least=RATE_MAX;
            for(int j=0;j<r->GetPetCount();++j)if(auto* pet=CGameWorld::GetInstance().FindNpc(r->GetPetNpcID(j))) {
                if(pet->IsDead()||pet->GetHostID()!=r->GetObjID()||pet->GetScene()!=r->GetScene()||pet->GetAttr(catMaxHp)<=0)continue;
                const INT64 pct=static_cast<INT64>(pet->GetHp())*RATE_MAX/pet->GetAttr(catMaxHp);
                if(pct<8000&&pct<least){least=pct;target=pet;}
            }
            if(!target)continue;
        } else if(id==3004) {
            UINT32 targetID=r->GetFocusID();if(!targetID)targetID=r->GetClientUploadTargetID();
            target=CGameWorld::GetInstance().FindValidCharacter(targetID);
            if(!target||target==r||target->IsDead()||target->GetScene()!=r->GetScene()||!r->CanAttack(target))continue;
            if(TaoBuff(target,3004,30040,30049))continue;
        } else if(c[2]&&TaoBuff(r,id,c[2],c[3]))continue;
        s.retry[i]=now+CONVERT_TIME(1000); // failures are throttled, never sent as red error spam
        const int serial=r->GetSpellSerial();
        const int result=r->CastSpell(spell,target,target->GetX(),target->GetY(),target->GetZ());
        if(result!=errSuccess)continue;
        s.retry[i]=now+CONVERT_TIME(c[5]);s.automatic=r->IsCasting()!=FALSE;
        if(auto* cast=r->GetCastingSpell())set->RecordNextSpell(r,cast->GetAttr(satNextSpell),cast->GetResetTimeFrm());
        if(r->GetSpellSerial()==serial)r->SetSpellSerial((serial+1)&255);
        return true;
    }
    return false;
}
bool TryRogue(CRole* r,State& s,int now) {
    if(r->IsCasting()||r->GetPendingSpell()||r->HasCachedSpell()||r->GetMoveState()!=CMS_STAND
        ||r->GetMoveTimer()>now||r->GetFlag().CheckFlag(cfOnMount)||!CGameWorld::GetInstance().CanCast())return false;
    const unsigned mask=static_cast<unsigned>(r->GetClientVariable(103));
    const int cfg[][2]={{1533,15},{1546,16},{1548,19},{1541,17},{1542,18}};
    for(unsigned i=0;i<5;++i) {
        if(!(mask&(1u<<cfg[i][1]))||s.retry[i]>now)continue;
        int id=cfg[i][0];if(id==1541&&!r->GetSpellBook().GetMainSpell(1541))id=1549;
        auto* set=r->GetSpellBook().GetSpellSet(id);auto* spell=set?set->GetSpell():nullptr;
        if(!spell||!r->IsSpellCooldownReady(spell))continue;
        CCharacter* target=r;
        if(id==1533) {if(TaoBuff(r,1533,15300,15300)||TaoBuff(r,1533,15334,15335)||TaoBuff(r,1533,15338,15338))continue;}
        else if(id==1546) {if(TaoBuff(r,1546,15460,15468))continue;}
        else {
            UINT32 victim=r->GetClientUploadTargetID();if(!victim)victim=r->GetFocusID();
            target=CGameWorld::GetInstance().FindValidCharacter(victim);
            if(!target||target==r||target->IsDead()||target->GetScene()!=r->GetScene()||!r->CanAttack(target))continue;
            if(target->GetObjType()==otNpc&&static_cast<CNpc*>(target)->NeverBeHit())continue;
            if(r->CheckTarget(target,spell->GetAttr(satTargetObjType),spell->GetAttr(satTargetRelationship),
                spell->GetAttr(satTargetStance),spell->GetAttr(satTargetDeadLimit),spell->GetAttr(satTargetCheckNode))!=errSuccess)continue;
            bool owned=false;
            for(int type=auetNone;type<auetTotal;++type){auto* aura=target->GetAuraList().BeginAura(type);
                while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
                    if(!aura->NeedRemove()&&aura->GetSpellID()==id&&aura->GetCasterID()==r->GetObjID())owned=true;}
            if((id==1548||id==1541||id==1549)&&owned)continue;
        }
        s.retry[i]=now+CONVERT_TIME(1000);
        const int serial=r->GetSpellSerial();
        if(target!=r)r->RotateToMirDir8(g_GetMirDirection8(r->GetX()/GRID_WIDTH,r->GetY()/GRID_WIDTH,target->GetX()/GRID_WIDTH,target->GetY()/GRID_WIDTH),0);
        int result=id==1533?cqyh::rogue_instant::Cast(r,spell):r->CastSpell(spell,target,target->GetX(),target->GetY(),target->GetZ());
        if(result!=errSuccess)continue;
        s.automatic=r->IsCasting()!=FALSE;s.retry[i]=now+CONVERT_TIME(1500);
        if(auto* casting=r->GetCastingSpell())set->RecordNextSpell(r,casting->GetAttr(satNextSpell),casting->GetResetTimeFrm());
        if(r->GetSpellSerial()==serial)r->SetSpellSerial((serial+1)&255);
        return true;
    }
    return false;
}
bool Try(CRole* r,State& s,int now) {
    if(r->GetClass()==clsTaoist)return TryTaoist(r,s,now);
    if(r->GetClass()==clsRogue)return TryRogue(r,s,now);
    const unsigned mask=static_cast<unsigned>(r->GetClientVariable(103));
    if(!mask || r->IsCasting() || r->GetPendingSpell()
        || (r->GetMoveState()==CMS_MOVE && r->GetMoveTimer()>now))return false;
    for(unsigned bit=0;bit<9;++bit) {
        const auto& cfg=configs[bit];
        if(!(mask&(1u<<bit)) || s.retry[bit]>now)continue;
        int id=cfg.id;
        if(id==3207 && r->GetSpellBook().GetMainSpell(3218))id=3218;
        auto set=r->GetSpellBook().GetSpellSet(id);
        auto spell=set?set->GetSpell():nullptr;
        if(!spell)continue;
        auto target=static_cast<CCharacter*>(r);
        if(cfg.target) {
            UINT32 targetId=s.pending?s.manual.dwTargetID:r->GetFocusID();
            if(!targetId)targetId=r->GetClientUploadTargetID();
            if(!targetId)targetId=r->GetLastTargetID();
            target=CGameWorld::GetInstance().FindValidCharacter(targetId);
            if(!target || target==r || target->IsDead() || target->GetScene()!=r->GetScene()
                || !r->CanAttack(target))continue;
            if(g_Abs(target->GetX()-r->GetX())>cfg.range*GRID_WIDTH
                ||g_Abs(target->GetY()-r->GetY())>cfg.range*GRID_WIDTH)continue;
        }
        // Switch skills apply their aura to the caster, never the victim.
        auto buffTarget=(id==3215)?static_cast<CCharacter*>(r):target;
        if(HasBuff(buffTarget,cfg))continue;
        if(id==3215 && !cqyh::sorcerer::CanPayDevour(r->GetMp(),
            cqyh::sorcerer::DevourAmount(r->GetAttr(catMaxMp),spell->GetExParam()->m_nX[0],
                spell->GetExParam()->m_nX[1]),r->IsDead()))continue;
        s.retry[bit]=now+CONVERT_TIME(bit==8?1000:500);
        if(r->GetFlag().CheckFlag(cfOnMount))continue;
        const int serial=r->GetSpellSerial();
        int result;
        if(spell->GetAttr(satCastType)==spctSwitch)
            result=r->CastInstantSpell(r,spell,r,r->GetX(),r->GetY(),r->GetZ());
        else if(spell->GetAttr(satCastType)==spctActive)
            result=r->CastSpell(spell,target,target->GetX(),target->GetY(),target->GetZ());
        else continue;
        if(result!=errSuccess)continue;
        s.retry[bit]=now+CONVERT_TIME(cfg.interval);
        s.automatic=r->IsCasting()!=FALSE;
        if(auto casting=r->GetCastingSpell())
            set->RecordNextSpell(r,casting->GetAttr(satNextSpell),casting->GetResetTimeFrm());
        // CastSpell uses the current serial; reserve the next one for another auto cast.
        if(r->GetSpellSerial()==serial)r->SetSpellSerial((serial+1)&255);
        return true;
    }
    return false;
}
State& Get(CRole* r) {
    auto& s=states[r->GetObjID()];
    if(s.owner!=r || s.scene!=r->GetScene()) {
        if(s.owner==r)Complete(r,s);
        s=State{};s.owner=r;s.scene=r->GetScene();
    }
    return s;
}
}
void Forget(CRole* r) { if(r)states.erase(r->GetObjID()); }
void Cancel(CRole* r,int spell) {
    if(!r)return;
    auto i=states.find(r->GetObjID());
    if(i!=states.end() && i->second.owner==r && i->second.pending
        && i->second.manual.wSpellID==spell)Complete(r,i->second);
}
bool DeferManual(CRole* r,const ExternalMessage::C2G_CAST_SPELL_EX& request) {
    if(replaying || !Valid(r))return false;
    auto& s=Get(r);
    // Never run an assist from the manual-entry handler. Keep only a latest
    // manual request behind an automatic cast already in progress.
    if(!s.pending && !(s.automatic && (r->IsCasting()||r->GetPendingSpell())))return false;
    if(s.pending)Complete(r,s);
    s.pending=true;s.manual=request;
    s.expires=CGameWorld::GetInstance().GetGameFrame()+CONVERT_TIME(5000);
    return true;
}
void Frame(CRole* r) {
    if(!r || (r->GetClass()!=clsSorcerer&&r->GetClass()!=clsTaoist&&r->GetClass()!=clsRogue))return;
    if(!Valid(r)) {
        auto i=states.find(r->GetObjID());
        if(i!=states.end()){Complete(r,i->second);states.erase(i);}
        return;
    }
    auto& s=Get(r);
    const int now=CGameWorld::GetInstance().GetGameFrame();
    if(s.pending && now>=s.expires)Complete(r,s);
    if(r->IsCasting() || r->GetPendingSpell())return;
    const bool completedAutomatic=s.automatic;s.automatic=false;
    if(s.pending) {
        auto request=s.manual;s.pending=false;
        replaying=true;
        CCliMessageHandler::GetInstance().ReplayDeferredCastSpell(r,reinterpret_cast<const char*>(&request));
        replaying=false;s.next=now+CONVERT_TIME(200);return;
    }
    // Allow the client's retained manual input to arrive after an automatic
    // acknowledgement instead of immediately chaining another assist.
    if(completedAutomatic){s.next=now+CONVERT_TIME(200);return;}
    if(now>=s.next){s.next=now+CONVERT_TIME(100);Try(r,s,now);}
}
}}
