namespace guild_home {
int Id(CRole* r,CNpc* n){
 if(!r||!n||!n->GetNpcData()||!r->GetScene()||n->GetScene()!=r->GetScene()||r->GetScene()->GetSceneTempID()!=127)return 0;
 return n->GetNpcData()->nTemplateID;
}
CGSGuild* Owner(CRole* r){
 if(!r->GetGuildID()||r->GetGuildID()!=r->GetScene()->GetSceneID())return nullptr;
 auto g=CGuildMgr::GetInstance().FindGuild(r->GetGuildID());
 return g&&g->GetMember(r->GetObjID())?g:nullptr;
}
const char* Dialog(CRole* r,CNpc* n,std::string& t){
 int id=Id(r,n);
 switch(id){
 case 6880:return Text(u8"我可以帮你离开公会属地。请问你想要去哪里？<#SO:876201>回到比奇<#SO/><#SO:876202>回到盟重<#SO/><#SO:876200>取消<#SO/>");
 case 6885:return Text(u8"公会战开始后，我可以带你进入主战场。<#SO:876203>进入主战场<#SO/><#SO:876201>回到比奇<#SO/><#SO:876202>回到盟重<#SO/>");
 case 6861:case 6909:case 6894:case 6881:case 6882:case 6728:break;
 default:if(id<6898||id>6903)return nullptr;
 }
 auto g=Owner(r);if(!g)return Text(u8"请回自己公会的属地办理。");
 if(id==6861)return Text(u8"<#D>经营好自己的公会属地才能将公会发展壮大。<#D/><#UI:GuildTerritory>管理属地<#UI/><#SO:876204>查看资源<#SO/>");
 if(id==6909)return Text(u8"我以龙家百年声誉向你保证，存入我库中的物品一样都不会丢失，你尽管放心。<#UI:GuildWarehouse>公会仓库<#UI/><#INS:S2>关于公会仓库<#INS/>");
 if(id==6728)return Text(u8"你有什么东西不便随身携带，就交给我来保管吧。<#UI:Warehouse>打开我的仓库<#UI/>");
 if(id==6894)return Text(u8"神坛重地，切勿嬉闹。<#INS:S3>关于公会属地<#INS/><#SO:876204>查看公会资源<#SO/>");
 if(id==6881)return Text(u8"战时资源捐献不获得公会贡献。<#SO:876210>捐献单种战时资源<#SO/><#SO:876215>捐献全部战时资源<#SO/><#INS:S32>关于公会资源捐献<#INS/>");
 if(id==6882)return Text(u8"捐献资源可以获得公会贡献。<#SO:876220>捐献单种资源<#SO/><#SO:876225>捐献全部资源<#SO/><#SO:876208>兑换公会材料<#SO/><#INS:S32>关于公会资源捐献<#INS/>");
 return Text(u8"将古老的魔法镌刻在你的武器上，这是我最擅长的事。<#UI:OpenWeaponSkill>铭文洗炼<#UI/><#INS:S29>关于公会铭文洗炼<#INS/>");
}
struct Pending{UINT32 guild,obj;int expires;};
std::map<UINT32,Pending> confirmations;
bool Select(CRole* r,CNpc* n,int option,int& result){
 if(option<876200||option>876229)return false;
 int id=Id(r,n),op=option-876200;result=errNpcNotFound;
 if(!id||r->CanInteract(n)!=errSuccess)return true;
 auto uid=r->GetObjID();auto& h=CCliMessageHandler::GetInstance();
 result=errSuccess;
 auto say=[&](const char8_t* msg){Say(r,n,msg);return true;};
 auto show=[&](const std::string& msg){h.DoOpenDialog(r,n->GetObjID(),msg.c_str());return true;};
 auto pending=confirmations.extract(uid);
 if(!op)return true;
 if(!ReadyForEntry(r))return say(u8"当前状态无法办理，请稍后再试。");
 auto jump=[&](int map,int instance,int x,int y){
  if(!CGameWorld::GetInstance().JumpTo(r,map,instance,x*POINT_PER_CM,y*POINT_PER_CM,10000*POINT_PER_CM,r->GetFaceDirection()))return say(u8"暂时无法传送。");
  return true;
 };
 if(id==6885||id==6880){
  if(op==1)return jump(143,0,62600,47900);
  if(op==2)return jump(147,0,39100,55300);
 }
 auto g=Owner(r);if(!g)return say(u8"请回自己公会的属地办理。");
 if(id==6885&&op==3){
  if(!g->IsWarTime())return say(u8"公会战还未开始。");
  return jump(127,g->GetID(),45000,35000);
 }
 static constexpr int attrs[]={GUILD_ATTR_HERB,GUILD_ATTR_WOOD,GUILD_ATTR_CRYSTAL,GUILD_ATTR_SILVER};
 const char8_t* names[]={u8"粮食",u8"木材",u8"石料",u8"铁料"};
 if((id==6894||id==6861)&&op==4){
  std::string v;
  for(int i=0;i<4;++i)v+=Text(names[i])+std::string(" ")+std::to_string(g->GetRes(attrs[i]))+"/"+std::to_string(g->GetMaxRes(attrs[i]))+"<br>";
  return show(v);
 }
 if(id==6882&&(op==8||op==9)){
  if(uid!=g->GetLeaderID())return say(u8"请由会长确认公会资金支出。");
  int now=guild_events::Now();
  if(op==8){
   std::erase_if(confirmations,[now](const auto& row){return row.second.expires<now;});
   confirmations[uid]={g->GetID(),n->GetObjID(),now+30};
   return say(u8"您将消耗25万公会资金兑换公会材料包（每种材料各25个），请确认。<#SO:876209>确定兑换<#SO/><#SO:876200>取消<#SO/>");
  }
  if(!pending||pending.mapped().obj!=n->GetObjID()||pending.mapped().guild!=g->GetID()||pending.mapped().expires<now)return say(u8"请重新确认兑换。");
  if(g->GetRes(GUILD_ATTR_MONEY)<250000)return say(u8"公会资金不足25万。");
  if(!h.DoMSNpcChangeGuildRes(uid,g->GetID(),1,GUILD_ATTR_MONEY,250000,876209,0))return say(u8"提交失败，请稍后重试。");
  return say(u8"兑换申请已提交，成功后材料包将通过邮件发放。");
 }
 bool war=id==6881;
 int k=op-(war?10:20);
 if((!war&&id!=6882)||k<0||k>5){result=errNpcNotFound;return true;}
 if(!k){
  std::string v=Text(war?u8"请选择战时资源。":u8"请选择捐献资源。");
  for(int i=0;i<4;++i)v+="<#SO:"+std::to_string(option+i+1)+Text(u8">捐献全部")+Text(names[i])+"<#SO/>";
  return show(v);
 }
 auto bag=r->GetItemBag();auto pos=g->GetMember(uid)->nPosition;
 int sum=0,counts[4]={};int first=war?120101:120001;
 for(int i=0;i<4;++i)if(k==5||k==i+1){
  counts[i]=bag->GetItemCount(first+i,FALSE);
  if(counts[i]<0||counts[i]*1000>g->GetMaxRes(attrs[i])-g->GetRes(attrs[i]))return say(u8"公会仓储空间不足，请先扩建或减少捐献数量。");
  sum+=counts[i]*1000;
 }
 if(!sum)return say(u8"背包中没有对应资源包。");
 auto& ledger=r->GetRoleGuildData();
 auto preview=ledger;
 if(preview.CalculateResLimit(pos,sum)!=sum)return say(u8"本次捐献超过今日剩余额度，请减少数量。");
 int done=0;
 for(int i=0;i<4;++i)if(counts[i]){
  int amount=counts[i]*1000;
  if(bag->DeleteItemId(first+i,counts[i],ITEMLOG_SCRIPT,FALSE,0)!=errSuccess)break;
  if(!h.DoMSGuildContribute(uid,attrs[i],amount)){
   bag->AddItem(first+i,counts[i],ITEMLOG_SCRIPT,0,true);break;
  }
  ledger.CalculateResLimit(pos,amount);
  if(!war)bag->AddMoney(MONEYTYPE_GUILD,amount/10,MONEYLOG_INVALID,0);
  done+=amount;
 }
 return show(Text(u8"已提交资源 ")+std::to_string(done)+Text(u8"，获得公会贡献 ")+std::to_string(war?0:done/10)+(done==sum?"":Text(u8"。部分资源未提交，请核对背包。")));
}
}
