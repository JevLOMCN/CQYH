"""Execute actual lifecycle-map methods against isolated interface fixtures.

Checks bookkeeping, not GS targeting/damage/WS or integration callbacks.
"""
from pathlib import Path
import hashlib,json,sys
from prepare_passive_lifecycle import HELPERS,METHODS,DECLARATIONS
HERE=Path(__file__).resolve().parent

def function(text,name):
    start=text.index('int '+name+'(');opening=text.index('{',start);depth=1;end=opening+1
    while depth:
        if text[end]=='{':depth+=1
        elif text[end]=='}':depth-=1
        end+=1
    return text[start:end]

def main():
    path=HERE/(sys.argv[1] if len(sys.argv)>1 else 'lifecycle-version')/'mage_skills.cpp';source=path.read_text(encoding='utf8')
    prefix=source[source.index('struct ElementRate'):source.index('bool OrdinaryElementRoute(')]
    fixture=r'''
#include <map>
#include <cstdio>
#include <algorithm>
using INT32=int;using UINT32=unsigned;using INT64=long long;
#define CONVERT_TIME(x) ((x)*16/1000)
enum {otRole=0,otNpc=1,otMissile=2};
struct CSceneObject {int type;explicit CSceneObject(int t):type(t){}int GetObjType(){return type;}};
struct CSpellInstance {UINT32 from;int serial,id;UINT32 GetFromObjID(){return from;}int GetSpellSerial(){return serial;}int GetID(){return id;}};
struct CCharacter:CSceneObject {CSpellInstance* pending=nullptr;CCharacter():CSceneObject(otRole){}CSpellInstance* GetPendingSpell(){return pending;}};
struct CMissile:CSceneObject {CMissile():CSceneObject(otMissile){}};
struct CBullet {int id;int GetSpellID(){return id;}};
struct CGameWorld {UINT32 frame=0;static CGameWorld& GetInstance(){static CGameWorld world;return world;}UINT32 GetGameFrame(){return frame;}};
'''
    checks=r'''
int main()
{
    int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line%d\n",__LINE__);return 1;}}while(0)
    CGameWorld::GetInstance().frame=100;
    CSpellInstance root1{1,10,2534},root2{2,10,2537},newRoot{1,11,2534};
    CSpellInstance child{700,11,25340},nested{1,11,25341},iceChild{701,10,2537};
    CCharacter owner;CMissile fire,ice;
    CBullet first{25340},second{25341},third{2537},wrong{2533},late{25340},reused{25310},directWall{2534};
    ElementRates()[{1,10}]={0,14000,100};ElementRates()[{2,10}]={1,17000,100};
    CaptureField(&fire,&root1);CaptureField(&ice,&root2);
    CHECK(FieldRates().at(&fire).rate==14000);CHECK(FieldRates().at(&ice).rate==17000);
    CaptureBullet(&directWall,&fire);CHECK(BulletRates().at(&directWall).rate==14000);
    ElementRates()[{1,11}]={0,20000,100};
    {
        FieldSpellScope scope;scope.Bind(&child,&fire);
        CHECK(ScopedSpellRates().at(&child).rate==14000);
        CaptureBullet(&first,&child);CHECK(BulletRates().at(&first).rate==14000);
        owner.pending=&child;
        {
            FieldSpellScope nestedScope;nestedScope.Bind(&nested,&owner);
            CaptureBullet(&second,&nested);CHECK(BulletRates().at(&second).rate==14000);
        }
        CHECK(ScopedSpellRates().find(&nested)==ScopedSpellRates().end());
        scope.Bind(&child,&ice);CaptureBullet(&third,&ice);
        CHECK(ScopedSpellRates().at(&child).element==1);CHECK(BulletRates().at(&third).rate==17000);
        CaptureBullet(&wrong,&fire);CHECK(BulletRates().find(&wrong)==BulletRates().end());
    }
    CHECK(ScopedSpellRates().empty());CHECK(BulletRates().at(&first).rate==14000);
    CGameWorld::GetInstance().frame=1000;
    CHECK(ResolveSpellRate(&root1)==nullptr);
    {
        FieldSpellScope scope;scope.Bind(&child,&fire);CaptureBullet(&late,&child);
        CHECK(BulletRates().at(&late).rate==14000);
    }
    ResetField(&fire);CHECK(FieldRates().find(&fire)==FieldRates().end());
    {
        FieldSpellScope scope;scope.Bind(&child,&fire);CHECK(ScopedSpellRates().empty());
    }
    ElementRates()[{1,11}]={0,20000,1000};CaptureField(&fire,&newRoot);
    CHECK(FieldRates().at(&fire).rate==20000);CHECK(BulletRates().at(&first).rate==14000);
    CaptureBullet(&reused,&newRoot);CHECK(BulletRates().at(&reused).rate==20000);
    ResetBullet(&reused);CHECK(BulletRates().find(&reused)==BulletRates().end());
    ResetField(&fire);ResetField(&ice);
    for(CBullet* b:{&first,&second,&third,&wrong,&late,&reused,&directWall})ResetBullet(b);
    CHECK(FieldRates().empty());CHECK(ScopedSpellRates().empty());CHECK(BulletRates().empty());
    std::printf("{\"success\":true,\"lifecycle_checks\":%d,\"kind\":\"isolated actual map methods\",\"ws_verified\":false}\n",checks);
    return 0;
}
'''
    if 'int rune=0,rank=0;' in source:
        checks=checks.replace('={0,14000,100};','={0,14000,100,1,3};')
        checks=checks.replace('CHECK(BulletRates().at(&late).rate==14000);',
            'CHECK(BulletRates().at(&late).rate==14000);CHECK(BulletRates().at(&late).rune==1);CHECK(BulletRates().at(&late).rank==3);')
    cpp=fixture+DECLARATIONS+prefix+HELPERS+function(source,'ElementRoot')+'\n'+function(source,'ElementBullet')+'\n'+METHODS+checks
    out=HERE/'native-tests';out.mkdir(exist_ok=True)
    (out/'passive_lifecycle.cpp').write_text(cpp,encoding='utf8')
    (out/'lifecycle-inputs.json').write_text(json.dumps(dict(module_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
             actual_methods_extracted=True,kind='Isolated interface fixture; not WS'),indent=2),encoding='utf8')
    print(out/'passive_lifecycle.cpp')

if __name__=='__main__':main()
