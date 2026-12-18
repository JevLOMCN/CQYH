// MirGd01, StringMap_green 50717-50736 and 50172.
namespace guild_beast {
struct Encounter {UINT32 oid;int ends,rank,cheers;};
struct Quote {UINT32 guild,npc;int end,rank;};
static std::map<UINT32,Encounter> fights;
static std::map<UINT32,Quote> quotes;
static int Week(){return (CalendarDay()+3)/7;}
static int Kind(CRole* r,CNpc* n){
 if(!r||!n||!n->GetNpcData()||!r->GetScene()||r->GetScene()!=n->GetScene()||r->GetScene()->GetSceneTempID()!=127)return 0;
 int id=n->GetNpcData()->nTemplateID;
 return id==6904||id==6863?id:0;
}
static int Level(CGSGuild* g){return (std::min)(int(g->GetLevel()),guild_events::Config().node);}
static CNpc* Current(CScene* s){
 auto it=fights.find(s->GetSceneID());
 if(it==fights.end()||it->second.ends<=guild_events::Now())return nullptr;
 auto* n=CGameWorld::GetInstance().FindNpc(it->second.oid);
 return n&&n->GetScene()==s&&!n->IsDead()&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==5331+(it->second.rank-1)%5?n:nullptr;
}
void Tick(CScene* s){
 if(!s||s->GetSceneTempID()!=127)return;
 auto gid=s->GetSceneID();
 auto* g=CGuildMgr::GetInstance().FindGuild(gid);
 if(!g)return;
 int end=g->GetVariable(108),rank=g->GetVariable(233),now=guild_events::Now();
 if(end<=now||g->GetVariable(234)==end){fights.erase(gid);return;}
 if(rank<1||rank>10||Current(s))return;
 auto i=fights.find(gid);
 if(i!=fights.end()&&i->second.ends==end&&!i->second.oid)return;
 int lv=(rank-1)%5+1;
 auto* boss=s->SpawnNpc(5330+lv,lv<4?120389632:120520704,75825152,lv==1?9026628:lv==2?9075759:9029766,0,0,nullptr);
 if(!boss)return;
 if(rank>5){
    auto& a=boss->GetAttrList();
    for(int k:{catMaxHp,catPhyAtk,catMaxPhyAtk,catMagAtk,catMaxMagAtk})
        a.AddAttrBase(boss,k,a.ForceGetAttr(k)/(k==catMaxHp?1:2));
    boss->SetHp(a.ForceGetAttr(catMaxHp));
 }
 boss->SetGenerateDrop(TRUE);
 s->AddNpcLiveTimer(boss->GetObjID(),end);
 fights[gid]={boss->GetObjID(),end,rank,0};
}
void Died(CNpc* n,CRole* killer){
 if(!n||!n->GetScene()||n->GetScene()->GetSceneTempID()!=127||!n->IsDead()||n->GetHp()>0)return;
 auto* s=n->GetScene();auto gid=s->GetSceneID();auto i=fights.find(gid);
 if(i==fights.end()||i->second.oid!=n->GetObjID()||i->second.ends<=guild_events::Now())return;
 auto& f=i->second;f.oid=0;
 auto& h=CCliMessageHandler::GetInstance();
 h.DoMSNpcChangeGuildRes(0,gid,1,2,f.ends,876399,0);
 if(!killer||killer->GetGuildID()!=gid||killer->GetScene()!=s)return;
 auto credit=[&](CRole* r)->BOOL{
    if(!guild_events::Home(r)||r->GetDistance3D(n)>INT64(2304*POINT_PER_CM)*(2304*POINT_PER_CM))return TRUE;
    int progress=Week()*100+f.rank;
    if(r->GetVariable(1887)<progress){
        r->SetVariable(1887,progress);h.DoSaveRole(r,FALSE);
        r->Say(r->GetObjID(),cltTvShow,Text(u8"已击退公会妖兽，可向司巫领取本周奖励。"));
    }
    return TRUE;
 };
 s->TraverseRole(credit);
}
const char* Dialog(CRole* r,CNpc* n,std::string& storage){
 int id=Kind(r,n);if(!id)return nullptr;
 if(!guild_events::Home(r))return Text(u8"请达到20级后前往自己公会的属地参加。");
 if(id==6863)return Text(u8"阁下是否需要鼓舞提高公会成员士气，增加对公会妖兽造成的伤害？<#SO:876301>返回公会属地<#SO/><#SO:876302>鼓舞（10000金币）<#SO/>");
 return Text(u8"每日12点至23点会长、副会长均可召唤妖兽至修炼场供公会成员演练！召唤成功后两小时内请尽快击退。<#SO:876303>进行召唤（每周一次）<#SO/><#SO:876304>进入公会修炼场<#SO/><#SO:876305>兑换妖兽残卷礼包<#SO/><#SO:876306>领取公会妖兽活动奖励（每周1次）<#SO/>");
}
bool Select(CRole* r,CNpc* n,int option,int& result){
 if(option<876300||option>=876400)return false;
 int op=option-876300,id=Kind(r,n);result=errNpcNotFound;
 if(!id||r->CanInteract(n)!=errSuccess||!ReadyForEntry(r))return true;
 auto* g=guild_events::Home(r);if(!g)return true;
 auto* bag=r->GetItemBag();auto& h=CCliMessageHandler::GetInstance();
 auto say=[&](const char8_t* p){Say(r,n,p);return true;};
 auto show=[&](std::string p){h.DoOpenDialog(r,n->GetObjID(),p.c_str());return true;};
 int now=guild_events::Now();auto* s=r->GetScene();auto uid=r->GetObjID();result=errSuccess;
 if(id==6863){
    if(op==1){if(!guild_events::Jump(r,false))return say(u8"暂时无法返回。");return true;}
    if(op!=2){result=errNpcNotFound;return true;}
    auto* npc=Current(s);if(!npc)return say(u8"请在召唤公会妖兽后再来寻老夫吧。");
    auto& f=fights.at(g->GetID());
    if(f.cheers>=5)return say(u8"当前已至最大鼓舞效果。");
    if(bag->GetMoney(MONEYTYPE_02)<10000||bag->SubMoney(MONEYTYPE_02,10000,MONEYLOG_QUEST_REWARD,id)!=errSuccess)return say(u8"金币不足。");
    auto& a=npc->GetAttrList();
    for(int k:{catPhyDef,catMaxPhyDef,catMagDef,catMaxMagDef})a.AddAttrBase(npc,k,-(std::max)(0,a.ForceGetAttr(k)/10));
    ++f.cheers;return say(u8"鼓舞成功，妖兽的物防与魔防降低了。");
 }
 if(op==4){
    if(!Current(s))return say(u8"公会妖兽活动当前未开启，无法进入修炼场。");
    if(!r->JumpTo(121962496,75956224,9029766,r->GetFaceDirection()))return say(u8"暂时无法前往修炼场。");
    return true;
 }
 if(op==5)return say(u8"你可以拿1个妖兽秘卷跟我兑换1个妖兽残卷礼包，是否确认兑换？<#SO:876307>确认兑换奖励<#SO/>");
 if(op==7){
    if(!bag->GetItemCount(91114))return say(u8"缺少妖兽秘卷。");
    if(!bag->GetFreeSlots(CONSLOT_DEFAULT)||bag->AddItem(1500351,1,ITEMLOG_EXCHANGE,id,TRUE)!=errSuccess)return say(u8"请检查背包空间。");
    if(bag->DeleteItemId(91114,1,ITEMLOG_EXCHANGE,FALSE,id)!=errSuccess){
        bag->DeleteItemId(1500351,1,ITEMLOG_EXCHANGE,FALSE,id);return say(u8"兑换失败。");
    }
    h.DoSaveRole(r,FALSE);return say(u8"已获得妖兽残卷礼包。");
 }
 if(op==6||op==8){
    int score=r->GetVariable(1887),rank=score%100;
    if(r->GetVariable(1888)==Week())return say(u8"您已领取本周奖励，请下周再来。");
    if(score/100!=Week()||rank<1||rank>10)return say(u8"本周尚未参与击退公会妖兽。");
    int lv=(rank-1)%5;
    if(op==6)return show(std::string(Text(u8"本周参与击退的最高妖兽为"))+std::to_string(lv+1)+Text(rank>5?u8"级困难":u8"级普通")+Text(u8"。奖励直接发放到角色。<#SO:876308>领取本周奖励<#SO/>"));
    constexpr int xp[]={40,60,100,150,200},silver[]={1,2,5,10,20};
    constexpr int shard[]={0,0,2,5,10,5,10,0,0,0},stone[]={0,0,0,0,1,0,1,3,5,10},packs[]={0,0,0,0,0,30,40,50,60,80};
    int cash=silver[lv]*10000;
    if(bag->GetMoney(MONEYTYPE_01)>MAX_MONEY-cash)return say(u8"银币已接近上限。");
    int items[]={140001,140002,120001,120002,120003,120004},counts[]={shard[rank-1],stone[rank-1],0,0,0,0};
    for(int j=0;j<packs[rank-1];++j)++counts[2+g_Random(4)];
    int need=0;for(int v:counts)if(v)++need;
    if(bag->GetFreeSlots(CONSLOT_DEFAULT)<unsigned(need))return say(u8"请整理背包后再来。");
    int i=0;
    for(;i<6;++i)if(counts[i]&&bag->AddItem(items[i],counts[i],ITEMLOG_QUEST_REWARD,id,TRUE)!=errSuccess)break;
    if(i!=6||bag->AddMoney(MONEYTYPE_01,cash,MONEYLOG_QUEST_REWARD,id)!=errSuccess){
        while(i-->0)if(counts[i])bag->DeleteItemId(items[i],counts[i],ITEMLOG_QUEST_REWARD,FALSE,id);
        return say(u8"奖励未能发放，请整理背包。");
    }
    r->SetVariable(1888,Week());r->AddExp(xp[lv]*(rank>5?20000:10000),FALSE,FALSE);h.DoSaveRole(r,FALSE);
    return say(u8"公会妖兽本周奖励已领取。");
 }
 if(op==3||op==10||op==11||op==20||op==21){
    if(!guild_events::Leader(r,g))return say(u8"请会长或副会长进行召唤。");
    int sec=int((INT64(now)+CGameWorld::GetInstance().GetTimeZone())%86400);
    if(sec<43200||sec>=82800)return say(u8"请每日12点至23点再来。");
    if(g->GetVariable(232)==Week()||g->GetVariable(108)>now)return say(u8"本周已经召唤过妖兽了。");
    int lv=Level(g);if(lv<1||lv>5)return say(u8"当前无法召唤。");
    if(op==3)return show(std::string(Text(u8"当前可召唤"))+std::to_string(lv)+Text(u8"级妖兽。<#SO:876310>普通召唤<#SO/><#SO:876311>困难召唤<#SO/>"));
    int mult=op%2?3:1,rank=lv+(op%2?5:0);
    if(op<20){
        int m=(lv+1)*10000*mult;
        char b[512];snprintf(b,sizeof b,Text(u8"确认消耗%d公会资金、%d粮食、%d木材、%d石料、%d铁矿？<#SO:%d>确认开启<#SO/>"),(lv+2)*40000*mult,m,m*2,m*2,m,876310+op);
        quotes[uid]={g->GetID(),n->GetObjID(),now+30,rank};return show(b);
    }
    auto q=quotes.extract(uid);
    if(!q||q.mapped().guild!=g->GetID()||q.mapped().npc!=n->GetObjID()||q.mapped().end<=now||q.mapped().rank!=rank)return say(u8"请重新确认召唤费用。");
    if(!h.DoMSNpcChangeGuildRes(uid,g->GetID(),op==21?2:1,2,lv,876300,0))return say(u8"提交失败，请稍后再试。");
    return say(u8"已提交召唤申请，待公会确认资源后即可进入修炼场。");
 }
 result=errNpcNotFound;return true;
}
}
