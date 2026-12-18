// NPC 9658, client StringMap 991128, 991130-149 and 990725/6.
namespace Scholar {
using namespace cqyh::legend;
using std::string;
using std::to_string;
constexpr int Main=870000,Rewards=870001,Shop=870002,Progress=870003;
constexpr int thresholds[]={9000,15000,25000,40000,55000,70000};
struct Offer {int token,op,week,level,count;unsigned until;UINT64 session;CNpc* npc;};
static std::map<unsigned,Offer> offers;
static int next=871000;
bool Here(CRole* r,CNpc* n){
 if(!r||!n||!n->GetNpcData()||n->GetNpcData()->nTemplateID!=9658||
    !r->GetScene()||r->GetScene()!=n->GetScene())return false;
 int scene=r->GetScene()->GetSceneTempID();
 return scene==147||scene==143||scene==102;
}
string Link(int op,const string& label){return "<#SO:"+to_string(op)+">"+label+"<#SO/>";}
string Soul(int item){return Text(item==95001?u8"传奇之魂":u8"高级传奇之魂");}
const char* Open(CRole* r,string& out){
 offers.erase(r->GetObjID());
 if(r->GetLevel()<51)return Text(u8"<#Dft>阁下的等级尚不足51级，恐难以参透传奇之力的玄机，请多加努力吧。<#SO:870099>知道了<#SO/>");
 out=Text(u8"<#Dft>所有勇士等级达到51级后，即可在我这里根据每周挑战无相秘境的评分领取对应的奖励。<br>当前传奇之力 ");
 out+=to_string(Level(r))+Text(u8" 级<#SO:870001>领取每周评分奖励<#SO/><#SO:870002>兑换传奇之魂<#SO/><#SO:870003>激活与提升传奇之力<#SO/><#SO:870004>查看已激活属性<#SO/>");
 return out.c_str();
}
struct Part{UINT8 bag,slot;int count;};
struct Payment{
 std::vector<Part> parts;
 int Gather(CItemBag* bag,int lo,int hi,int maxCount){
  UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);int count=0;
  for(int c:{int(CONSLOT_DEFAULT),int(CONSLOT_RESOURCE)})
   for(int i=0;i<sizes[c]&&count<maxCount;++i){
    auto* m=bag->GetItem(UINT8(c),UINT8(i));if(!m)continue;
    auto& v=m->m_iteminfo;
    if(v.m_nTemplateID<lo||v.m_nTemplateID>hi||m->m_pTemplate->m_byDurType!=DURTYPE_STACK)continue;
    int n=(std::min)(maxCount-count,int(v.m_nCurDur));
    if(n>0){parts.push_back({UINT8(c),UINT8(i),n});count+=n;}
   }
  return count;
 }
 void Commit(CItemBag* bag){
  for(auto p:parts)for(int left=p.count;left>0;){
   const int n=(std::min)(left,32767);
   const int rc=bag->DeleteItemPos(p.bag,p.slot,INT16(n),ITEMLOG_EXCHANGE,9658);
   LOG_CHECK_ERROR(rc==errSuccess);left-=n;
  }
 }
};
// Preallocate both stacks before changing either balance. Only empty slots
// are used so a failed second insertion can roll back the first exactly.
bool Give(CRole* r,int normal,int advanced){
 auto* bag=r->GetItemBag();UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);
 int own[2]{},amount[2]{normal,advanced};INT64 weight=0;
 std::vector<int> slots;
 for(int c=0;c<CONSLOT_COUNT;++c)for(int i=0;i<sizes[c];++i){
  auto* it=bag->GetItem(UINT8(c),UINT8(i));
  if(!it){if(c==CONSLOT_DEFAULT&&i<SlotLimit)slots.push_back(i);continue;}
  int id=it->m_iteminfo.m_nTemplateID;
  if(id==95001||id==95002)own[id-95001]+=it->m_iteminfo.m_nCurDur;
  if(c==CONSLOT_DEFAULT)weight+=it->GetWeight();
 }
 const int required=(normal>0)+(advanced>0);if(!required||slots.size()<required)return false;
 auto& mgr=CItemMgr::GetInstance();Item* pending[2]{};int counts[2]{},n=0;
 auto cancel=[&](){for(auto* p:pending)if(p)mgr.DestroyItem(p);return false;};
 for(int i=0;i<2;++i)if(amount[i]){
  auto* data=GetItemData(95001+i);
  if(!data||data->m_byDurType!=DURTYPE_STACK||(data->m_nMaxOwn>0&&own[i]+amount[i]>data->m_nMaxOwn))return cancel();
  auto* item=mgr.GenerateItem(data,amount[i]);if(!item)return cancel();
  item->m_iteminfo.m_byBindType=BINDTYPE_BINDED;pending[n]=item;counts[n++]=amount[i];weight+=item->GetWeight();
 }
 if(weight>r->GetAttr(catBagWeightLmt))return cancel();
 for(int i=0;i<n;++i){
  if(bag->AddItemToDefaultCon(pending[i],CONSLOT_DEFAULT,UINT8(slots[i]),ITEMLOG_EXCHANGE)!=errSuccess){
   for(int j=0;j<i;++j){int rc=bag->DeleteItemPos(CONSLOT_DEFAULT,UINT8(slots[j]),INT16(counts[j]),ITEMLOG_EXCHANGE,9658);LOG_CHECK_ERROR(rc==errSuccess);}
   return cancel();
  }
  pending[i]=nullptr;
 }
 return true;
}
int Select(CRole* r,CNpc* npc,int op){
 if(!Here(r,npc)||r->CanInteract(npc)!=errSuccess)return errNpcNotFound;

 auto& h=CCliMessageHandler::GetInstance();auto* bag=r->GetItemBag();
 string back=Link(Main,Text(u8"返回神秘学者"));
 auto show=[&](string s){const string dialog=string("<#Dft>")+s;
  const bool sent=h.DoOpenDialog(r,npc->GetObjID(),dialog.c_str())!=FALSE;
  INF("Scholar dialog option=%d bytes=%u sent=%d",op,unsigned(dialog.size()),int(sent));
  if(!sent)return int(errItemCannotUse);
  return int(errSuccess);};
 auto fail=[&](string s){return show(s+back);};
 auto save=[&](string s){h.DoSaveRole(r,FALSE);return show(s+back);};
 if(unsigned(r->GetClass())>=7||!bag)return fail(Text(u8"角色数据尚未就绪，请稍后再试。"));
 const int level=Level(r),week=(CalendarDay()+3)/7;
 const bool current=r->GetVariable(WeekSlot)==week;
 int mask=current?r->GetVariable(ClaimSlot)&63:0;
 int used=current?r->GetVariable(ExchangeSlot):0;
 auto ledger=[&](){r->SetVariable(WeekSlot,week);r->SetVariable(ClaimSlot,mask);r->SetVariable(ExchangeSlot,used);};
 auto now=CGameWorld::GetInstance().GetGameTime();
 auto who=r->GetObjID();
 if(offers.size()>256){for(auto i=offers.begin();i!=offers.end();)if(i->second.until<=now)i=offers.erase(i);else ++i;}
 Offer q{};auto iter=offers.find(who);if(iter!=offers.end()){q=iter->second;offers.erase(iter);}
 if(op==870099)return errSuccess;
 if(op==Main||r->GetLevel()<51){string s;h.DoOpenDialog(r,npc->GetObjID(),Open(r,s));return errSuccess;}
 bool confirm=op>=871000;
 if(confirm){
  if(q.token!=op||q.until<=now||q.npc!=npc||q.session!=r->GetSessionID()||q.week!=week||q.level!=level)
   return fail(Text(u8"确认已过期，请重新选择。"));
  op=q.op;
 }
 // Preview is read-only. Inventory, exchange and reward changes retain the original state checks.
 const bool readOnly=!confirm&&(op==Progress||op==Shop||op==Rewards||op==870004||op==870005||op==870020||op==870021);
 if(!readOnly&&!ReadyForEntry(r))return fail(Text(u8"当前状态无法操作，请结束施法、摆摊或交易后重试。"));
 auto ask=[&](string msg,int count=0){
  if(next>=874000)next=871000;
  int token=next++;offers[who]={token,op,week,level,count,now+60,r->GetSessionID(),npc};
  return show(msg+Link(token,Text(op==Progress?(level?u8"确认提升":u8"确认激活"):u8"确认"))+back);
 };
 auto noRoom=[&](){return fail(Text(u8"请检查背包空格、负重与物品持有上限。未扣除材料或领取次数。"));};
 if(op==Rewards||(op>=870011&&op<=870016)||op==870019){
  auto& board=ReadBoard(week);auto it=board.find(who);int score=it==board.end()?0:it->second.points;
  string menu=Text(u8"本周您达成的无相秘境最高评分为：")+to_string(score)+Text(u8"分。每档奖励每周只可领取1次。");
  menu+=Link(870019,Text(u8"领取所有奖励"));
  int take=0,amount[2]{};
  for(int i=0;i<6;++i){
   bool got=(mask&(1<<i))!=0,met=score>=thresholds[i];
   string label=to_string(thresholds[i])+Text(u8" 分：")+Soul(i<4?95001:95002)+Text(u8" ×1");
   if(got||!met)menu+="<br>"+label+Text(got?u8"（已领）":u8"（未达成）");
   else menu+=Link(870011+i,label);
   if(!got&&met&&(op==870019||op==870011+i)){take|=1<<i;++amount[i>=4];}
  }
  if(op==Rewards)return show(menu+back);
  if(!take)return fail(Text(u8"当前没有符合条件且尚未领取的奖励。"));
  if(!Give(r,amount[0],amount[1]))return noRoom();
  mask|=take;ledger();
  return save(Text(u8"领取奖励成功！传奇之魂 ×")+to_string(amount[0])+Text(u8"，高级传奇之魂 ×")+to_string(amount[1])+Link(Rewards,Text(u8"查看本周奖励")));
 }
 if(op==870004||op==870005){
  int power=0;string msg=Text(u8"已激活 ")+to_string(level)+Text(u8" 阶，同级额外击退概率 +")+to_string(level)+"%";
  int index=0;
  cqyh::legend::Each(r,[&](const auto& a){power+=a.power;++index;if((op==870004&&index<=10)||(op==870005&&index>10))msg+="<br>"+to_string(index)+". "+Text(a.tip);});
  msg+=Text(u8"<br>累计战力 +")+to_string(power);
  if(level>10)msg+=Link(op==870004?870005:870004,Text(op==870004?u8"查看11至20阶":u8"查看1至10阶"));
  return show(msg+Link(Progress,Text(u8"查看下一阶"))+back);
 }
 Payment pay;
 if(op==Progress){
  if(level>=20)return fail(Text(u8"传奇之力已达20阶。"));
  auto& a=rules[r->GetClass()][level];
  const int need=Required(level+1);
  const int held=pay.Gather(bag,a.item,a.item,a.cost);
  string msg=Text(u8"传奇之力第")+to_string(level+1)+Text(u8"阶，需角色")+to_string(need)+Text(u8"级。<br>")+Text(a.tip)
    +Text(u8"<br>战力增加 ")+to_string(a.power)+Text(u8"<br>所需")+Soul(a.item)+Text(u8"：")+to_string(held)+"/"+to_string(a.cost);
  if(r->GetLevel()<need)return fail(msg+Text(u8"<br>角色等级不足。"));
  if(held<a.cost)return show(msg+Text(u8"<br>材料不足。")+Link(Shop,Text(u8"兑换传奇之魂"))+back);
  if(!confirm)return ask(msg);
  pay.Commit(bag);r->SetVariable(LevelSlot,level+1);cqyh::appearance::LegendChanged(r);
  return save(Text(u8"传奇之力已提升至 ")+to_string(level+1)+Text(u8" 阶。")+Link(Progress,Text(u8"继续提升")));
 }
 if(op==Shop)return show(Text(u8"灵符与经验兑换本周已用 ")+to_string(used)+"/"+to_string(WeeklyLimit)+
  Text(u8" 个。<#SO:870020>兑换传奇之魂（消耗灵符）<#SO/><#SO:870021>兑换传奇之魂（消耗角色经验）<#SO/><#SO:870022>3张51至60级传奇之证换1个传奇之魂<#SO/><#SO:870023>3张61至70级传奇之证换1个高级传奇之魂<#SO/><#SO:870024>传奇之证兑换经验<#SO/>")+back);
 if(op==870020||op==870021){
  bool exp=op==870021;
  return show(string(Text(u8"请选择您要兑换的方式。"))+Link(exp?870032:870030,Text(exp?u8"1个（2000万角色经验）":u8"1个（200灵符）"))+
   Link(exp?870033:870031,Text(exp?u8"5个（1亿角色经验）":u8"5个（1000灵符）"))+back);
 }
 if(op>=870030&&op<=870033){
  int count=op%2?5:1;bool exp=op>=870032;int cost=(exp?20000000:200)*count;
  if(used<0||used+count>WeeklyLimit)return fail(Text(u8"本周剩余可兑换的传奇之魂不足。"));
  if(!confirm)return ask(Text(u8"消耗 ")+to_string(cost)+Text(exp?u8" 角色经验兑换传奇之魂 ×":u8" 灵符兑换传奇之魂 ×")+to_string(count));
  if(exp&&r->GetExp()<UINT32(cost))return fail(Text(u8"当前角色经验不足。"));
  if(!exp&&pay.Gather(bag,90226,90226,cost)!=cost)return fail(Text(u8"灵符不足。"));
  if(!Give(r,count,0))return noRoom();
  if(exp)r->SubExp(cost);else pay.Commit(bag);
  used+=count;ledger();return save(Text(u8"兑换成功！传奇之魂 ×")+to_string(count));
 }
 if(op==870022||op==870023){
  bool high=op==870023;
  if(!confirm)return ask(string(Text(high?u8"消耗3张61至70级传奇之证，兑换1个高级传奇之魂。":u8"消耗3张51至60级传奇之证，兑换1个传奇之魂。")));
  if(pay.Gather(bag,high?95061:95051,high?95070:95060,3)<3)return fail(Text(u8"所需的传奇之证不足。"));
  if(!Give(r,!high,high))return noRoom();
  pay.Commit(bag);return save(Text(u8"兑换成功！"));
 }
 if(op==870024){
  int count=pay.Gather(bag,95051,95070,INT_MAX);
  if(!count)return fail(Text(u8"您身上并没有传奇之证。"));
  INT64 amount=INT64(count)*150000;
  auto* currentLevel=CDataManager<ROLE_LEVEL_DATA>::GetInstance().GetData(r->GetLevel());
  if(!currentLevel||amount>INT_MAX||
     (r->GetLevel()>=g_GWConfig.nLevelLimit&&INT64(r->GetExp())+amount>currentLevel->m_nMaxExp))return fail(Text(u8"经验将超出上限，请先减少携带的传奇之证。"));
  if(!confirm)return ask(Text(u8"以每张15万经验回收全部 ")+to_string(count)+Text(u8" 张传奇之证，共 ")+to_string(amount)+Text(u8" 经验。"),count);
  if(q.count!=count)return fail(Text(u8"传奇之证数量已变化，请重新确认。"));
  UINT32 before=r->GetExp();int oldLevel=r->GetLevel();
  r->AddExp(amount,FALSE,FALSE);
  if(r->GetLevel()==oldLevel&&r->GetExp()<=before)return fail(Text(u8"当前无法增加经验，传奇之证已保留。"));
  pay.Commit(bag);return save(Text(u8"传奇之证已回收。"));
 }
 return errItemCannotUse;
}
}

