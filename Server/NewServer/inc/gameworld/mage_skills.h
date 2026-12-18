#pragma once
class CBullet;
class CCharacter;
class CSpellInstance;
class CSceneObject;
class CMissile;
namespace cqyh { namespace mage {

class FieldSpellScope {
    CSpellInstance* m_spell=nullptr;
public:
    FieldSpellScope()=default;
    FieldSpellScope(const FieldSpellScope&)=delete;
    FieldSpellScope& operator=(const FieldSpellScope&)=delete;
    ~FieldSpellScope();
    void Bind(CSpellInstance*,CSceneObject*);
};
void CaptureField(CMissile*,CSpellInstance*);
void ResetField(CMissile*);
void CaptureBullet(CBullet*,CSpellInstance*);
void CaptureBullet(CBullet*,CMissile*);
void ResetBullet(CBullet*);

void ResetSpell(CSpellInstance* spell);
void Prepare(CCharacter* owner, CSpellInstance* spell);
void Committed(CCharacter* owner, CSpellInstance* spell);
int OnCast(CCharacter* owner, int family, int phase=0);
// Meteor reference has a strong first impact and two one-third followups.
// Preserve authored native first-impact coefficient; never mutate templates.
void BeforeDamage(CBullet* bullet);
void Resolved(CBullet* bullet);
}}
