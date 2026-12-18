"""Extract current production upgrade transactions into owned in-memory fixtures."""
from pathlib import Path
import ast,re,hashlib,json
R=Path(__file__).resolve().parents[2];C=Path('D:/1.05/compat-audit-20261206/weapon-five');C.mkdir(parents=True,exist_ok=True)
old=ast.parse((Path(__file__).parent/'run_native_tests.py').read_text('utf-8'))
env={}
for node in old.body:
    if isinstance(node,ast.Assign) and isinstance(node.targets[0],ast.Name) and node.targets[0].id in ('pre','test') and isinstance(node.value,ast.Constant):
        env[node.targets[0].id]=node.value.value
pre=env['pre'];s=(R/'NewServer/src/gameworld/item/item_bag.cpp').read_text('utf-8')
body=s[s.index('INT32 CItemBag::WeaponLevelUpPutIn()'):s.index('// Decompose',s.index('INT32 CItemBag::WeaponLevelUpPutIn()'))]
errors=sorted(set(re.findall(r'\berr\w+',body))-{'errSuccess'})
pre+='\nenum {errSuccess=1,'+','.join(errors)+'};\n'
# Recover the second scaffold string, without executing the old test generator.
for node in old.body:
    if isinstance(node,ast.AugAssign) and isinstance(node.target,ast.Name) and node.target.id=='pre' and isinstance(node.value,ast.Constant):pre+=node.value.value
pre=pre.replace('#include "ws_weapon_upgrade_policy.h"','#include "ws_weapon_upgrade_policy.h"\n#include "ws_weapon_upgrade_points.h"\n#include "ws_weapon_upgrade_rates.h"\nusing BOOL=bool;\n#define WRN(...) ((void)0)\n#define MAX_RANDOM_ATTR_COUNT 4')
pre=pre.replace('struct ItemInfo {int','struct ItemInfo {int m_nTemplateID=99900030;int m_wRandomAttrID[4]{};int')
pre=pre.replace('int m_nFixAttr[20]{};','int m_nFixAttr[20]{};')
pre=pre.replace('int GetClass(){return 0;}','int cls=0;int GetClass(){return cls;}')
pre=pre.replace('template<class...T>void ErrorCodeNotify(T...){}','template<class...T>void ErrorCodeNotify(T...){}template<class...T>void Say(T...){}')
pre=pre.replace('struct CRole;','enum {cmi_A=1,catPhyAtk=6,catMaxPhyAtk=7,cltNormal=0};\nstruct ATTRIBUTE_DATA{int m_nKey=1,m_nParam[3]{};};\ntemplate<class T>struct CDataManager{static CDataManager& GetInstance(){static CDataManager v;return v;}T* GetData(int){return nullptr;}};\nstruct CRole;')
pre=pre.replace('int WeaponLevelUpTakeOutImmediately();','int WeaponLevelUpTakeOutImmediately();int WeaponLevelUpTakeOutProtected();int WeaponLevelUpTakeOutMode(BOOL);')
# Exercise the real configured success-rate parser and point count selection.
a=s.index('bool WsWeaponUpgradeSucceeds(');b=s.index('\n}',a)+2
pre+=s[a:b]+'\n'
fixture=env['test'].split('int main(){')[0]
test=r'''
int main(){
 for(int cls=0;cls<7;++cls)for(int kind=1;kind<=5;++kind)for(int mode=0;mode<3;++mode){
  Fixture f;f.b.role.cls=cls;f.b.gold=5000000;
  for(int& v:f.jewel.m_nFixAttr)v=0;
  const int idx=kind<=3?(kind-1)*2:kind==4?16:18;f.jewel.m_nFixAttr[idx+1]=10;
  Random({0});Check(f.Put()==errSuccess,"all classes submit");
  Check(cqyh::weapon_points::Kind(f.b.m_nWeaponPhy)==kind,"wrong material winner");
  CGameWorld::GetInstance().now+=7200;Random({0,0,1,1});
  int result=mode==0?f.b.WeaponLevelUpTakeOut():mode==1?f.b.WeaponLevelUpTakeOutImmediately():f.b.WeaponLevelUpTakeOutProtected();
  Check(result==errSuccess&&f.w.m_iteminfo.m_byIdentified==2,"retrieve must await trial");
  Check(f.w.m_iteminfo.m_byLevelupTypeHidden==kind,"custom chance altered attribute");
  f.b.m_cons[1].erase(static_cast<UINT8>(f.w.m_iteminfo.m_byItemSlot));f.b.m_cons[0][0]=&f.w;
  f.b.OnPhyAttack();auto points=cqyh::weapon_points::Get(f.w.m_iteminfo);
  for(int i=0;i<5;++i)Check(points[i]==(i==kind-1?1:0),"trial wrong attribute");
  f.b.OnPhyAttack();Check(cqyh::weapon_points::Total(f.w.m_iteminfo)==1,"double trial");
 }
 // Three moderate magic items outweigh a single higher physical item.
 {Fixture f;EQUIP_DATA extra=f.jewel;Item second{&extra},third{&extra};
  f.jewel.m_nFixAttr[0]=10;extra.m_nFixAttr[0]=0;extra.m_nFixAttr[3]=6;
  f.b.m_cons[1][20]=&second;f.b.m_cons[1][21]=&third;f.js[1]=20;f.js[2]=21;
  Check(f.Put()==errSuccess&&cqyh::weapon_points::Kind(f.b.m_nWeaponPhy)==2,"must use sum, not strongest item");}
 for(int id:{99900030,99900061,99900074,99900204})for(int p=0;p<=7;++p){
  ItemInfo v;v.m_nTemplateID=id;v.m_byLevelupPhyPoint=p;
  Check(cqyh::weapon_points::Total(v)==p,"legacy totals");auto before=cqyh::weapon_points::Get(v);
  if(p<7){Check(cqyh::weapon_points::Increment(v,2),"mixed legacy conversion");auto after=cqyh::weapon_points::Get(v);++before[1];Check(after==before,"legacy attribute moved");}
 }
 for(int ties=1;ties<=5;++ties){int counts[5]{};std::array<long long,5> t{};for(int i=0;i<ties;++i)t[i]=10;
  for(unsigned roll=0;roll<60;++roll)++counts[cqyh::weapon_upgrade::Attribute(t,roll)-1];
  for(int i=0;i<5;++i)Check(counts[i]==(i<ties?60/ties:0),"tie bias");}
 // With the actual configured chance lowered, all five selected attributes
 // use the same ordinary-failure/protected-trial behavior and exact fee.
 {FILE* out=fopen("commonconfig/setting/ws_weapon_upgrade_rates.txt","wb");
  fputs("enabled=1\nstep1=10\nstep2=10\nstep3=10\nstep4=10\nstep5=10\nstep6=10\nstep7=10\n",out);fclose(out);}
 for(int kind=1;kind<=5;++kind)for(int mode=0;mode<3;++mode){
  Fixture f;f.b.gold=5000000;for(int& v:f.jewel.m_nFixAttr)v=0;
  int index=kind<=3?(kind-1)*2:kind==4?16:18;f.jewel.m_nFixAttr[index]=10;
  Check(f.Put()==errSuccess,"failure submit");CGameWorld::GetInstance().now+=7200;Random({99});
  int result=mode==0?f.b.WeaponLevelUpTakeOut():mode==1?f.b.WeaponLevelUpTakeOutImmediately():f.b.WeaponLevelUpTakeOutProtected();
  Check(result==errSuccess,"failure retrieves pending weapon");
  Check(f.b.gold==4990000-(mode==0?0:mode==1?100000:3000000),"exact retrieval fee");
  f.b.m_cons[1].erase(static_cast<UINT8>(f.w.m_iteminfo.m_byItemSlot));f.b.m_cons[0][0]=&f.w;
  f.b.OnPhyAttack();Check((f.b.GetItem(0,0)==&f.w)==(mode==2),"failure protection or break incorrect");
  if(mode==2)Check(cqyh::weapon_points::Total(f.w.m_iteminfo)==0&&f.w.m_iteminfo.m_byIdentified==1,"protected failure changed attributes");
 }
 // All legal distributions survive a raw native-byte copy and preserve cap.
 for(int p=0;p<=7;++p)for(int m=0;m<=7-p;++m)for(int t=0;t<=7-p-m;++t)for(int st=0;st<=7-p-m-t;++st)for(int ar=0;ar<=7-p-m-t-st;++ar){
  ItemInfo v; cqyh::weapon_points::Points a{p,m,t,st,ar};Check(cqyh::weapon_points::Set(v,a),"encode");
  ItemInfo copy=v;Check(cqyh::weapon_points::Get(copy)==a,"decode");
  if(cqyh::weapon_points::Total(a)==7)Check(!cqyh::weapon_points::Increment(copy,1),"cap");
 }
 std::cout<<checks<<" production workflow and compatibility checks passed\n";
}
'''
(C/'workflow.cpp').write_text(pre+body+fixture+test,encoding='utf-8')
(C/'workflow-source.json').write_text(json.dumps({'source_sha256':hashlib.sha256((R/'NewServer/src/gameworld/item/item_bag.cpp').read_bytes()).hexdigest(),'scope':'actual production submit/retrieve/protected retrieve/trial; owned in-memory fixture, not WS'},indent=2))
(C/'commonconfig/setting').mkdir(parents=True,exist_ok=True)
(C/'commonconfig/setting/ws_weapon_upgrade_rates.txt').write_text('enabled=1\n'+''.join(f'step{i}=100\n' for i in range(1,8)))
(C/'workflow.cmd').write_text('@echo off\ncall "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" -vcvars_ver=14.43 >nul\ncd /d "'+str(C)+'"\ncl /nologo /utf-8 /std:c++20 /EHsc /I"'+str(R/'NewServer/inc/gameworld')+'" /I"'+str(R/'Common/define')+'" workflow.cpp /Fe:workflow.exe\nif errorlevel 1 exit /b 1\nworkflow.exe\nexit /b %errorlevel%\n')
print('production workflow test prepared')
