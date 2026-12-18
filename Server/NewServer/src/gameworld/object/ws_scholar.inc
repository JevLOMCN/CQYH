// Included by ws_chapter_npc.cpp inside cqyh::chapter_npc.
namespace scholar {
constexpr int Npc=6493,RootOption=901000,ShopOption=901001,PreviousOption=901002,NextOption=901003,MergeOption=901004,BookOption=901020,CompoundOption=901110,PageSize=5,BoxDayVariable=2038;
struct Quote {int token=0,item=0,count=0,gold=0,costItem=0,costCount=0;UINT64 issued=0;int formula=0;};
struct Session {CRole* owner=nullptr;UINT32 session=0,npc=0;UINT64 touched=0;int page=0,tier=-1,subpage=0;Quote quote;};
struct Stock {int item=0,gold=0;};
std::map<UINT32,Session> sessions;
int token=10000000;
#include "ws_scholar_catalog.generated.h"
const std::vector<Stock>& Books(){
 static const auto rows=[](){std::vector<Stock> result;std::ifstream file("commonconfig/setting/ws_scholar_shop.txt");std::string line;
  while(std::getline(file,line)){if(line.empty()||line[0]=='#')continue;int id=0,gold=0;std::string extra;std::istringstream row(line);
   if(!(row>>id>>gold)||row>>extra||id<140012||id>140026||gold<1000000||gold>12000000||gold%1000000||!Name(id))continue;
   if(std::any_of(result.begin(),result.end(),[id](const Stock& s){return s.item==id;}))continue;
   result.push_back({id,gold});}
  std::sort(result.begin(),result.end(),[](const Stock& a,const Stock& b){return a.item<b.item;});return result;}();return rows;
}
bool Matches(CRole* role,CNpc* npc){return role&&npc&&npc->GetNpcData()&&npc->GetNpcData()->nTemplateID==Npc&&role->GetScene()&&role->GetScene()==npc->GetScene();}
Session& For(CRole* role,CNpc* npc){const auto now=CGameWorld::GetInstance().GetGameTick();if(sessions.size()>=4096){for(auto i=sessions.begin();i!=sessions.end();)if(now-i->second.touched>300000)i=sessions.erase(i);else ++i;if(sessions.size()>=4096)sessions.erase(sessions.begin());}auto& s=sessions[role->GetObjID()];if(s.owner!=role||s.session!=role->GetSessionID()||s.npc!=npc->GetObjID()){s={};s.owner=role;s.session=role->GetSessionID();s.npc=npc->GetObjID();}s.touched=now;return s;}
std::string Body(int id,int first=-1,int second=-1){std::string out=Text(String(id));for(int value:{first,second})if(value>=0){const auto at=out.find("`~");if(at!=std::string::npos)out.replace(at,2,std::to_string(value));}const std::string ui=Text(u8"<#UI:OpenUIMergeMelon>合成无相石<#UI/>");if(const auto at=out.find(ui);at!=std::string::npos)out.replace(at,ui.size(),"<#SO:"+std::to_string(MergeOption)+Text(u8">合成无相石<#SO/>"));return out;}
void Show(CRole* role,CNpc* npc,const std::string& text){CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text.c_str());}
void Notice(CRole* role,CNpc* npc,const char8_t* text){Show(role,npc,std::string(Text(text))+"<#SO:"+std::to_string(RootOption)+Text(u8">返回<#SO/>"));}
int Tier(CRole* role){int tier=-1;for(int i=0;i<6;++i)if(role->GetWsTalent().State().Get(i).level>0)tier=i;return tier;}
std::string Root(CRole* role,CNpc* npc){
 auto& state=For(role,npc);state.page=0;state.tier=Tier(role);state.quote={};
 int id=700733;if(role->GetLevel()<30)id=700731;else if(state.tier>=5)id=700740;else if(state.tier>=0)id=role->GetLevel()>=35+state.tier*5?700734:700735+state.tier;
 auto out=std::string("<#Dft>")+Body(id,30,0);
 if(role->GetLevel()>=30)out+="<#SO:"+std::to_string(ShopOption)+Text(u8">金币兑换书卷与竹签<#SO/>");
 return out;
}
void Shop(CRole* role,CNpc* npc,int requested=0){auto& state=For(role,npc);state.page=10;state.quote={};const int pages=(std::max)(1,(int(Books().size())+PageSize-1)/PageSize);state.subpage=(std::max)(0,(std::min)(pages-1,requested));std::string body=Text(u8"金币兑换（每次1张）第");body+=std::to_string(state.subpage+1)+"/"+std::to_string(pages)+Text(u8"页：");
 for(int index=state.subpage*PageSize;index<int(Books().size())&&index<(state.subpage+1)*PageSize;++index){const auto& book=Books()[index];if(GetItemData(book.item))body+="<#SO:"+std::to_string(BookOption+index)+">"+Text(Name(book.item))+Text(u8" 每张")+std::to_string(book.gold/10000)+Text(u8"万金币<#SO/>");}
 if(state.subpage>0)body+="<#SO:"+std::to_string(PreviousOption)+Text(u8">上一页<#SO/>");if(state.subpage+1<pages)body+="<#SO:"+std::to_string(NextOption)+Text(u8">下一页<#SO/>");
 body+="<#SO:"+std::to_string(RootOption)+Text(u8">返回<#SO/>");Show(role,npc,body);
}
void Confirm(CRole* role,CNpc* npc,int item,int count,int gold,int costItem=0,int costCount=0){
 auto& state=For(role,npc);if(++token>2000000000)token=10000000;
 state.page=20;state.quote={token,item,count,gold,costItem,costCount,CGameWorld::GetInstance().GetGameTick()};
 const auto* data=GetItemData(item);if(!data){state.quote={};Notice(role,npc,u8"当前物品配置不可用，本次未扣款。");return;}
 std::string body=Text(u8"确认兑换：");body+=Name(item)?Text(Name(item)):data->m_szName;body+=Text(u8" ×")+std::to_string(count)+Text(u8"，消耗");
 if(gold)body+=std::to_string(gold/10000)+Text(u8"万金币");
 if(costCount){if(gold)body+=Text(u8"和");body+=std::to_string(costCount)+Text(u8"个")+(Name(costItem)?Text(Name(costItem)):Text(u8"材料"));}
 body+="<#SO:"+std::to_string(token)+Text(u8">确认兑换<#SO/><#SO:")+std::to_string(RootOption)+Text(u8">取消<#SO/>");Show(role,npc,body);
}

// Reserve a distinct slot and allocate the entire output before any payment.
// The only possible insertion failure occurs before inventory mutation. Its
// exact object is removed if native payment rejects the transaction.
int Exchange(CRole* role,const Quote& quote){
 auto* bag=role->GetItemBag();const auto* data=GetItemData(quote.item);
 if(!data||quote.count<=0||quote.count>32767||data->m_byDurType!=DURTYPE_STACK||data->m_nDur<quote.count)return errItemCannotUse;
 if(role->IsDead()||role->GetMoveState()==CMS_STALL||role->GetTrade()->IsTrading())return errItemCannotUse;
 if(quote.gold<0||quote.gold>12000000||quote.costCount<0||quote.costCount>32767||(quote.gold>0)==(quote.costCount>0))return errItemCannotUse;
 if(quote.gold&&bag->GetMoney(MONEYTYPE_02,TRUE)<quote.gold)return errItemNotEnoughMoneytype02;
 if(quote.costCount&&bag->GetItemCount(quote.costItem,FALSE)<quote.costCount)return errItemNotEnough;
 UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);int slot=-1;INT64 own=0,weight=0;
 for(int container=0;container<CONSLOT_COUNT;++container)for(int index=0;index<sizes[container];++index){const auto* item=bag->GetItem(UINT8(container),UINT8(index));
  if(!item){if(container==CONSLOT_DEFAULT&&slot<0)slot=index;continue;}
  if(item->m_pTemplate->m_nTemplateID==quote.item)own+=item->m_pTemplate->m_byDurType==DURTYPE_STACK?(std::max)(0,item->m_iteminfo.m_nCurDur):1;
  if(container==CONSLOT_DEFAULT)weight+=item->GetWeight();}
 if(slot<0)return errItemBagFull;
 if(data->m_nMaxOwn>0&&own+quote.count>data->m_nMaxOwn)return errItemCannotUse;
 if(weight+INT64(data->m_nWeight)*quote.count>role->GetAttr(catBagWeightLmt))return errItemBagTooHeavy;
 auto& manager=CItemMgr::GetInstance();auto* minted=manager.GenerateItem(data,quote.count);if(!minted)return errItemUnknown;
 if(minted->m_iteminfo.m_byBindType==BINDTYPE_BOP)minted->m_iteminfo.m_byBindType=BINDTYPE_BINDED;
 int result=bag->AddItemToDefaultCon(minted,CONSLOT_DEFAULT,UINT8(slot),ITEMLOG_EXCHANGE);
 if(result!=errSuccess){manager.DestroyItem(minted);return result;}
 if(quote.gold)result=bag->SubMoney(MONEYTYPE_02,quote.gold,MONEYLOG_EXCHANGE,Npc);
 else if(quote.costCount)result=bag->DeleteItemId(quote.costItem,INT16(quote.costCount),ITEMLOG_EXCHANGE,FALSE,Npc);
 if(result!=errSuccess){const int rollback=bag->DeleteItemPos(CONSLOT_DEFAULT,UINT8(slot),INT16(quote.count),ITEMLOG_EXCHANGE,Npc);if(rollback!=errSuccess)CRI("Scholar exact-slot rollback invariant failed role=%u slot=%d",role->GetObjID(),slot);return result;}
 bag->CheckWeight();return errSuccess;
}
constexpr int DailyQuests[5][2]={{10000212,10000213},{10000214,10000215},{10000216,10000217},{10000218,10000219},{10000235,10000236}};
void DailyMenu(CRole* role,CNpc* npc){auto& state=For(role,npc);state.tier=Tier(role);state.quote={};
 if(state.tier<0||state.tier>=5||role->GetLevel()<35+state.tier*5){Notice(role,npc,u8"当前尚未开放下一阶段游学委托，请先完成天赋苏醒并提升等级。");return;}
 state.page=1;Show(role,npc,Body(state.tier==4?700765:700753+state.tier));
}
bool Select(CRole* role,CNpc* npc,int option,int& result){
 if(!Matches(role,npc))return false;result=role->CanInteract(npc);if(result!=errSuccess)return true;
 auto& state=For(role,npc);
 if(option==RootOption){Show(role,npc,Root(role,npc));return true;}
 if(role->GetLevel()<30){Notice(role,npc,u8"请达到30级后再来探寻天赋之道。");return true;}
 if(state.quote.token&&option==state.quote.token){const auto quote=state.quote;state.quote={};state.page=0;
  if(CGameWorld::GetInstance().GetGameTick()-quote.issued>60000){Notice(role,npc,u8"本次兑换确认已过期，请重新选择。");return true;}
  const int day=int((CGameWorld::GetInstance().GetGameTime()+CGameWorld::GetInstance().GetTimeZone())/86400);
  if(quote.item==140006&&role->GetVariable(BoxDayVariable)==day){Notice(role,npc,u8"无相石礼包每日只可兑换1次，请明日再来。");return true;}
  const int code=quote.formula?role->GetItemBag()->Compose(quote.formula):Exchange(role,quote);result=code;
  if(code==errSuccess){if(quote.item==140006)role->SetVariable(BoxDayVariable,day);CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);Notice(role,npc,u8"兑换成功！");}
  else if(code==errItemNotEnoughMoneytype02)Notice(role,npc,u8"金币不足，本次没有扣款。");
  else if(code==errItemNotEnough)Notice(role,npc,u8"所需材料不足，本次没有扣除材料。");
  else if(code==errItemBagFull||code==errItemBagTooHeavy)Notice(role,npc,u8"包裹空间或负重不足，本次没有扣款。");
  else Notice(role,npc,u8"当前无法兑换，请检查交易状态、持有上限和物品配置。");return true;
 }
 if(option>=10000000){result=errNpcDialogTimeout;Notice(role,npc,u8"这笔兑换已处理或已失效，请重新选择。");return true;}
 if(option==ShopOption){Shop(role,npc);return true;}
 if(state.page==10&&(option==PreviousOption||option==NextOption)){Shop(role,npc,state.subpage+(option==NextOption?1:-1));return true;}
 if(state.page==10&&option>=BookOption+state.subpage*PageSize&&option<BookOption+(state.subpage+1)*PageSize&&option<BookOption+int(Books().size())){const auto& book=Books()[option-BookOption];Confirm(role,npc,book.item,1,book.gold);return true;}
 if(state.page==0&&option==1){DailyMenu(role,npc);return true;}
 if(state.page==0&&state.tier>=0&&option==3){const int day=int((CGameWorld::GetInstance().GetGameTime()+CGameWorld::GetInstance().GetTimeZone())/86400);if(role->GetVariable(BoxDayVariable)==day){Show(role,npc,Body(700747,1));return true;}state.page=3;state.quote={};Show(role,npc,Body(700748,20,1));return true;}
 if(state.page==0&&state.tier>=0&&option==4){state.page=4;state.quote={};Show(role,npc,Body(700751,20,0));return true;}
 if(state.page==0&&state.tier>=0&&option==MergeOption){state.page=30;state.quote={};Show(role,npc,Text(u8"合成无相石：<#SO:901110>3个碎裂的无相石和5万金币 →1个完整的无相石<#SO/><#SO:901111>3个完整的无相石和15万金币 →1个无瑕的无相石<#SO/><#SO:901000>返回<#SO/>"));return true;}
 if(state.page==30&&(option==CompoundOption||option==CompoundOption+1)){const int index=option-CompoundOption;Confirm(role,npc,140002+index,1,index?150000:50000,140001+index,3);For(role,npc).quote.formula=90649301+index;return true;}
 if(state.page==3&&option==1){Confirm(role,npc,140006,1,0,90226,20);return true;}
 if(state.page==4&&(option==1||option==2)){Confirm(role,npc,140005,option==1?1:10,0,90226,option==1?20:200);return true;}
 if(state.page==1&&(option==1||option==2)){state.page=option==1?11:12;const int tier=state.tier;Show(role,npc,Body(option==1?(tier==4?700766:700757+tier):(tier==4?700767:700761+tier),0,2));return true;}
 if((state.page==11||state.page==12)&&option==1){const int tier=Tier(role);if(tier<0||tier>=5||tier!=state.tier||role->GetLevel()<35+tier*5){Notice(role,npc,u8"当前天赋阶段已变化，请重新选择游学委托。");return true;}
  const int quest=DailyQuests[tier][state.page==11?0:1];auto& quests=role->GetQuestList();result=quests.CanAccept(quest,qatNpc,npc->GetObjID());
  if(result==errSuccess){result=quests.Accept(quest);if(result==errSuccess){CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);Notice(role,npc,u8"已接取游学委托，请按任务指引完成后回来交付。");return true;}}
  if(result==errQuestAlreadyAccepted)Notice(role,npc,u8"你正在进行这项委托，请完成后再来。");else if(result==errQuestAlreadyCompleted||result==errQuestMaxCompleted)Notice(role,npc,u8"这项委托今日次数已用完，请明日再来。");else Notice(role,npc,u8"暂时无法接取该委托，请检查等级、任务栏和任务配置。");return true;
 }
 Show(role,npc,Root(role,npc));return true;
}
} // namespace scholar
