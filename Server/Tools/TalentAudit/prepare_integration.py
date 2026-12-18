"""Generate a reviewable patch only; never apply shared changes or build."""
from pathlib import Path
import sys,re,difflib,json,hashlib
repo=Path(__file__).resolve().parents[3];out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True);changes={};manifest=[]
def change(path,old,new):
 file=repo/path
 if path not in changes:changes[path]=[file.read_text(encoding='utf-8'),None]
 current=changes[path][1] if changes[path][1] is not None else changes[path][0]
 assert current.count(old)==1,(path,old,current.count(old));changes[path][1]=current.replace(old,new,1)
role='Server/NewServer/inc/gameworld/role.h'
change(role,'#include "gamble.h"','#include "gamble.h"\n#include "ws_talent_runtime.h"')
change(role,'\tBOOL MainLoop(void);','\tBOOL MainLoop(void);\n    CWsTalent& GetWsTalent() { return m_WsTalent; }')
text=(repo/role).read_text(encoding='utf-8-sig');line=next(s for s in text.splitlines() if re.match(r'\s*BOOL\s+m_bIsLoading;',s));change(role,line,'    CWsTalent m_WsTalent;\n'+line)
source='Server/NewServer/src/gameworld/object/role.cpp'
change(source,'BOOL CRole::Init(UINT32 dwObjID, UINT32 dwSessionID)\n{','BOOL CRole::Init(UINT32 dwObjID, UINT32 dwSessionID)\n{\n    m_WsTalent.Reset();')
change(source,'return nBasePow + nItemPow + nSpiritPow + nTitlePow + nSpellPow;','return nBasePow + nItemPow + nSpiritPow + nTitlePow + nSpellPow + m_WsTalent.State().Power(GetClass(),GetLevel());')
change(source,'nRetCode = CCharacter::SetLevel(nNewLevel);  // Update attributes\n    LOG_PROCESS_ERROR(nRetCode);','nRetCode = CCharacter::SetLevel(nNewLevel);  // Update attributes\n    LOG_PROCESS_ERROR(nRetCode);\n    m_WsTalent.RestoreCompletedQuests(this);')
change(source,'    m_AuraList.Update(this);','    m_AuraList.Update(this);\n    m_WsTalent.Tick(this);')
change('Server/NewServer/src/gameworld/object/load_role.cpp','\tApplyMountPower();','\tApplyMountPower();\n    m_WsTalent.RestoreCompletedQuests(this);')
path='Server/NewServer/src/gameworld/object/save_role.cpp'
change(path,'\trdwSize += sizeof(ROLE_DB_MISC_DATA);','\trdwSize += sizeof(ROLE_DB_MISC_DATA);\n    { const auto tail=m_WsTalent.Save(); memcpy(reinterpret_cast<char*>(pMiscData)+sizeof(ROLE_DB_MISC_DATA),tail.data(),tail.size()); rdwSize+=UINT32(tail.size()); }')
path='Server/NewServer/src/gameworld/object/load_role_v_3.cpp'
change(path,'nRetCode = _LoadMisc_v_3(pcBlockData, dwBlockSize);    // V3 additional code','nRetCode = _LoadMisc_v_3(pcBlockData, dwBlockSize);    // V3 additional code\n            if (dwBlockSize > sizeof(ROLE_DB_MISC_DATA)) { LOG_PROCESS_ERROR(m_WsTalent.Load(reinterpret_cast<const unsigned char*>(pcBlockData)+sizeof(ROLE_DB_MISC_DATA),dwBlockSize-sizeof(ROLE_DB_MISC_DATA))); }')
path='Server/NewServer/src/gameworld/quest/quest_list.cpp'
change(path,'CStatistic::GetInstance().OnCompleteQuest(m_pOwner, pQuestData);','if (m_pOwner->GetWsTalent().Activate(m_pOwner,nQuestID)) {\n        CCliMessageHandler::GetInstance().DoTalentData(m_pOwner,TRUE,0);\n        CCliMessageHandler::GetInstance().DoSyncRolePow(m_pOwner,m_pOwner);\n    }\n    CStatistic::GetInstance().OnCompleteQuest(m_pOwner, pQuestData);')
path='Server/NewServer/inc/gameworld/message_handler.h'
change(path,'\tBOOL DoErrorCodeNotify(CRole* poRole, INT32 nErrCode, INT32 nParam1, INT32 nParam2);','\tBOOL DoErrorCodeNotify(CRole* poRole, INT32 nErrCode, INT32 nParam1, INT32 nParam2);\n    BOOL DoTalentData(CRole* role,BOOL full,INT32 slot);\n    void OnWsTalent(CRole* role,const char* data);')
path='Server/NewServer/src/gameworld/message/message_handler.cpp'
change(path,'\tREGISTER_MESSAGE(c2g_loadfinish,','    REGISTER_MESSAGE(510, &CCliMessageHandler::OnWsTalent, TRUE);\n\tREGISTER_MESSAGE(c2g_loadfinish,')
needle='BOOL CCliMessageHandler::DoSyncGameDataEnd(CRole* poRole)\n{';change(path,needle,needle+'\n    DoTalentData(poRole,TRUE,0);')
path='Server/NewServer/src/gateserver/ws_protocol.cpp'
change(path,'#include "ws_commerce_protocol.h"','#include "ws_commerce_protocol.h"\n#include "ws_talent_protocol.h"\n#include <cstdlib>')
change(path,'auto commerce=DecodeCommerceInbound(wire);','auto talent=DecodeTalentInbound(wire);if(talent.status!=Status::Unsupported)return talent;\n        auto commerce=DecodeCommerceInbound(wire);')
change(path,'auto commerce=EncodeCommerceOutbound(p,','auto talent=EncodeTalentOutbound(p);if(talent.status!=Status::Unsupported)return talent;\n    auto commerce=EncodeCommerceOutbound(p,')
change(path,'auto commerce=DecodeCommerceInbound(wire);','const char* commerceMode=std::getenv("CQYH_WS_COMMERCE_ENABLED");\n        auto commerce=commerceMode&&std::string_view(commerceMode)=="1"?DecodeCommerceInbound(wire):Result{Status::Unsupported,{}};')
change(path,'auto commerce=EncodeCommerceOutbound(p,CommerceSettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);}});','const char* commerceMode=std::getenv("CQYH_WS_COMMERCE_ENABLED");\n    auto commerce=commerceMode&&std::string_view(commerceMode)=="1"?EncodeCommerceOutbound(p,CommerceSettings{[&cfg](std::span<const std::uint8_t> record,std::size_t& used){return ItemRecord(record,cfg,used);}}):Result{Status::Unsupported,{}};')
path='Server/NewServer/src/gameworld/spell/spell_bullet.cpp'
change(path,'\t\tcqyh::taoist::AddHolyDamage(this);','\t\tcqyh::taoist::AddHolyDamage(this);\n        if(poCaster->GetObjType()==otRole)static_cast<CRole*>(poCaster)->GetWsTalent().Outgoing(static_cast<CRole*>(poCaster),this);')
change(path,'\tcqyh::taoist::AdjustDamage(this);','\tcqyh::taoist::AdjustDamage(this);\n    if(poTarget->GetObjType()==otRole)static_cast<CRole*>(poTarget)->GetWsTalent().Incoming(static_cast<CRole*>(poTarget),this);')
change(path,'\t\tpoTarget->ChangeHp(m_nTargetHpChangeValue, cdrSpell);','\t\tpoTarget->ChangeHp(m_nTargetHpChangeValue, cdrSpell);\n        if(m_eBulletType==betDamage&&poCaster->GetObjType()==otRole)static_cast<CRole*>(poCaster)->GetWsTalent().Applied(static_cast<CRole*>(poCaster),this,hpBeforeDamage-poTarget->GetHp(),hpBeforeDamage>0&&poTarget->IsDead());')
path='Server/NewServer/src/gameworld/object/char_spell.cpp'
change(path,'#include "mage_skills.h"','#include "mage_skills.h"\n#include "role.h"')
change(path,'\tChangeMp(-nInitResCost);\n\n\tif(poCastingSpell','    if(nInitResCost>0&&GetObjType()==otRole&&static_cast<CRole*>(this)->GetWsTalent().FreeMana(static_cast<CRole*>(this)))nInitResCost=0;\n\tChangeMp(-nInitResCost);\n\n\tif(poCastingSpell')
change(path,'\tif (inst.GetAttr(satCastType) == spctSwitch)\n\t{\n\t\tChangeMp(-nInitResCost);','\tif (inst.GetAttr(satCastType) == spctSwitch)\n\t{\n        if(nInitResCost>0&&GetObjType()==otRole&&static_cast<CRole*>(this)->GetWsTalent().FreeMana(static_cast<CRole*>(this)))nInitResCost=0;\n\t\tChangeMp(-nInitResCost);')
path='Server/NewServer/src/gameworld/attribute/char_modifier.cpp'
change(path,'#include "mage_skills.h"','#include "mage_skills.h"\n#include "role.h"')
rate=lambda instant:'(poChar->GetObjType()==otRole?static_cast<CRole*>(poChar)->GetWsTalent().PotionRate(static_cast<CRole*>(poChar),'+('true' if instant else 'false')+'):0)'
change(path,'nHpChange = nHpChange * (RATE_MAX + poChar->GetAttr(catDrugHpRecovery)) / RATE_MAX;','nHpChange = nHpChange * (RATE_MAX + poChar->GetAttr(catDrugHpRecovery) + '+rate(True)+') / RATE_MAX;')
change(path,'nResCost = nResCost * (RATE_MAX + poChar->GetAttr(catDrugMpRecovery)) / RATE_MAX;','nResCost = nResCost * (RATE_MAX + poChar->GetAttr(catDrugMpRecovery) + '+rate(True)+') / RATE_MAX;')
change(path,'nHpRecovery = nParam1 * (RATE_MAX + poChar->GetAttr(catDrugHpRecovery) + poChar->GetAttr(catDrugHpSlowRecovery)) / RATE_MAX;','nHpRecovery = INT64(nParam1) * (RATE_MAX + poChar->GetAttr(catDrugHpRecovery) + poChar->GetAttr(catDrugHpSlowRecovery) + '+rate(False)+') / RATE_MAX;')
change(path,'poChar->ChangeTotalDrugCureMp(nParam1 * (RATE_MAX + poChar->GetAttr(catDrugMpRecovery)) / RATE_MAX);','poChar->ChangeTotalDrugCureMp(INT64(nParam1) * (RATE_MAX + poChar->GetAttr(catDrugMpRecovery) + '+rate(False)+') / RATE_MAX);')
for path,old,new in [('Server/NewServer/src/gameworld/CMakeLists.txt','add_library(gameworld STATIC','add_library(gameworld STATIC\n    object/ws_talent_runtime.cpp\n    message/ws_talent_handler.cpp'),('Server/NewServer/src/gateserver/CMakeLists.txt','    ws_commerce_protocol.cpp','    ws_commerce_protocol.cpp\n    ws_talent_protocol.cpp')]:change(path,old,new)
path='Server/Common/message/external_message_size.cpp'
sizes=(repo/path).read_text(encoding='utf-8')
for name in ('g_nS2CMessageSize','g_nC2SMessageSize'):
 match=re.search(r'(INT32\s+'+name+r'\[\]\s*=\s*\{)(.*?)(\};)',sizes,re.S);assert match,name
 entries=list(re.finditer(r'(?m)^\s*(-?\d+)\s*,',match[2]));assert len(entries)>510
 entry=entries[510];assert entry[1]=='0',(name,entry[1])
 body=match[2][:entry.start(1)]+'-1'+match[2][entry.end(1):]
 sizes=sizes[:match.start(2)]+body+sizes[match.end(2):]
changes[path]=[(repo/path).read_text(encoding='utf-8'),sizes]
patch=[]
for path,(before,after) in changes.items():
 overlay=out/'overlay'/path;overlay.parent.mkdir(parents=True,exist_ok=True);overlay.write_text(after,encoding='utf-8')
 manifest.append({'file':path,'before_sha256':hashlib.sha256((repo/path).read_bytes()).hexdigest(),'before_normalized_sha256':hashlib.sha256(before.encode()).hexdigest(),'after_normalized_sha256':hashlib.sha256(after.encode()).hexdigest()})
 patch.extend(difflib.unified_diff(before.splitlines(True),after.splitlines(True),fromfile='a/'+path,tofile='b/'+path))
(out/'public-integration.patch').write_text(''.join(patch),encoding='utf-8');(out/'public-inputs.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print(json.dumps({'patch_files':len(changes),'applied':False,'message_510':'both size arrays variable; generated CRC unchanged','pending':'new module files copied separately'}))
