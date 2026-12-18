#include "stdafx.h"
#include "level_skills.h"
#include "role.h"
#include "game_world.h"
#include "spell_config.h"
#include "spell_set.h"
#include "spell_data.h"
#include "tabfile.h"
#include <array>
#include <set>
#include <vector>
#include <fstream>

namespace cqyh { namespace level_skills {
namespace {
struct SkillTier
{
    int starter;
    int advanced;
};

// The fourteen SpellID/SeniorSpellID pairs exported by current item.txt.
constexpr std::array kSkillTiers{
    SkillTier{1043, 1036}, SkillTier{2551, 2537}, SkillTier{3019, 3008},
    SkillTier{1540, 1538}, SkillTier{2055, 2048}, SkillTier{1215, 1208},
    SkillTier{3218, 3207}, SkillTier{1051, 1034}, SkillTier{2560, 2531},
    SkillTier{3028, 3005}, SkillTier{1549, 1541}, SkillTier{2059, 2041},
    SkillTier{1219, 1204}, SkillTier{3217, 3201},
};

std::set<int> roots;
bool loaded=false;
bool Load() {
    if(loaded)return true;
    char path[PATH_LEN];
    snprintf(path,sizeof(path),"%s/setting/spell.txt",CGameWorld::GetInstance().GetConfigPath());
    CTabFile table;
    if(!table.Init(path,2))return false;
    for(int row=0;row<table.GetRowCount();++row) {
        int id=0,rune=0,equip=0,show=0;
        if(!table.ReadData("SpellCommonAttribute.ID",row,id) || id<=0)continue;
        table.ReadData("SpellCommonAttribute.RuneSlotID",row,rune);
        table.ReadData("SpellCommonAttribute.CanEquip",row,equip);
        table.ReadData("ClientCommonAttribute.ShowUIWhenUnlearn",row,show);
        // Public player skill roots only: hidden child/book replacements stay
        // behind their existing acquisition paths. Starter spells are hidden
        // from the unlearned UI but still belong to their normal class.
        if(rune==0 && equip && (show || id==2531 || id==3002 || id==3200))roots.insert(id);
    }
    loaded=!roots.empty();
    return loaded;
}
}
int StarterSpell(int roleClass) {
    switch(roleClass) {
    case clsWarrior:return 1031;case clsMage:return 2531;case clsTaoist:return 3002;
    case clsRogue:return 1531;case clsArcher:return 2041;case clsSpear:return 1201;case clsSorcerer:return 3201;
    default:return 0;
    }
}
bool AutoLearnEnabled() {
    // Same per-area bin marker used by the console; absent/invalid => disabled.
    std::ifstream file("auto-learn-skills.flag");
    if(!file.is_open())file.open("../auto-learn-skills.flag");
    std::string value;if(!(file>>value)||value!="1")return false;
    file>>std::ws;return file.eof();
}
int AdvancedSpell(int starter)
{
    for (const auto& tier : kSkillTiers)
        if (tier.starter == starter)
            return tier.advanced;
    return 0;
}

void ReplaceLowerTier(CRole* role, int advanced)
{
    auto& book = role->GetSpellBook();
    auto* learned = book.GetSpellSet(advanced);
    if (!learned || learned->GetLevel() < 0)
        return;
    for (const auto& tier : kSkillTiers)
    {
        if (tier.advanced != advanced)
            continue;
        auto* starter = book.GetSpellSet(tier.starter);
        if (!starter)
            return;
        const int slot = starter->GetEquipSlot();
        const bool keepExistingAdvancedSlot = learned->GetEquipSlot() >= qssSlotBegin &&
            learned->GetEquipSlot() < qssSlotCount;
        if (role->RemoveSpell(tier.starter) && !keepExistingAdvancedSlot &&
            slot >= qssSlotBegin && slot < qssSlotCount)
            role->EquipSpell(slot, advanced);
        return;
    }
}

void UpgradeLearned(CRole* role,int id) {
    if(!role)return;
    auto& config=CSpellConfig::GetInstance();
    auto set=role->GetSpellBook().GetSpellSet(id);
    auto base=config.FindSpellTemplate(id,0,0);
    if(!set||!base||!base->GetAttr(satCanEquip)||set->GetActualLevel()<0)return;
    for(int step=0;step<MAX_SPELL_LEVEL;++step) {
        const int before=set->GetActualLevel();
        if(before>=MAX_SPELL_LEVEL)break;
        if(!CDataManager<SPELL_PROGRESS_DATA>::GetInstance().GetData(MakeSpellProgressKey(id,before))
            ||!config.FindSpellTemplate(id,before+1,set->GetRuneSlot()))break;
        role->AddSpellPts(id,0);
        if(set->GetActualLevel()==before)break;
    }
}
void Sync(CRole* role) {
    if(!role || role->IsDead() || role->GetClass()<clsPlayerBegin || role->GetClass()>=clsPlayerEnd)return;
    if (!role->IsLoading())
        for (const auto& tier : kSkillTiers)
            ReplaceLowerTier(role, tier.advanced);
    auto& config=CSpellConfig::GetInstance();
    if(AutoLearnEnabled()&&Load())for(int id:roots) {
        if(id==3217)continue; // New characters use the full Demon Missile, not its obsolete starter.
        auto base=config.FindSpellTemplate(id,0,0);
        if(!base)continue;
        const int mask=base->GetAttr(satClass);
        // Imported Sorcerer roots use192; do not teach them to Dragon Lancers
        // merely because the historical mask also contains bit64.
        if(id==2531) { if(role->GetClass()!=clsMage)continue; }
        else if(id==3002) { if(role->GetClass()!=clsTaoist)continue; }
        else if(mask&128) { if(role->GetClass()!=clsSorcerer)continue; }
        else if(!(mask&GetClassSpellMask(role->GetClass())))continue;
        int required=base->GetAttr(satRequireLevel);
        if(required<=0) {
            auto progress=CDataManager<SPELL_PROGRESS_DATA>::GetInstance().GetData(MakeSpellProgressKey(id,0));
            if(progress)required=progress->m_nRequireLevel;
        }
        if(role->GetLevel()<required)continue;
        auto set=role->GetSpellBook().GetSpellSet(id);
        if(!set) {
            if(role->LearnSpell(id,0,TRUE)!=errSuccess)continue;
        }
    }
    // Acquisition and rank progression differ: an already learned book skill
    // must progress too, even when it is hidden from the unlearned list.
    std::vector<int> learned;
    auto& book=role->GetSpellBook();
    book.BeginSpellSet();
    while(auto set=book.NextSpellSet())learned.push_back(set->GetID());
    for(int id:learned)UpgradeLearned(role,id);
}
}}
