#ifndef _ROBOT
namespace {
thread_local const CQuestList* storyBusy=nullptr;
struct StoryScope {
 const CQuestList* prior;
 explicit StoryScope(const CQuestList* list):prior(storyBusy){storyBusy=list;}
 ~StoryScope(){storyBusy=prior;}
};
}
void CQuestList::ResumeMainStory(bool notify){
 if(!m_pOwner||m_pOwner->IsLoading()||!m_pOwner->GetScene()||storyBusy==this)return;
 StoryScope busy(this);
 // Login may restore a fully counted hunt from an older server.
 if(!notify)FinishReadyJuniorHunt(*this,m_pOwner);
 for(const auto& row:m_AcceptedNormalQuestList)
  if(cqyh::story::Contains(row.nQuestID))return;
 const int id=cqyh::story::Next([this](int q){return IsQuestCompleted(q);},[](int){return false;});
 if(!id)return;
 const auto* data=CDataManager<QUEST_DATA>::GetInstance().GetData(id);
 if(!data||!data->nPreQuestID1||!IsQuestCompleted(data->nPreQuestID1))return;
 if(m_pOwner->GetLevel()<data->nMinLevelLimit){
  if(notify){
   char text[128]{};
   snprintf(text,sizeof(text),reinterpret_cast<const char*>(u8"下一段主线将在%d级自动接取。"),int(data->nMinLevelLimit));
   m_pOwner->Say(m_pOwner->GetObjID(),cltTvShow,text);
  }
  return;
 }
 // Keep location-sensitive opening cinematics on their authored maps.
 if((id==1456&&m_pOwner->GetSceneTempID()!=142)||(id==1485&&m_pOwner->GetSceneTempID()!=143))return;
 if(data->nOfferMoneyAmount<0)return;
 const auto rc=CanAccept(data,qatItem,0);
 if(rc!=errSuccess){
  if(notify)m_pOwner->ErrorCodeNotify(rc,id,0);
  return;
 }
 const int result=Accept(id);
 INF("WS story continuation role=%u prior=%d next=%d result=%d",m_pOwner->GetObjID(),data->nPreQuestID1,id,result);
 if(result==errSuccess)CCliMessageHandler::GetInstance().DoSaveRole(m_pOwner,FALSE);
}
#endif
