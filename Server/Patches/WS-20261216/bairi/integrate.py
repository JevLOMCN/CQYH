from pathlib import Path
import shutil
def apply(obj):
 d=Path(__file__).resolve().parent
 for f in ('ws_bairi.inc','ws_bairi_stationary.inc'):shutil.copyfile(d/f,obj/f)
 for f,patch in [('character.cpp',[('if(data&&data->nTemplateID==6307)return FALSE;', '#include "ws_bairi_stationary.inc"\n        if(data&&data->nTemplateID==6307)return FALSE;')]),('role.cpp',[('BOOL CRole::Interact(CNpc* poNpc)', '#include "ws_bairi.inc"\nBOOL CRole::Interact(CNpc* poNpc)'),('    if(poNpc->GetNpcData() && poNpc->GetNpcData()->nTemplateID==9677',"""    if(cqyh::bairi::Service(this,poNpc)){
        if(CanInteract(poNpc)!=errSuccess)return FALSE;
        memset(&m_InteractCtx,0,sizeof(m_InteractCtx));
        m_dwInteractNpcID=poNpc->GetObjID();m_nInteractOption=0;poNpc->Stand(FALSE);
        return cqyh::bairi::Talk(this,poNpc,0)==errSuccess;
    }
    if(poNpc->GetNpcData() && poNpc->GetNpcData()->nTemplateID==9677"""),('INT32 CRole::SelectOption(INT32 nOption)\n{',"""INT32 CRole::SelectOption(INT32 nOption)
{
    if(nOption>874000 && nOption<874100)
        return cqyh::bairi::Talk(this,CGameWorld::GetInstance().FindNpc(GetInteractNpc()),nOption-874000);""")])]:
  p=obj/f;s=p.read_text('utf8')
  if 'ws_bairi' in s:continue
  for a,b in patch:
   assert s.count(a)==1,a
   s=s.replace(a,b)
  p.write_text(s,'utf8')
