from pathlib import Path
import re,json,hashlib
r=Path(r'D:\1.05\1.05CQYH\CQYH');a=Path(__file__).parent
tree=r/'Server/NewServer/src/gameworld/attribute/modifier_tree.cpp';code=tree.read_text('utf8');h=(r/'Server/NewServer/inc/gameworld/modifier_tree.h').read_text('utf8');mods=(r/'Server/NewServer/src/gameworld/attribute/char_modifier.cpp').read_text('utf8')
def method(name):
 start=code.index('BOOL CModifierTree::'+name+'(');open=code.index('{',start);depth=1;i=open+1
 while depth:
  if code[i]=='{':depth+=1
  elif code[i]=='}':depth-=1
  i+=1
 return code[start:i]
body=re.search(r'ModifierFunc g_CharModifier\[cmiCount\]\s*=\s*\{(.*?)\n\};',mods,re.S).group(1);entries=re.findall(r'\{\s*(\w+)\s*,\s*(TRUE|FALSE)\s*\}',body)
assert entries[2]==('ModifierChar_B','TRUE')and entries[71]==('ModifierChar_071','TRUE')and entries[84]==('ModifierChar_084','TRUE')
types=h[h.index('struct ModifierParam'):h.index('class CModifierTree')]
source='''#include <Windows.h>
#include "std_type.h"
#include "modifier_file_def.h"
#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <climits>
#include <cstdlib>
#include <cstring>
#define LOG_PROCESS_ERROR(x) do{if(!(x))goto Exit0;}while(0)
#define WRN(...) do{}while(0)
struct ModifierFunc{bool exists;BOOL Rollback;};
'''+types+'\nModifierFunc funcs[]={'+','.join('{'+('true'if f!='NULL'else'false')+','+roll+'}'for f,roll in entries)+'''};
ModifierFunc* GetModifierFunction(int type,int key){return type==mttCharacter&&key>0&&key<int(std::size(funcs))&&funcs[key].exists?&funcs[key]:nullptr;}
class CModifierTree{public:ModifierNode* m_pData{};int m_nGlobalNodeCount{},m_nDepth{};std::string* m_pstrNameList{};
BOOL _CheckNode(INT32,INT32,INT32);BOOL _CheckConditionNode(INT32,INT32,INT32);};
'''+method('_CheckNode')+'\n'+method('_CheckConditionNode')+'''
int main(int argc,char**argv){if(argc!=3)return 2;std::ifstream f(argv[1],std::ios::binary);MODIFIER_FILE_HEADER hd{};f.read((char*)&hd,sizeof hd);if(hd.dwTag!=MODIFIER_FILE_TAG||hd.dwVersion!=MODIFIER_FILE_VERSION)return 3;int first=std::atoi(argv[2]);std::vector<MODIFIER_FILE_NODE_NEW> disk(hd.nBlockCount);f.read((char*)disk.data(),disk.size()*sizeof disk[0]);if(!f||f.peek()!=EOF)return 4;std::vector<ModifierNode> data(hd.nBlockCount);std::vector<std::string> names(hd.nBlockCount);
for(int i=first;i<hd.nBlockCount;++i){auto& x=disk[i];auto& n=data[i];n.nType=x.nType;n.nParentNode=x.nParentNode;n.nTrueRetNode=x.nTrueRetNode;n.nFalseRetNode=x.nFalseRetNode;n.nNextNode=x.nNextNode;n.nKey=x.nKey;names[i]=x.szObjName;
if(!memchr(x.szObjName,0,sizeof x.szObjName)||x.nType!=mttCharacter||!GetModifierFunction(x.nType,x.nKey))return 5;
for(int link:{x.nParentNode,x.nTrueRetNode,x.nFalseRetNode,x.nNextNode})if(link<0||link>=hd.nBlockCount||(link!=0&&link<first))return 6;
for(int j=0;j<MODIFIER_PARAM_COUNT;++j){auto& p=x.Param[j];if(p.nXType<mxtUseNone||p.nXType>=mxtTotal)return 7;n.Param[j].nXType=p.nXType;if(!memchr(p.szParam,0,sizeof p.szParam))return 8;
if(p.nXType==mxtUseNone&&*p.szParam){char* end=nullptr;auto v=std::strtoll(p.szParam,&end,10);if(!end||*end||v<INT_MIN||v>INT_MAX)return 9;n.Param[j].nParam=int(v);}}
}
CModifierTree t;t.m_pData=data.data();t.m_nGlobalNodeCount=hd.nBlockCount;t.m_pstrNameList=names.data();for(int i=first;i<hd.nBlockCount;++i){t.m_nDepth=0;if(!t._CheckNode(i,i,data[i].nType))return 10;}
if(data[first].Param[0].nParam!=18||data[first].Param[1].nParam!=10000||data[first+1].Param[0].nParam!=19||data[first+1].Param[1].nParam!=10000)return 11;
std::cout<<hd.nBlockCount-first<<" appended nodes passed exact production _CheckNode/_CheckConditionNode and v4 struct/literal loader checks\\n";return 0;}
'''
(a/'loader-compatible-check.cpp').write_text(source,encoding='utf8')
(a/'loader-check-source.json').write_text(json.dumps({'production_source':str(tree),'sha256':hashlib.sha256(tree.read_bytes()).hexdigest(),'methods':'_CheckNode/_CheckConditionNode copied verbatim; real layout from modifier_file_def.h; current function-table existence/rollback flags extracted; decimal literal evaluator equivalent for these generated constants only','keys':{str(i):entries[i]for i in[2,71,84]}},indent=2),encoding='utf8')
print('prepared exact production-method fixture',len(entries),'registered character functions')
