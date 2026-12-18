"""Apply after apply.py, accepts explicit spell_instance and spell_handler copies."""
from pathlib import Path
import sys
def apply(instance,handler):
 p,q=Path(instance),Path(handler)
 s=p.read_text('utf8');h=q.read_text('utf8')
 if 'WS_RAIN_TIMING' in s and 'WS_RAIN_PREVIEW' in h:return
 def edit(src,a,b):
  assert src.count(a)==1,a
  return src.replace(a,b)
 assert 'WS_RAIN_VISUAL_25400' in s
 start=s.index('    // WS_RAIN_VISUAL_25400')
 end=s.index('    // Applied periodic damage',start)
 block=s[start:end].replace('!dragonDamageCopy && ','')
 s=s[:start]+s[end:]
 a='\tif (m_bInstantDismount)\n\t{\n\t\tm_nPrepareTimeMinFrm = m_nPrepareTimeMaxFrm = 0;'
 s=edit(s,a,'''    // WS_RAIN_TIMING. Absolute points from start, never attack-speed scaled twice.
    if(GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1)){
        constexpr int WaveCount=3;
        static_assert(MAX_EX_CAST>=5);
        const bool rain=GetRuneSlot()==1;
        const auto frame=CGameWorld::GetInstance().GetGameFrame();
        m_nPrepareTimeMinFrm=CONVERT_TIME(rain?201:180);
        m_nHardTimeFrm=CONVERT_TIME(rain?2125:1563)-m_nPrepareTimeMinFrm;
        m_Data.m_nAttrTable[satHardTimeAffectedByCharLevel]=0;
        m_nExCastFrm[3]=frame+CONVERT_TIME(225);
        if(!rain)m_nExCastFrm[4]=frame+CONVERT_TIME(500);
        else for(int k=0;k<WaveCount;++k)m_nExCastFrm[k]=frame+CONVERT_TIME(700+400*k);
    }
'''+a)
 a='//\t\t\tDBG("Ex Cast id: %d", i);'
 s=edit(s,a,'''            if(GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1) && i>=3){
                if(m_nCastSerial==0)continue; // preparation still running
                m_nExCastFrm[i]=0;
#ifndef _ROBOT
                if(i==3){
'''+block+'''
                }else if(GetRuneSlot()==0 && poCaster->GetObjType()==otRole){
                    const auto saved=m_nEffectSerial;
                    m_nEffectSerial=4;
                    CCliMessageHandler::GetInstance().DoCharCastSpell(poFromObj,this,poCaster);
                    m_nEffectSerial=saved;
                }
#endif
                continue;
            }
'''+a)
 a='//\tINF("obj %d DoCharPrepareSpell %d", poFromObj->GetObjID(), poSpell->GetID());'
 h=edit(h,a,'''    // WS_RAIN_PREVIEW. Build target records without allocating bullets or applying effects.
    if(poFromObj->GetObjType()==otRole && poSpell->GetID()==2540 && poSpell->GetRuneSlot()==1){
        auto* caster=static_cast<CRole*>(poFromObj);
        CTargetScanner scan;
        if(scan.Init(caster,poSpell,poSpell->GetScanner().GetDirection())){
            scan.SetCenterPt(caster->GetX(),caster->GetY(),caster->GetZ());
            scan.SetTargetPt(llTargetX,llTargetY,llTargetZ);
            if(scan.Scan(caster->GetRegion(),caster)){
                constexpr int bytes=sizeof(G2C_CHAR_CAST_SPELL)+9*sizeof(TARGET_DATA);
                auto* preview=(G2C_CHAR_CAST_SPELL*)m_poPacketAllocator->Alloc(bytes);
                if(preview){
                    std::memset(preview,0,bytes);
                    preview->wMsg=g2c_char_cast_spell;
                    preview->wSize=sizeof(G2C_CHAR_CAST_SPELL);
                    auto& info=preview->SpellCastInfo;
                    info.dwCasterID=caster->GetObjID();info.wSpellID=2540;
                    info.bySpellLevel=poSpell->GetLevel();info.byRuneSlot=1;
                    info.bySerial=poSpell->GetSpellSerial();info.byCastID=1;
                    scan.BeginTarget();
                    while(preview->byTargetCount<9){
                        auto* node=scan.NextTarget();if(!node)break;
                        auto* target=CGameWorld::GetInstance().FindValidCharacter(node->dwTargetID);
                        if(!target||target->IsDead()||target->GetScene()!=caster->GetScene())continue;
                        preview->astTargetList[preview->byTargetCount++].dwTargetID=node->dwTargetID;
                        preview->wSize+=sizeof(TARGET_DATA);
                    }
                    if(!_Broadcast9Region(caster->GetRegion(),(PACKET_BUFFER*)preview,preview->wSize))
                        m_poPacketAllocator->Free((PACKET_BUFFER*)preview);
                }
            }
        }
    }
'''+a)
 a='pMsg->byTargetCount = 0;\n\n\t{\n\t\tCBullet* poBullet = NULL;'
 pos=h.index('BOOL CCliMessageHandler::DoCharCastSpell(')
 h=h[:pos]+edit(h[pos:],a,'''pMsg->byTargetCount = 0;

    if(!(poSpell->GetID()==2540 && poSpell->GetRuneSlot()==0 && poSpell->GetEffectSerial()==4)){
        CBullet* poBullet = NULL;''')
 p.write_text(s,'utf8');q.write_text(h,'utf8')
if __name__=='__main__':apply(*sys.argv[1:])
