// 古墓封灵. Included in ws_rift_host.inc, world thread only.
namespace tomb {
constexpr int Coffin=6418, Stone=1500717, Box=1500716, Ledger=1954;
struct Policy {int rate[3]{},drop=0,xp=0,hour=24;};
const Policy& Rules(){
    static const Policy p=[]{
        std::ifstream f("commonconfig/setting/ws_tomb.txt");
        std::string header;
        Policy v;
        if(!std::getline(f,header)||header!="# WS_TOMB_V1"||
           !(f>>v.rate[0]>>v.rate[1]>>v.rate[2]>>v.drop>>v.xp>>v.hour))return Policy{};
        f>>std::ws;
        if(!f.eof()||v.xp<1||v.xp>10000000||v.hour<0||v.hour>23||v.drop<0||v.drop>100)return Policy{};
        for(int pct:v.rate)if(pct<0||pct>100)return Policy{};
        return v;
    }();
    return p;
}
bool Open(){
    auto& w=CGameWorld::GetInstance();
    return (INT64(w.GetGameTime())+w.GetTimeZone())%86400>=Rules().hour*3600;
}
int Energy(CRole* r){
    int raw=r->GetVariable(Ledger);
    return raw/16==CalendarDay()?raw%16:0;
}
struct Quote{UINT32 session,npc;int method,day;INT64 until;};
std::map<UINT32,Quote> choices;
std::map<UINT32,INT64> cooldown;
bool Match(CRole* r,CNpc* n){
    return r&&n&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==Coffin&&
      r->GetScene()&&r->GetScene()==n->GetScene()&&r->GetScene()->GetSceneTempID()==112;
}
const char* Block(CRole* r,CNpc* n){
    if(!Open())return Text(u8"兽人古椁尚未苏醒，请在每日活动时间再来。");
    if(r->GetLevel()<45)return Text(u8"请达到45级再尝试封灵。");
    if(!ReadyForEntry(r))return Text(u8"当前状态不能开启古椁。");
    if(Energy(r)>=10)return Text(u8"阁下今日在启棺时已耗去太多原神，若再继续恐将被棺中恶灵侵噬……");
    auto it=cooldown.find(n->GetObjID());
    if(it!=cooldown.end()&&it->second>CGameWorld::GetInstance().GetGameFrame())return Text(u8"古椁的灵力尚未恢复，请稍后再试。");
    if(!r->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT))return Text(u8"阁下的背包似乎已满，若从此棺开出宝物岂不可惜，不如先做整理？");
    return nullptr;
}
const char* Dialog(CRole* r,CNpc* n,std::string& text){
    if(!Match(r,n))return nullptr;
    choices.erase(r->GetObjID());
    if(auto* reason=Block(r,n))return reason;
    char buf[640];
    snprintf(buf,sizeof(buf),Text(u8"<#Dft>灵能澎湃的古代棺椁，内里似乎藏有秘宝。<br>此物易受外部灵能扰动，若是灵能旺盛之人，恐怕无法如愿取得其中宝物。（当前自身灵能：%d/10）<br>是否将其打开一探？<#SO:870601>谨慎开启<#SO/><#SO:870602>蛮力破坏<#SO/><#SO:870603>使用封灵石镇压<#SO/>"),Energy(r));
    text=buf;return text.c_str();
}
bool Buff(CRole* r,int id,int ms){
    auto* t=CSpellConfig::GetInstance().FindAuraTemplate(id);
    if(!t)return false;
    int layers=1;
    if(auto* old=r->GetFirstAura(id)){
        if(id==2599)layers=2;
        r->RemoveAura(old,FALSE);
    }
    if(!r->AppendAura(t,r,r->GetObjID(),nullptr,CONVERT_TIME(ms),layers,0,0))return false;
    if(id!=2600)cqyh::appearance::LegendChanged(r);
    return true;
}
void Award(CRole* r,CNpc* n){
    const int kind=g_Random(3);
    if(kind==2&&r->GetItemBag()->AddItem(Box,1,ITEMLOG_QUEST_REWARD,Coffin,TRUE)==errSuccess){
        Say(r,n,u8"古椁中烟雾散尽，灵力尽数封存进了一个匣子。获得道具：【封灵匣】");return;
    }
    if(kind==1){
        const int i=g_Random(4);
        static constexpr const char8_t* names[]={u8"灵能之血",u8"灵能之甲",u8"灵能之胄",u8"封灵之力"};
        if(Buff(r,2596+i,600000)){
            char buf[256];snprintf(buf,sizeof(buf),Text(u8"古椁灵力转化为守护灵能。获得增益：【%s】"),Text(names[i]));
            CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),buf);return;
        }
    }
    // A grant error still pays the XP reward, never reroll a consumed stone.
    r->AddExp(Rules().xp,FALSE,FALSE);
    char buf[256];snprintf(buf,sizeof(buf),Text(u8"古椁中的灵力逸散了，你感觉得到了历练。获得经验值：%d"),Rules().xp);
    CCliMessageHandler::GetInstance().DoOpenDialog(r,n->GetObjID(),buf);
}
bool Select(CRole* r,CNpc* n,int option,int& result){
    if(option<870600||option>870699)return false;
    result=errNpcNotFound;
    if(!Match(r,n)||r->CanInteract(n)!=errSuccess)return true;
    auto prev=choices.extract(r->GetObjID());
    result=errSuccess;
    if(option==870600)return true;
    auto& handler=CCliMessageHandler::GetInstance();
    if(auto* why=Block(r,n)){handler.DoOpenDialog(r,n->GetObjID(),why);return true;}
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    const int op=option-870601;
    if(op>=0&&op<3){
        choices.emplace(r->GetObjID(),Quote{r->GetSessionID(),n->GetObjID(),op,CalendarDay(),now+GAME_FPS*30});
        const char* desc=Text(op==0?u8"谨慎开启，失败不增加灵能，但会受到10秒持续伤害。":
            op==1?u8"蛮力破坏，失败增加1点灵能，并受到20秒持续伤害。":u8"封灵石镇压，每次消耗【封灵石】x1，失败不增加灵能且不受伤害。");
        char buf[512];snprintf(buf,sizeof(buf),Text(u8"<#Dft>%s<br>是否确认要开启？（预计成功率：%d%%）<#SO:%d>确认开启<#SO/><#SO:870600>我再考虑一下<#SO/>"),desc,Rules().rate[op],870611+op);
        handler.DoOpenDialog(r,n->GetObjID(),buf);return true;
    }
    if(prev.empty())return true;
    const auto& q=prev.mapped();
    if(q.session!=r->GetSessionID()||q.npc!=n->GetObjID()||q.day!=CalendarDay()||q.method+10!=op||now>=q.until)return true;
    if(q.method==2&&r->GetItemBag()->DeleteItemId(Stone,1,ITEMLOG_QUEST_REWARD,FALSE,Coffin)!=errSuccess){
        Say(r,n,u8"你的身上似乎并没有【封灵石】");return true;
    }
    bool ok=g_Random(100)<Rules().rate[q.method];
    cooldown[n->GetObjID()]=now+GAME_FPS*(ok?60:5);
    std::erase_if(choices,[n](const auto& p){return p.second.npc==n->GetObjID();});
    if(ok||q.method==1)r->SetVariable(Ledger,CalendarDay()*16+Energy(r)+1);
    if(ok)Award(r,n);
    else{
        if(q.method!=2)Buff(r,2600,q.method==0?10000:20000);
        Say(r,n,q.method==0?u8"石棺缓缓开裂，一股阴气渗出，你似乎被什么东西附身了……":
          q.method==1?u8"棺椁被毁！你的脑中开始悬晃起瘆人的杂音，那东西似乎随时会把你撕裂……":u8"棺盖无声息地滑落了，似乎有什么东西想要扑向你，但又被封灵石逼退了。");
    }
    LOG_CHECK_ERROR(handler.DoSaveRole(r,FALSE));return true;
}
// Some runtime versions leave the SCN medium group inactive. Match living
// native spawns first. Only remove our own temporary replicas on closure.
void Reconcile(CScene* scene,INT64 now){
    static constexpr int points[][2]={
        {116544,30784},{127168,22208},{129600,21696},{128960,18368},{126912,19776},
        {125888,17856},{137024,28608},{138304,25280},{135616,24640},{132800,24512},
        {134208,22464},{145856,34496},{120128,38464},{142016,38336},{143936,34752},
        {141888,35648},{143552,32448},{124736,41408},{120640,36032},{124224,38720},
        {122816,40896},{120256,25664},{116672,28736},{117184,26688},{114752,29504}
    };
    struct State {INT64 next=0;UINT32 ids[25]{};};
    static std::map<UINT64,State> pending;
    auto& world=CGameWorld::GetInstance();
    const auto key=Instance(scene);
    if(!Open()){
        auto old=pending.extract(key);
        if(!old.empty())for(auto id:old.mapped().ids)if(id)if(auto* n=world.FindNpc(id))
            if(n->GetScene()==scene&&n->GetNpcData()&&n->GetNpcData()->nTemplateID==Coffin&&!n->IsDeleteSelf())n->DeleteSelf();
        return;
    }
    auto& state=pending[key];
    if(now<state.next)return;
    state.next=now+GAME_FPS*30;
    bool native[25]{};
    CNpc* temporary[25]{};
    auto visit=[&](UINT32,CNpc* n)->BOOL{
        if(n->GetScene()!=scene||!n->GetNpcData()||n->GetNpcData()->nTemplateID!=Coffin||n->IsDead()||n->IsDeleteSelf())return TRUE;
        for(int i=0;i<25;++i){
            auto dx=n->GetX()/POINT_PER_CM-points[i][0],dy=n->GetY()/POINT_PER_CM-points[i][1];
            if(dx*dx+dy*dy>384*384)continue;
            if(n->GetObjID()==state.ids[i])temporary[i]=n;
            else native[i]=true;
            break;
        }
        return TRUE;
    };
    world.TraverseNpc(visit);
    for(int i=0;i<25;++i){
        if(native[i]){
            if(temporary[i])temporary[i]->DeleteSelf();
            state.ids[i]=0;continue;
        }
        if(temporary[i])continue;
        auto* n=scene->SpawnNpc(Coffin,points[i][0]*POINT_PER_CM,points[i][1]*POINT_PER_CM,5504*POINT_PER_CM,0,0,nullptr);
        state.ids[i]=n?n->GetObjID():0;
    }
}

void Tick(CScene* scene){
    if(!scene||scene->GetSceneTempID()!=112)return;
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    Reconcile(scene,now);
    std::erase_if(cooldown,[now](const auto& p){return p.second<=now;});
    std::erase_if(choices,[now](const auto& p){return p.second.until<=now;});
}
bool InTomb(CScene* s){return s&&(s->GetSceneTempID()==111||s->GetSceneTempID()==112);}
void Died(CNpc* n,CRole* r){
    if(!n||!r||!InTomb(n->GetScene())||r->GetScene()!=n->GetScene()||!n->GetNpcData()||n->IsPet()||n->GetQuality()>=6)return;
    switch(n->GetNpcData()->nTemplateID){
      case 2511:case 2512:case 2513:case 2515:case 2518:case 2519:case 2528:break;
      default:return;
    }
    if(g_Random(100)>=Rules().drop)return;
    int status=r->GetItemBag()->AddItem(Stone,1,ITEMLOG_QUEST_REWARD,Coffin,TRUE);
    r->Say(r->GetObjID(),cltTvShow,Text(status==errSuccess?u8"获得封灵石。":u8"封灵石未能放入背包，请整理背包。"));
}
void Damage(CBullet* b,CScene* s){
    if(!InTomb(s)||b->GetTarget()->GetObjType()!=otNpc)return;
    auto* npc=static_cast<CNpc*>(b->GetTarget());
    if(npc->IsPet()||npc->GetQuality()<6)return;
    auto* r=CGameWorld::GetInstance().FindValidRole(b->GetCasterID());
    if(r&&r->GetScene()==s)if(auto* a=r->GetFirstAura(2599)){
        INT64 v=INT64(b->GetEffectValue())+100LL*a->GetStackCount();
        b->SetEffectValue(int((std::min)(INT64(2147483647),v)));
    }
}
}

