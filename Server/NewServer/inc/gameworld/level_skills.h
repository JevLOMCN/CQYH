#pragma once
class CRole;
namespace cqyh { namespace level_skills {
int StarterSpell(int roleClass);
bool AutoLearnEnabled();
int AdvancedSpell(int starter);
void ReplaceLowerTier(CRole* role, int advanced);
void UpgradeLearned(CRole* role,int id);
void Sync(CRole* role);
}}
