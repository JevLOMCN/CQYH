"""Build independent next-module copies; never replace frozen source/patch."""
from pathlib import Path
import hashlib,json,difflib
HERE=Path(__file__).resolve().parent

HELPERS=r'''
bool OrdinaryElementRoute(int rune,int element)
{
    // Reference all-rune routers retain ordinary effects on the other two elements.
    // The selected element's special effect is still pending; never fake it as base.
    if(rune<0 || rune>3 || element<0 || element>2)return false;
    const int special[]={-1,0,2,1};
    return element!=special[rune];
}
std::map<CSpellInstance*,ElementRate>& ScopedSpellRates()
{ static auto* rates=new std::map<CSpellInstance*,ElementRate>;return *rates; }
std::map<CMissile*,ElementRate>& FieldRates()
{ static auto* rates=new std::map<CMissile*,ElementRate>;return *rates; }
std::map<CBullet*,ElementRate>& BulletRates()
{ static auto* rates=new std::map<CBullet*,ElementRate>;return *rates; }
const ElementRate* ResolveSpellRate(CSpellInstance* spell)
{
    if(!spell)return nullptr;
    auto scoped=ScopedSpellRates().find(spell);
    if(scoped!=ScopedSpellRates().end())return &scoped->second;
    auto root=ElementRates().find({spell->GetFromObjID(),spell->GetSpellSerial()});
    if(root==ElementRates().end() || CGameWorld::GetInstance().GetGameFrame()-root->second.frame>=CONVERT_TIME(20000))return nullptr;
    return &root->second;
}
'''

METHODS=r'''
FieldSpellScope::~FieldSpellScope()
{
    if(m_spell)ScopedSpellRates().erase(m_spell);
}
void FieldSpellScope::Bind(CSpellInstance* spell,CSceneObject* source)
{
    if(m_spell)ScopedSpellRates().erase(m_spell);
    m_spell=nullptr;
    if(!spell || !source)return;
    if(source->GetObjType()==otMissile)
    {
        auto field=FieldRates().find(static_cast<CMissile*>(source));
        if(field==FieldRates().end())return;
        ScopedSpellRates()[spell]=field->second;m_spell=spell;
    }
    else if(source->GetObjType()==otRole || source->GetObjType()==otNpc)
    {
        CSpellInstance* parent=static_cast<CCharacter*>(source)->GetPendingSpell();
        auto scoped=ScopedSpellRates().find(parent);
        if(scoped==ScopedSpellRates().end())return;
        ScopedSpellRates()[spell]=scoped->second;m_spell=spell;
    }
}
void CaptureField(CMissile* field,CSpellInstance* spell)
{
    if(!field)return;
    FieldRates().erase(field);
    if(!spell || (ElementRoot(spell->GetID())<0 && ElementBullet(spell->GetID())<0))return;
    if(const ElementRate* rate=ResolveSpellRate(spell))FieldRates()[field]=*rate;
}
void ResetField(CMissile* field){FieldRates().erase(field);}
void CaptureBullet(CBullet* bullet,CSpellInstance* spell)
{
    if(!bullet || ElementBullet(bullet->GetSpellID())<0)return;
    if(const ElementRate* rate=ResolveSpellRate(spell))
        if(rate->element==ElementBullet(bullet->GetSpellID()))BulletRates()[bullet]=*rate;
}
void CaptureBullet(CBullet* bullet,CMissile* field)
{
    if(!bullet || ElementBullet(bullet->GetSpellID())<0)return;
    auto found=FieldRates().find(field);
    if(found!=FieldRates().end() && found->second.element==ElementBullet(bullet->GetSpellID()))
        BulletRates()[bullet]=found->second;
}
void ResetBullet(CBullet* bullet){BulletRates().erase(bullet);}
'''

DECLARATIONS=r'''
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
'''

def main():
    source=HERE/'next-version';out=HERE/'lifecycle-version';out.mkdir(exist_ok=True)
    cpp=(source/'mage_skills.cpp').read_text(encoding='utf8')
    header=(source/'mage_skills.h').read_text(encoding='utf8')
    assert cpp.count('int ElementRoot(int id)')==1
    revised=cpp.replace('int ElementRoot(int id)',HELPERS+'\nint ElementRoot(int id)')
    assert revised.count('void Committed(')==1
    revised=revised.replace('void Committed(',METHODS+'\nvoid Committed(')
    old='''    auto it=ElementRates().find({bullet->GetCasterID(),bullet->GetSpellSerial()});
    if(it!=ElementRates().end() && !bullet->IsFromMissile() && ElementBullet(bullet->GetSpellID())==it->second.element
       && CGameWorld::GetInstance().GetGameFrame()-it->second.frame<CONVERT_TIME(20000))'''
    assert revised.count(old)==1
    revised=revised.replace(old,'''    auto it=BulletRates().find(bullet);
    if(it!=BulletRates().end() && ElementBullet(bullet->GetSpellID())==it->second.element)''')
    old='case 25311:case 25312:case 25340:case 2539:'
    assert revised.count(old)==1
    revised=revised.replace(old,'case 2534:case 25311:case 25312:case 25340:case 2539:')
    old='''    // Rune effects need separate verified periodic/control contracts. Restore
    // only the ordinary entry instead of silently treating every rune as base.
    if(!passive || passive->GetRuneSlot()!=0)return;'''
    assert revised.count(old)==1
    revised=revised.replace(old,'''    if(!passive || passive->GetRuneSlot()<0 || passive->GetRuneSlot()>3)return;
    const bool ordinary=OrdinaryElementRoute(passive->GetRuneSlot(),element);''')
    old='''    ExtraParam params={};
    if(count>=3)'''
    assert revised.count(old)==1
    revised=revised.replace(old,'''    // Switching to an unresolved special route still clears ordinary counters.
    // Otherwise returning to the previous element could consume a stale third layer.
    if(!ordinary)return;
    ExtraParam params={};
    if(count>=3)''')
    header=header.replace('class CSpellInstance;','class CSpellInstance;\nclass CSceneObject;\nclass CMissile;')
    header=header.replace('namespace cqyh { namespace mage {','namespace cqyh { namespace mage {\n'+DECLARATIONS)
    (out/'mage_skills.cpp').write_text(revised,encoding='utf8')
    (out/'mage_skills.h').write_text(header,encoding='utf8')
    (out/'lifecycle.diff').write_text(''.join(difflib.unified_diff(cpp.splitlines(True),revised.splitlines(True),fromfile='next-version/mage_skills.cpp',tofile='lifecycle-version/mage_skills.cpp')),encoding='utf8')
    report=dict(installed=False,requires_freeze_release=True,requires_additional_public_hooks=True,
                prior=json.loads((source/'manifest.json').read_text(encoding='utf8')),
                source_sha256=hashlib.sha256((out/'mage_skills.cpp').read_bytes()).hexdigest(),
                header_sha256=hashlib.sha256((out/'mage_skills.h').read_bytes()).hexdigest(),
                scope='2558 base field snapshot propagation. Missile owns cast bonus; stack InstantSpell RAII scope carries it to child bullets; bullets snapshot and clear on Init/UnInit; fields clear on UnInit. Actual native fire-wall4845->Char232field25340->Missile7883/function2 emitsroot2534damage, so2534explicitlymapsfire alongsideC#25340. Native spell/packet/aura ABI unchanged. Actual lifetime owns snapshot, not caster newer serial or arbitrary20s field cutoff.',
                ws_verified=False,gui_verified=False)
    (out/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(out)

if __name__=='__main__':main()
