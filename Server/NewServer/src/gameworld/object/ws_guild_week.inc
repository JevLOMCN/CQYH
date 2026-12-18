// WS quest.txt 10000381, 10000382, 10000387, 10000388.
// No starting NPC. Record successful activity events, then redeem at 6864.
namespace guild_week {
int Node(){return guild_events::Config().node;}
constexpr int Ledger=1949,Base=876400;
struct Task{int id,event;const char8_t* label;const char8_t* done;};
constexpr Task Tasks[]={
 {10000381,553,u8"公会祈祷一次",u8"持之以恒，水滴石穿！"},
 {10000382,554,u8"进入公会温泉一次",u8"看阁下气色不错，想必已经去过温泉了。"},
 {10000387,10078,u8"击杀一只公会妖兽",u8"阁下果然神勇，这份奖励就如约送你了！"},
 {10000388,559,u8"在莫公处洗练一次公会铭文",u8"看来阁下已经试过公会铭文洗练，望早日获得心仪的铭文！"}
};
int Week(){return (CalendarDay()+3)/7;}
int Flags(CRole* r){
    const int v=r->GetVariable(Ledger);
    return v/256==Week()?v%256:0;
}
bool Eligible(CRole* r,int map){
    return r&&r->GetScene()&&r->GetScene()->GetSceneTempID()==map&&r->GetLevel()>=30&&r->GetLevel()<=99&&
        r->GetGuildID()&&r->GetGuildID()==r->GetScene()->GetSceneID();
}
void Record(CRole* r,int event){
    if(!Eligible(r,event==554?228:127))return;
    for(int i=0;i<4;++i)if(Tasks[i].event==event){
        const int f=Flags(r);
        if(f&(1<<i))return;
        r->SetVariable(Ledger,Week()*256+(f|(1<<i)));
        return;
    }
}
void Died(CNpc* n,CRole* r){
    if(r&&n&&n->GetNpcData()&&n->GetNpcData()->nGroupID==10078&&n->GetScene()==r->GetScene()&&
        n->IsDead()&&!n->IsPet()&&!n->GetHostID())Record(r,10078);
}
void Rune(CRole* r){
    if(!Eligible(r,127))return;
    auto* n=CGameWorld::GetInstance().FindNpc(r->GetInteractNpc());
    if(n&&n->GetScene()==r->GetScene()&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==6898&&
        r->CanInteract(n)==errSuccess)Record(r,559);
}
bool Here(CRole* r,CNpc* n){
    return r&&n&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==6864&&n->GetScene()&&
        n->GetScene()==r->GetScene()&&n->GetScene()->GetSceneTempID()==127;
}
const char* Dialog(CRole* r,CNpc* n,std::string& out){
    if(!Here(r,n))return nullptr;
    if(!Eligible(r,127))return Text(u8"请达到30级后，前往自己公会的属地参与周常任务。");
    out=Text(u8"每周每项可领一次，奖励25万经验和一份公会周常任务奖。");
    const int f=Flags(r);
    for(int i=0;i<4;++i){
        out+=Text(u8"<br>");out+=Text(Tasks[i].label);
        if(f&(16<<i))out+=Text(u8"（已领取）");
        else if(f&(1<<i))out+="<#SO:"+std::to_string(Base+i)+">"+Text(u8"领取奖励<#SO/>");
        else out+=Text(u8"（未完成）");
    }
    return out.c_str();
}
bool Select(CRole* r,CNpc* n,int option,int& result){
    if(option<Base||option>=Base+4)return false;
    result=errNpcNotFound;
    if(!Here(r,n))return true;
    result=r->CanInteract(n);if(result!=errSuccess)return true;
    if(!Eligible(r,127)){Say(r,n,u8"请达到30级后在自己的公会属地领取。");return true;}
    const int i=option-Base,f=Flags(r);
    if(f&(16<<i)){Say(r,n,u8"本周已领取过这份奖励。");return true;}
    if(!(f&(1<<i))){Say(r,n,u8"尚未完成此项周常任务。");return true;}
    result=r->GetItemBag()->AddItem(1505009,1,ITEMLOG_QUEST_REWARD,Tasks[i].id,TRUE);
    if(result!=errSuccess)return true;
    r->SetVariable(Ledger,Week()*256+(f|(16<<i)));
    r->AddExp(250000,FALSE,FALSE);
    CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
    Say(r,n,Tasks[i].done);
    return true;
}
}
