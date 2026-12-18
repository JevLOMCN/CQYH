"""Apply only to gameworld/spell/spell_instance.cpp or its isolated copy."""
from pathlib import Path
import sys
def apply(path):
    p=Path(path)
    if p.is_dir():p=p/'spell_instance.cpp'
    raw=p.read_bytes()
    s=raw.decode('utf8')
    if 'WS_RAIN_VISUAL_25400' in s:return
    newline='\r\n' if '\r\n' in s else '\n'
    anchor='    // Applied periodic damage has no second manual action/animation.'
    assert s.count(anchor)==1 and 'm_Data.m_nAttrTable[satOnCast]=GetRuneSlot()==0?103:0;' in s
    headers='#include "missile.h"\n#include "missile_data.h"\n'
    assert s.count('#include "spell_instance.h"')==1
    s=s.replace('#include "spell_instance.h"',headers.replace('\n',newline)+'#include "spell_instance.h"')
    add="""    // WS_RAIN_VISUAL_25400. This is an impact field, not another hit.
    // Both client and GS declare CQ_MageMissile.25400_Catastrophes.
    // Reference Fire Rain rune places field 1 at 225ms (after windup).
    // Initialize once per manual cast, including empty ground, never per victim.
    if(!dragonDamageCopy && GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1)
        && poCaster->GetObjType()==otRole && poFromObj==poCaster && poCaster->GetScene()){
        const auto* field=CDataManager<MISSILE_DATA>::GetInstance().GetData(25400);
        if(field){
            INT64 x=0,y=0,z=0;
            GetScanner().GetTargetPt(x,y,z);
            if(auto* visual=CGameWorld::GetInstance().NewMissile()){
                // Native Init copies the template, snaps terrain, sends WS123,
                // publishes to late observers and arms the natural expiry.
                MISSILE_DATA data=*field;
                data.m_nAttr[matOnInit]=data.m_nAttr[matOnCreate]=0;
                data.m_nAttr[matOnScan]=data.m_nAttr[matOnTimeup]=0;
                int ok=visual->Init(&data,poCaster,this,x,y,z+data.m_nAttr[matHeight],GetScanner().GetDirection(),0);
                LOG_CHECK_ERROR(ok);
            }
        }
    }
"""
    s=s.replace(anchor,add.replace('\n',newline)+anchor)
    p.write_bytes(s.encode('utf8'))
if __name__=='__main__':apply(sys.argv[1])
