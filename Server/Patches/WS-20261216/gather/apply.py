from pathlib import Path
import sys
d=Path(__file__).resolve().parent
root=Path(sys.argv[1])
dest=Path(sys.argv[2])
def edit(f):
 global p,x
 p=Path('Server/NewServer/src')/f
 x=(root/p).read_text('utf8')
def sub(a,b):
 global x
 assert x.count(a)==1,(p,a,x.count(a))
 x=x.replace(a,b)
def save():
 (dest/p).parent.mkdir(parents=True,exist_ok=True)
 (dest/p).write_bytes(x.encode('utf8'))
edit('gateserver/ws_protocol.cpp')
sub('case 22:return {Status::Unsupported,','''case 30:{
        static_assert(sizeof(ExternalMessage::C2G_ROLE_MINE)==6);
        Bytes b(wire.begin(),wire.end());Put(b,0,ExternalMessage::c2g_role_mine,2);
        return Good(std::move(b));
    }
    case 22:return {Status::Unsupported,''')
sub('case ExternalMessage::g2c_char_passive_move:{','''case ExternalMessage::g2c_char_mine:{
        static_assert(sizeof(ExternalMessage::G2C_CHAR_MINE)==12);
        if(p.size()!=12)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,59,2);return Good(std::move(b));
    }
    case ExternalMessage::g2c_char_passive_move:{''')
save()
for name in ['ws_gather.inc','ws_grain.inc']:
 target=dest/'Server/NewServer/src/gameworld/object'/name
 target.parent.mkdir(exist_ok=True,parents=True)
 target.write_bytes((d/name).read_bytes())
edit('gameworld/object/character.cpp')
sub('BOOL CCharacter::Mine(INT64','#include "ws_gather.inc"\nBOOL CCharacter::Mine(INT64')
sub('    m_eMoveState = CMS_MINE;', '    m_eMoveState = CMS_MINE;')
i=x.index('    PROCESS_ERROR(CanActiveMove());',x.index('BOOL CCharacter::Mine(INT64'))
x=x[:i]+'''#ifndef _ROBOT
    if(m_eMoveState==CMS_MINE)return TRUE; // Never reset the pending timer.
    PROCESS_ERROR(GetObjType()==otRole);
    PROCESS_ERROR(GatherTier(static_cast<CRole*>(this),m_poScene,llDestX,llDestY,m_llZ)>0);
#endif
'''+x[i:]
i=x.index('        // Deduct pickaxe durability')
j=x.index('        // Get data for the current coordinates',i)
x=x[:i]+'''        const int tier=GatherTier(poRole,m_poScene,m_llDestX,m_llDestY,m_llZ);
        PROCESS_ERROR(tier>0);
        if(poRole->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT)<=0){
            poRole->ErrorCodeNotify(errItemBagFull,0,0);goto Exit0;
        }
        auto* tool=poRole->GetItemBag()->GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
        PROCESS_ERROR(tool&&poRole->GetItemBag()->LoseMineDur(tool->m_pTemplate->m_nTemplateID));

'''+x[j:]
sub('if (pcGridData && pcGridData->bMine)','if (pcGridData && tier)')
sub('poRole->GetServerGroup(), pcSceneData->MineDrop[1] + nIndex, content, nRate);    // For now, always use index [1]','poRole->GetServerGroup(), chance, content, nRate);')
sub('                    // Roll to determine whether something was mined','''                    const auto* chance=pcSceneData->MineDrop[tier]+nIndex;
                    if(chance->nDropChance<=0||chance->nDropGroupID<=0)continue;''')
for f in ['nMineDoodadChance','nMineDoodadID']:sub(f+'[1]',f+'[tier]')
save()
edit('gameworld/object/ws_rift_host.inc')
sub('#include "ws_guild_events.inc"','#include "ws_guild_events.inc"\n#include "ws_grain.inc"')
sub('guild_events::Tick(scene);','guild_events::Tick(scene);\n  gathering::Tick(scene);')
save()
edit('gameworld/object/ws_rift_service.cpp')
sub('    if(auto* root=guild_events::Dialog','    if(auto* root=gathering::Dialog(role,npc))return root;\n    if(auto* root=guild_events::Dialog')
sub('    if(guild_events::Select','    if(gathering::Select(role,npc,option,result))return true;\n    if(guild_events::Select')
save()
edit('gameworld/object/doodad.cpp')
sub('    pDropData = CDataManager<DOODAD_DROP_DATA>', '''#ifndef _ROBOT
    if(poRole&&m_pDoodadData->nTemplateID==3501&&m_poScene&&m_poScene->GetSceneTempID()==142){
        const int ret=poRole->GetItemBag()->AddItem(120001,1,ITEMLOG_LOOT,m_dwObjID,FALSE);
        if(ret!=errSuccess){poRole->ErrorCodeNotify(ret,0,0);return;}
    }else
#endif
    pDropData = CDataManager<DOODAD_DROP_DATA>''')
save()
