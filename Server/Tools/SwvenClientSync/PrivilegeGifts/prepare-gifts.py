from pathlib import Path
import csv,json,hashlib
r=Path(r'D:\1.05\compat-audit-20261211\privilege-align');repo=Path(r'D:\1.05\1.05CQYH\CQYH');run=Path(r'D:\1.05\releases\ws-release-20261201-v2\runtime\bin\commonconfig\setting');client=Path(r'D:\1.05\compat-audit-20261211\swven-settings-full\client-export\config')
def table(p):
 b=p.read_bytes();enc='utf16' if b.startswith(b'\xff\xfe') else 'utf-8-sig';t=b.decode(enc);return list(csv.DictReader(t.splitlines(),delimiter='\t')),enc,t
items,enc,text=table(run/'item.txt');cards,_,_=table(client/'monthly_card.txt');card=next(x for x in cards if x['CardType']=='10');rewards=[{'day':i-1,'item':int(card[f'RewardItemID{i}']),'count':int(card[f'RewardItemCount{i}'])} for i in range(1,29)]
(r/'ws_privilege_rewards.txt').write_text('# Stored privilege7 is projected to new-client Supreme10; exact current client day rewards; claim bits preserved.\n'+''.join(f"7 {x['day']} {x['item']} {x['count']}\n" for x in rewards),encoding='utf8')
# Preserve all raw rows and columns; only synchronize the conflicting silver ID1500898.
lines=text.splitlines(keepends=True);h=lines[0].rstrip('\r\n').split('\t');source=next(x for x in table(client/'item.txt')[0] if x['ID']=='1500898')
for i,line in enumerate(lines):
 cells=line.rstrip('\r\n').split('\t')
 if cells[0]=='1500898':
  assert len(cells)==len(h)
  for field in ['Name','Description','Script']:cells[h.index(field)]=source[field]
  lines[i]='\t'.join(cells)+'\r\n'
(r/'item.txt').write_bytes(''.join(lines).encode(enc))
auras,aenc,atext=table(run/'aura.txt');base=next(x for x in auras if x['TemplateID']=='2527');assert not any(x.get('TemplateID')=='2529' for x in auras)
base.update(Index='PlayerBuff.2529_ExpGet_3',TemplateID='2529',BuffName='如意',Group='2529');ah=atext.splitlines()[0].split('\t');(r/'aura.txt').write_bytes((atext+'\t'.join(base[k] for k in ah)+'\r\n').encode(aenc))
equips,_,_=table(run/'item_armor.txt');pool=[int(x['ID']) for x in equips if x.get('ItemLevel')=='37' and x.get('SubType') in ['ITEMSUBTYPE_EQUIP_RING','ITEMSUBTYPE_EQUIP_NECKLACE','ITEMSUBTYPE_EQUIP_BRACELET'] and 99900000<int(x['ID'])<100000000];assert pool
(r/'AUDIT.json').write_text(json.dumps({'rewards':rewards,'zuma_pool':[{'id':int(x['ID']),'name':x['Name']} for x in equips if int(x['ID']) in pool] if False else pool,'main_attribute_level1_stones':[10820,10320,10110,10620,10720],'stone_level_user_confirmed':1,'rune_count_prior_user_requirement':100,'files_before':{str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in [run/'item.txt',run/'aura.txt',run/'ws_privilege_rewards.txt']}},ensure_ascii=False,indent=2),encoding='utf8')
body='''    // Exact privilege reward IDs: reserve empty slots and allocate all outputs
    // before delivery. No merges; any delivery failure rolls back this box only.
    const int giftId=item->m_pTemplate->m_nTemplateID;
    if(giftId==1500893||giftId==1500894||giftId==1500895||giftId==1500896||giftId==1500897){
        std::vector<std::pair<int,int>> specs;
        if(giftId==1500893){for(int i=0;i<8;++i)specs.emplace_back(383,1);specs.emplace_back(91184,2);}
        if(giftId==1500894){static const int stones[]={21001,21002,21004,21005,21003,21006,21007};const int cls=m_pOwner->GetClass();if(cls<0||cls>=7)return errItemCannotUse;specs.emplace_back(stones[cls],100);specs.emplace_back(91184,2);}
        if(giftId==1500895){for(int id:{80201,80202,80206})specs.emplace_back(id,1);specs.emplace_back(91184,2);}
        if(giftId==1500896){static const int pool[]={10820,10320,10110,10620,10720};for(int n=1+g_Random(2);n>0;--n)specs.emplace_back(pool[g_Random(5)],1);specs.emplace_back(91184,2);}
        if(giftId==1500897){static const int pool[]={POOL};specs.emplace_back(pool[g_Random(sizeof(pool)/sizeof(pool[0]))],1);}
        std::vector<UINT8> slots;for(int pos=0;pos<m_con_sizes[CONSLOT_DEFAULT]&&slots.size()<specs.size();++pos)if(!GetItem(CONSLOT_DEFAULT,static_cast<UINT8>(pos)))slots.push_back(static_cast<UINT8>(pos));
        if(slots.size()!=specs.size())return errItemBagFull;
        std::vector<Item*> outputs;for(const auto& spec:specs){Item* p=CItemMgr::GetInstance().GenerateItem(spec.first,spec.second);if(!p){for(auto* v:outputs)CItemMgr::GetInstance().DestroyItem(v);return errItemUnknown;}p->m_iteminfo.m_byBindType=BINDTYPE_BINDED;outputs.push_back(p);}
        for(size_t i=0;i<outputs.size();++i){int result=AddItemToDefaultCon(outputs[i],CONSLOT_DEFAULT,slots[i],ITEMLOG_PACKAGE);if(result!=errSuccess){for(size_t j=0;j<i;++j)DeleteItemPos(CONSLOT_DEFAULT,slots[j],specs[j].second,ITEMLOG_PACKAGE,giftId);for(size_t j=i;j<outputs.size();++j)CItemMgr::GetInstance().DestroyItem(outputs[j]);return result;}}
        _OnUseItemSuccess(conslot,itemslot,item);return errSuccess;
    }
    if(giftId==1500898){int result=AddMoney(MONEYTYPE_01,100000,MONEYLOG_PACKAGE,0,0);if(result!=errSuccess)return result;_OnUseItemSuccess(conslot,itemslot,item);return errSuccess;}
    if(giftId==1600016){m_pOwner->AddExp(5000000,FALSE,FALSE);_OnUseItemSuccess(conslot,itemslot,item);return errSuccess;}
    if(giftId==1410104){if(!GetTitleTemplate(cqyh::privilege::kSupremeTitle))return errItemCannotUse;const auto now=CGameWorld::GetInstance().GetGameTime();const auto& state=m_pOwner->GetWsPrivilege().State();m_pOwner->GetTitle().SetTitleExpiry(cqyh::privilege::kSupremeTitle,state.Active(now)?state.Expire():now+7u*86400u);_OnUseItemSuccess(conslot,itemslot,item);return errSuccess;}
'''.replace('POOL',','.join(map(str,pool)))
p=repo/'Server/NewServer/src/gameworld/item/item_bag.cpp';s=p.read_text('utf8');a=s.index('    // These legacy WS consumables name missing Lua functions.');b=s.index('    if (item->m_pTemplate->m_nTemplateID == 91184)',a);s=s[:a]+body+s[b:];s=s.replace('if (item->m_pTemplate->m_nTemplateID == 91184)','if (item->m_pTemplate->m_nTemplateID == 91184 || item->m_pTemplate->m_nTemplateID == 91211)',1).replace('if (m_pOwner->GetFirstAura(2527))','const int auraId=item->m_pTemplate->m_nTemplateID==91211?2529:2527;\n        if (m_pOwner->GetFirstAura(auraId))',1).replace('FindAuraTemplate(2527)','FindAuraTemplate(auraId)',1);s='#include "ws_privilege_runtime.h"\n#include "title.h"\n'+s;(r/'item_bag.cpp').write_text(s,encoding='utf8')
p2=repo/'Server/NewServer/src/gameworld/spell/aura_instance.cpp';s=p2.read_text('utf8').replace('if (GetID() == 2527 && pChar && pChar->GetObjType() == otRole)\n        static_cast<CRole*>(pChar)->AddExp(500, FALSE, FALSE);','if ((GetID() == 2527 || GetID() == 2529) && pChar && pChar->GetObjType() == otRole)\n        static_cast<CRole*>(pChar)->AddExp(GetID()==2529?1250:500, FALSE, FALSE);');assert 'GetID()==2529?1250:500' in s;(r/'aura_instance.cpp').write_text(s,encoding='utf8')
(r/'server-source-before.json').write_text(json.dumps({str(p):hashlib.sha256(p.read_bytes()).hexdigest(),str(p2):hashlib.sha256(p2.read_bytes()).hexdigest()},indent=2))