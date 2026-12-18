#pragma once
class CRole;
class CCharacter;
class CBullet;
class CAuraInstance;
namespace cqyh::appearance {
int BodyOverride(CRole*);
void EquipmentVisualChanged(CRole*, unsigned, unsigned);
int HeadOverride(CRole*);
bool CoutureOption(CRole*,int);
bool UseCouture(CRole*,int,unsigned char,unsigned char,long long,int&,bool&);
// Caller passes the current original request starting with its ushort opcode.
int Handle(CRole* role,const unsigned char* request,unsigned size);
// Call after normal role variables are loaded and on each role tick; applies
// activation/expiry and native modifier nodes without changing role ABI.
void Refresh(CRole* role);
void LegendChanged(CRole* role);
void Forget(CRole* role);
void QueueSceneLook(CRole* role);
void CancelSceneLook(CRole* role);
void Sync(CRole* role);
void SyncWing(CRole* role);
// The same rollout policy used by SyncWing; ownership/level remain separate.
bool WingFeatureEnabled();
void SyncWingTo(CRole* subject,CRole* viewer);
void SyncTo(CRole* subject,CRole* viewer);
void BroadcastToScene(CRole* role);
int Power(CRole* role);
int HolyMaximum(CRole* role);
// Shipping actor attributes. Read cached combat bonuses only, never apply a second modifier.
int PanelBonus(CRole* role,int wire);
// Call CanCast from validated spell preparation; Cast only at the native
// committed OnCast point, after the normal resources/cooldown checks.
bool CanCast(CRole* role,int spellId);
void Cast(CRole* role,int spellId);
void Outgoing(CBullet* bullet);
void Incoming(CBullet* bullet);
int AbsorbDamage(CCharacter* target,int damage);
void AppliedDamage(CBullet* bullet,int actualDamage);
void AuraTimeup(CAuraInstance* aura,CCharacter* owner);
int MagicHit(CCharacter* role);
// Scalar additions used by the native DOT/control consumers. Kind:0 burn,
// 1 bleed resistance,2 bind strength,3 slow strength.
int StatusBonus(CCharacter* role,int kind);
// Native UseItem hook: only recognized couture activation items are handled.
bool ActivateItem(CRole* role,int item,int& result);
}
