#pragma once
#include "EmptyRoleUiBridge.h"
#include "OwnedCanonicalRoles.h"
namespace owned_f12 {
inline bool NamesAllowed(std::wstring_view oldName,std::wstring_view newName){return (oldName==L"Assist"||oldName==L"GameAssist")&&newName==L"GameAssist";}
inline bool OffsetsAllowed(unsigned from,unsigned to){return from>=0x78&&to>=0x78&&from<=0x3000&&to<=0x3000&&from!=to&&!(from&3)&&!(to&3);}
// Called exclusively after this launch's authenticated role-list application and
// pinned Shipping/metadata attestation, on its native message thread.
inline bool Apply(unsigned char* image,FILE* log){
 auto& m=empty_ui::SharedMetadata(image);if(!m.Refresh())return false;
 auto* klass=m.Get<void*>(image,0x326b878);if(!m.Live(klass)||m.ObjectName(klass)!=L"MMOUIManager"||m.Path(klass)!=L"MMOGame.MMOUIManager")return false;
 auto* ui=m.Get<void*>(klass,0x1e4);if(!m.Live(ui)||m.ObjectName(ui)!=L"Default__MMOUIManager"||m.Get<void*>(ui,0x50)!=klass)return false;
 unsigned offsets[2]{};unsigned found[2]{};
 std::unordered_set<uint64_t> keys={m.NameKey(L"panel_assist"),m.NameKey(L"panel_gamesetting")};
 for(int i=0;i<m.objectCount;++i){auto* obj=m.objects[i];if(!m.Read(obj,0xa0))continue;int name=m.Get<int>(obj,0x48);
  if(name<0||name>=m.nameCount||!m.Read(m.names+name,8)||!m.NameMayMatch(static_cast<const unsigned char*>(m.names[name]),keys))continue;
  if(!m.Live(obj))continue;auto path=m.Lower(m.Path(obj));int index=path==L"mmogame.mmouimanager.panel_assist"?0:path==L"mmogame.mmouimanager.panel_gamesetting"?1:-1;if(index<0)continue;
  auto* type=m.Get<void*>(obj,0x50);if(!m.Live(type)||m.ObjectName(type)!=L"NameProperty"||m.Get<int>(obj,0x7c)!=8||m.Get<int>(obj,0x78)!=1)return false;
  offsets[index]=m.Get<unsigned>(obj,0x9c);++found[index];
 }
 if(found[0]!=1||found[1]!=1||!OffsetsAllowed(offsets[0],offsets[1]))return false;
 auto* from=static_cast<unsigned char*>(ui)+offsets[0];auto* to=static_cast<unsigned char*>(ui)+offsets[1];
 if(!owned_canonical_roles::Memory(from,8,true)||!owned_canonical_roles::Memory(to,8))return false;
 auto oldName=m.Name(m.Get<int>(from,0));auto newName=m.Name(m.Get<int>(to,0));if(!NamesAllowed(oldName,newName)||m.Get<unsigned>(from,4)||m.Get<unsigned>(to,4))return false;
 if(oldName==L"Assist")memcpy(from,to,8);
 if(log){fprintf(log,"F12 real new-client panel bound: Assist -> GameAssist using reflected NameProperty offsets=%u/%u; no code page or feature masks changed\n",offsets[0],offsets[1]);fflush(log);}return true;
}
}
