// Client StringMap 991342-991348, 991358. Reputation thresholds reconstructed.
namespace isles {
const char* Root(CRole* r,CNpc* n){
 if(!r||!n||!n->GetNpcData()||!r->GetScene()||n->GetScene()!=r->GetScene())return nullptr;
 const int map=r->GetScene()->GetSceneTempID(),id=n->GetNpcData()->nTemplateID;
 if(map==104)switch(id){
 case 6233:return Text(u8"出海前备些日用品吧。<#UI:Shop>购买杂货<#UI/>");
 case 6308:return Text(u8"暮霞之渚的血肉怪物凶险，记得带足药水。<#UI:Shop>购买药品<#UI/>");
 case 6616:return Text(u8"这纯净水源的周围血肉怪物太多啦！勇士大人能帮我驱赶它们吗？");
 case 6621:return Text(u8"尊贵的勇士，您已经是我们原住民的贵宾了，看看我这里有什么需要的吗？<#UI:Shop>原住民威名兑换<#UI/><#SO:3>领取溶血祝福<#SO/><#SO:1>查询原住民威名等级<#SO/><#SO:2>传送暗潮秘岛(50000金币)<#SO/><#SO:4>传送洄梦台地(50000金币)<#SO/>");
 }
 if(map==105)switch(id){
 case 6775:return Text(u8"深入密林前先补充药品吧。<#UI:Shop>购买药品<#UI/>");
 case 6776:return Text(u8"远行所需的杂货，我这里都有。<#UI:Shop>购买杂货<#UI/>");
 case 6576:return Text(u8"此地有一颗被原住民奉为神树的大树，已在此地生长千年。<#INS:S96>关于群岛争锋<#INS/>");
 case 6577:return Text(u8"妖族遗民们想要成立染血之锋组织，使用妖力催化古树。<#INS:S96>关于群岛争锋<#INS/>");
 case 6578:return Text(u8"自然生态就是我们原住民的道，我们誓要保护我们的家园我们的神树。<#INS:S96>关于群岛争锋<#INS/>");
 case 6587:return Text(u8"你来啦，看到你在调查神树就知道总会有一天来找到我。<#INS:S96>关于群岛争锋<#INS/>");
 case 6588:return Text(u8"这树妖的汁液里蕴含的是丰富的赤月能量，难怪这古树最近如此狂躁。<#INS:S96>关于群岛争锋<#INS/>");
 }
 return nullptr;
}
bool Select(CRole* r,CNpc* n,int op,int& result){
 if(!Root(r,n)||n->GetNpcData()->nTemplateID!=6621)return false;
 result=r->CanInteract(n);if(result!=errSuccess)return true;
 const int rep=r->GetReputation().GetValue(19);
 const int rank=rep>=1001?4:rep>=501?3:rep>=101?2:rep>=11?1:0;
 if(op==1){
  const int steps[]={11,101,501,1001,0};
  char msg[256]{};
  snprintf(msg,sizeof(msg),Text(u8"您当前的威名值为：%d<br>威名等级为：%s<br>距离下一威名等级还差：%d"),rep,
   Text(rank==4?u8"一等尊者":rank==3?u8"二等尊者":rank==2?u8"三等尊者":rank?u8"四等尊者":u8"无名之辈"),rank==4?0:steps[rank]-rep);
  CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),msg);
 }else if(op==3){
  const int day=(CGameWorld::GetInstance().GetGameTime()+CGameWorld::GetInstance().GetTimeZone())/86400;
  if(!rank)Say(r,n,u8"你的原住民威名等级为：无名之辈，不能给你赐予祝福。");
  else if(r->GetVariable(1956)==day)Say(r,n,u8"今日已经领取过祝福啦！");
  else if(r->GetFirstAura(43341)||r->GetFirstAura(43342)||r->GetFirstAura(43343))Say(r,n,u8"溶血祝福仍在生效。");
  else{
   auto* a=CSpellConfig::GetInstance().FindAuraTemplate(43340+(std::min)(3,rank));
   if(a&&r->AppendAura(a,r,r->GetObjID(),nullptr,CONVERT_TIME(3600000),1,0,0)){
    r->SetVariable(1956,day);Say(r,n,u8"溶血祝福已生效，持续一小时。");
   }else Say(r,n,u8"暂时无法领取祝福。");
  }
 }else if(op==2||op==4){
  const Route route=op==2?Route{104,6621,2,108,50,50000,125376,16320,14560}:Route{104,6621,4,109,51,50000,126656,19776,4640};
  if(rank!=4)Say(r,n,op==2?u8"传送暗潮秘岛需要您的威名等级为：一等尊者。":u8"传送洄梦台地需要您的威名等级为：一等尊者。");
  else if(r->GetLevel()<route.level)Say(r,n,u8"当前等级不符合要求，暂时无法前往。");
  else if(r->GetItemBag()->GetMoney(MONEYTYPE_02)<route.gold)Say(r,n,u8"金币不足，无法传送。");
  else if(!Teleport(r,route))Say(r,n,u8"暂时无法传送到目的地，请稍后再试。");
  else r->GetItemBag()->SubMoney(MONEYTYPE_02,route.gold,MONEYLOG_TELEPORT_PLATFORM,0);
 }
 return true;
}
}
