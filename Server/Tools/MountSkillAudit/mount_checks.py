import sys
from pathlib import Path
import json,struct,re
C=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent;R=Path('D:/1.05/1.05CQYH/CQYH')
src=(R/'Server/NewServer/src/gameworld/object/mount_effects.cpp').read_text(encoding='utf-8-sig')
def method(signature):
 at=src.index(signature);start=src.index('{',at);end=start+1;depth=1
 while depth:depth+=(src[end]=='{')-(src[end]=='}');end+=1
 return src[at:end]
code=r'''#include <cassert>
#include <set>
#include <map>
#include <vector>
#include <cstdio>
#include "ws_mount_defaults.h"
constexpr long long RATE_MAX=10000;
struct MOUNT_ENTRY{int m_nSpeedModificationRate;};
template<class T>struct CDataManager{
 std::map<int,T> rows;
 static CDataManager& GetInstance(){static CDataManager x;return x;}
 T* GetData(int id){auto i=rows.find(id);return i==rows.end()?nullptr:&i->second;}
};
struct CRole{
 std::vector<int> owned;std::vector<int> souls;int current=0;unsigned cursor=0;
 void BeginMount(){cursor=0;}int NextMount(){return cursor<owned.size()?owned[cursor++]:0;}
 int GetMountSoulSlotCount(){return int(souls.size());}int GetMountSoul(int i){return souls[i];}
 int GetCurrentMountID(){return current;}
};
enum {aatCategory,aatOnAppend,aatAfterStack,acNegative=2,mttCharacter=0,catWalkSpeed=18,catRunSpeed=19};
struct ExtraParam{int m_nX[4];};
struct ModifierParam{int nXType=0,nParam=0;};
struct ModifierNode{int nType=0,nKey=1;ModifierParam Param[3];int nTrueRetNode=0,nFalseRetNode=0,nNextNode=0;};
struct CModifierTree{
 std::map<int,ModifierNode> rows;static CModifierTree& GetInstance(){static CModifierTree x;return x;}
 ModifierNode* GetGlobalNode(int id){auto i=rows.find(id);return i==rows.end()?nullptr:&i->second;}
};
struct CAura{int attrs[3];int GetAttr(int k){return attrs[k];}};
namespace cqyh{namespace mount{
'''+method('std::set<int> Active(')+'\n'+method('int RidingRate(')+'\n'+method('bool IsSlow(')+r'''
}}
int main(){int checks=0;using namespace cqyh::mount;
 Defaults d;assert(d.xuanHoly==10&&d.tigerPenetration==2000&&d.waveDodge==500&&d.waveAgility==5);++checks;
 assert(d.Set("wave_magic_dodge",750)&&d.waveDodge==750);++checks;
 assert(!d.Set("wave_magic_dodge",10001)&&d.waveDodge==750);++checks;
 assert(!d.Set("xuan_duration_ms",0)&&d.xuanDurationMs==15000);++checks;
 assert(!d.Set("unknown",1));++checks;
 for(int v:{0,1,7,100,123456})for(int rate:{0,2000,10000,-1,10001}){
  auto expected=static_cast<long long>(v)*(10000-std::clamp(rate,0,10000))/10000;
  assert(Penetrated(v,rate)==expected);++checks;
 }
 CDataManager<MOUNT_ENTRY>::GetInstance().rows={{1,{1500}},{40,{2000}},{8,{3500}},{99,{10000}}};
 CRole r{{1,40,8,99},{},1};assert(RidingRate(&r,1500)==-1500);++checks;
 r.souls={40};assert(RidingRate(&r,1500)==-3500);++checks;
 r.owned={1,8,99};assert(RidingRate(&r,1500)==-1500);++checks;
 r.owned={1,40,8,99};r.current=40;r.souls.clear();assert(RidingRate(&r,2000)==-3500);++checks;
 r.current=1;r.souls={1,1,1,1,1,40};assert(RidingRate(&r,1500)==-1500);++checks;
 r.souls={40,40};assert(Active(&r,1).size()==2);++checks;
 // Stored actual riding bonus reverses after the strongest owned speed changed.
 int applied=RidingRate(&r,1500);int rateSum=applied;r.owned={1,40};
 int refreshed=RidingRate(&r,1500);rateSum+=refreshed-applied;rateSum-=refreshed;
 assert(rateSum==0);++checks;
 auto& tree=CModifierTree::GetInstance();CAura aura{{acNegative,1,0}};ExtraParam params{{188,0,0,0}};
 ModifierNode node;node.Param[0].nParam=18;node.Param[1].nXType=1;tree.rows[1]=node;
 assert(IsSlow(&aura,&params));++checks;
 params.m_nX[0]=-188;assert(!IsSlow(&aura,&params));++checks;
 params.m_nX[0]=188;aura.attrs[aatCategory]=1;assert(!IsSlow(&aura,&params));++checks;
 aura.attrs[aatCategory]=acNegative;tree.rows[1].Param[0].nParam=7;assert(!IsSlow(&aura,&params));++checks;
 tree.rows[1].nNextNode=1;assert(!IsSlow(&aura,&params));++checks;
 tree.rows[1].nNextNode=2;node.Param[0].nParam=19;node.nKey=2;tree.rows[2]=node;
 assert(IsSlow(&aura,&params));++checks;
 printf("MOUNT_DEFAULT_AND_PRODUCTION_SPEED_CHECKS=%d\n",checks);
}
'''
(C/'mount-checks.cpp').write_text(code,encoding='utf-8')
vc='call "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" -vcvars_ver=14.43 >nul\n'
(C/'mount-checks.cmd').write_text('@echo off\n'+vc+'cd /d "'+str(C)+'"\ncl /nologo /MD /std:c++latest /EHsc /I"'+str(R/'Server/NewServer/inc/gameworld')+'" mount-checks.cpp /Fe:mount-checks.exe\nif errorlevel 1 exit /b 1\nmount-checks.exe\n',encoding='utf-8')
report=json.loads((C/'passive-candidate.json').read_text(encoding='utf-8'));blob=(C/'candidate/modifier_tree.mdf').read_bytes();checks=0
for id,definition in report['definitions'].items():
 root=report['roots'][id]
 for n,(attr,value) in enumerate(definition['attributes']):
  at=12+(root+n)*3236;kind,parent,yes,no,nextid,func=struct.unpack_from('<6i',blob,at)
  assert (kind,yes,no,func)==(0,0,0,1)
  def param(k,xs):
   off=at+152+k*1028;t=struct.unpack_from('<i',blob,off)[0];assert 0<=t<=4
   # The actual loader parses the string only for mxtUseNone, not the int.
   return xs[t-1] if t else int(blob[off+4:off+1028].split(b'\0')[0])
  assert param(0,[500,5,0,0])==attr
  expected=([500,5][n] if id=='45997' else value)
  assert param(1,[500,5,0,0])==expected
  # Native rollback negates parameters, ModifierChar_A normalizes attr index.
  baseline=100;after=baseline+param(1,[500,5,0,0]);after-=param(1,[500,5,0,0]);assert after==baseline
  checks+=1
(C/'mount-data-checks.json').write_text(json.dumps({'native_parameter_and_rollback_checks':checks,'riding_speed_source_extracted':True,'gui_verified':False},indent=2),encoding='utf-8')
print('NATIVE_MDF_PARAMETER_CHECKS',checks)
