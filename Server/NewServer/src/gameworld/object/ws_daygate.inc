// White Day Gate activities 23/38. Shared daily admission, separate return passes.
namespace cqyh::daygate {
namespace {
constexpr int Temple=103,Prison=249,Town=102,UsedAt=849,Visits=850,PassMap=1929;
constexpr int Base=840100;
struct Point{int x,y,z;};
constexpr Point rest{773,357,2128},front{1066,695,2320},town{951,469,7120};
constexpr Point halls[]={{769,864,2128},{1280,353,2128},{1280,864,2128}};
constexpr Point depths[]={{1152,210,2112},{1252,690,2240},{1452,884,2240},{876,333,2352},{1161,764,2080},{1434,872,2240},{1169,1191,2208},{1051,877,1392},{786,611,1520},{474,719,2112},{762,397,1520}};
struct Booking{UINT32 session;int map,fee;unsigned until;};
std::map<unsigned,Booking> tickets;
unsigned Now(){return CGameWorld::GetInstance().GetGameTime();}
INT64 Local(unsigned t){return INT64(t)+CGameWorld::GetInstance().GetTimeZone();}
bool Used(CRole* r){return r->GetVariable(Visits)>0&&Local(r->GetVariable(UsedAt))/86400==Local(Now())/86400;}
int Remaining(CRole* r,int map){
    const auto start=unsigned(r->GetVariable(UsedAt)),now=Now();
    if(r->GetVariable(PassMap)!=map||!start||now<start||now-start>=3600)return 0;
    return int(3600-(now-start));
}
bool Open(CRole* r){return r->GetLevel()>=30&&r->GetLevel()<=55&&Local(Now())%86400>=36000;}
int Aura(int map){return map==Temple?2565:3700;}
int Price(int map){return map==Temple?100000:50000;}
int X(int grid){return (grid*128+64)*POINT_PER_CM;}
bool Travel(CRole* r,int map,const Point& p){
    return CGameWorld::GetInstance().JumpTo(r,map,0,X(p.x),X(p.y),p.z*POINT_PER_CM,r->GetFaceDirection());
}
void Protect(CRole* r,int map){
    int duration=Remaining(r,map);
    if(!duration||r->GetFirstAura(Aura(map)))return;
    if(auto* info=CSpellConfig::GetInstance().FindAuraTemplate(Aura(map)))
        r->AppendAura(info,r,r->GetObjID(),nullptr,CONVERT_TIME(duration*1000),1,0,0);
}
template<class C> const char* T(const C* p){return reinterpret_cast<const char*>(p);}
static const char* Page(int key){switch(key){
case 700090:return reinterpret_cast<const char*>(u8"只需要给我一定的金币，我就可以让你前往冰火炼狱，炼狱保护期间无需再支付额外金币就可重复挑战！<br>经验2倍、掉宝率1.5倍，限时1小时。冰火炼狱与遗落寺庙每日共享进入次数。今日剩余挑战次数：`~。<#SO:840105> 前往冰火炼狱前线（5万金币）<#SO/>");
case 700094:return reinterpret_cast<const char*>(u8"您正处于炼狱保护时间内，无需要支付额外金币就可以重复挑战冰火炼狱。<#SO:840101> 前往冰火炼狱前线<#SO/>");
case 700095:return reinterpret_cast<const char*>(u8"我可以带阁下快速深入冰火炼狱，但具体深入位置未知，请问阁下是否愿意接受？<#SO:840102> 前往冰火炼狱随机区域（5万金币）<#SO/>");
case 700096:return reinterpret_cast<const char*>(u8"此时炼狱无法容纳新的勇士了，请在每日10点后进入。");
case 700097:return reinterpret_cast<const char*>(u8"您今日次数已经耗尽，无法再次进入冰火炼狱。");
case 700100:return reinterpret_cast<const char*>(u8"您正处于寺庙保护时间内，无需要支付额外金币就可以重复挑战遗落寺庙。<br>今日剩余挑战次数：`~。<#SO:840101> 前往遗落寺庙休息区<#SO/>");
case 700102:return reinterpret_cast<const char*>(u8"只要给我金币，我就能保护你进入遗落寺庙。寺庙保护时间内不再需要支付额外金币就可以重复挑战遗落寺庙。<br>疾速挑战模式：经验2倍、掉宝率1.5倍，限时1小时。<br>今日剩余挑战次数：`~。<#SO:840105> 疾速挑战传送休息区（10万金币）<#SO/>");
case 700103:return reinterpret_cast<const char*>(u8"我可以带阁下快速深入遗落寺庙深处，请问阁下想进入寺庙何处？<#SO:840102> 前往遗落寺庙东侧大厅（5万金币）<#SO/><#SO:840103> 前往遗落寺庙西侧大厅（5万金币）<#SO/><#SO:840104> 前往遗落寺庙北侧大厅（15万金币）<#SO/>");
default:return "";}}
std::string Menu(int key,int remaining){
    std::string s=Page(key);auto at=s.find("~");
    if(at!=std::string::npos&&at>0)s.replace(at-1,2,std::to_string(remaining));
    return s;
}
}
bool Active(CRole* r,CScene* s){
    if(!r||!s||s!=r->GetScene())return false;
    int map=s->GetSceneTempID();
    return (map==Temple||map==Prison)&&Remaining(r,map)>0;
}
bool Handles(CRole* r,CNpc* npc){
    if(!npc||!npc->GetNpcData()||!r||!r->GetScene())return false;
    int id=npc->GetNpcData()->nTemplateID,map=r->GetScene()->GetSceneTempID();
    return (id==6605&&(map==Town||map==Temple))||(id==6650&&(map==Town||map==Prison));
}
int Talk(CRole* r,CNpc* npc,int op){
    if(!Handles(r,npc)||r->CanInteract(npc)!=errSuccess||r->GetState()!=rsPlaying||r->IsDead()||r->GetTrade()->IsTrading()||r->GetMoveState()==CMS_STALL)return errItemCannotUse;
    auto say=[&](std::string msg)->int{
        CCliMessageHandler::GetInstance().DoOpenDialog(r,npc->GetObjID(),(std::string("<#Dft>")+msg).c_str());return errSuccess;
    };
    int id=npc->GetNpcData()->nTemplateID,map=id==6605?Temple:Prison;
    const bool inside=r->GetScene()->GetSceneTempID()==map,pass=Remaining(r,map)>0;
    const int action=op?op-Base:0;
    if(inside){
        if(!pass)return say(T(u8"保护时间已结束，即将返回白日门。"));
        if(!op)return say(Menu(map==Temple?700103:700095,0));
        if(action<2||action>(map==Temple?4:2))return errItemCannotUse;
        int fee=action==4?150000:50000;
        if(r->GetItemBag()->GetMoney(MONEYTYPE_02,TRUE)<fee)return say(T(u8"您的金币不足，无法传送。"));
        auto p=map==Temple?halls[action-2]:depths[g_Random(int(std::size(depths)))];
        if(r->GetItemBag()->SubMoney(MONEYTYPE_02,fee,MONEYLOG_EXCHANGE,id)!=errSuccess)return say(T(u8"金币不足。"));
        if(!r->JumpTo(X(p.x),X(p.y),p.z*POINT_PER_CM,r->GetFaceDirection())){
            r->GetItemBag()->AddMoney(MONEYTYPE_02,fee,MONEYLOG_EXCHANGE,id);
            return say(T(u8"传送失败，已退回费用。"));
        }
        CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);return errSuccess;
    }
    if(!pass){
        if(r->GetLevel()<30||r->GetLevel()>55)return say(T(u8"挑战等级为30至55级。"));
        if(!Open(r))return say(map==Prison?Page(700096):T(u8"此时寺庙无法容纳新的勇士了，请在每日10点后进入。"));
        if(Used(r))return say(map==Prison?Page(700097):T(u8"今日共享挑战次数已用完，无法再次进入遗落寺庙。"));
    }
    if(!op)return say(Menu(map==Temple?(pass?700100:700102):(pass?700094:700090),Used(r)?0:1));
    if(action!=(pass?1:5))return say(T(u8"保护状态已变化，请重新对话。"));
    const int fee=pass?0:Price(map);
    if(fee&&r->GetItemBag()->GetMoney(MONEYTYPE_02,TRUE)<fee)return say(T(u8"您的金币不足，无法传送。"));
    // Never charge for a failed asynchronous scene allocation.
    auto who=r->GetObjID();
    tickets[who]={r->GetSessionID(),map,fee,Now()+60};
    if(!Travel(r,map,map==Temple?rest:front)){
        tickets.erase(who);return say(T(u8"地图暂时无法进入，未扣费。"));
    }
    return errSuccess;
}
void Enter(CRole* r,CScene* s){
    int map=s->GetSceneTempID();
    if(map!=Temple&&map!=Prison)return;
    auto booking=tickets.extract(r->GetObjID());
    if(Remaining(r,map)){Protect(r,map);return;}
    if(booking.empty())return;
    const auto& b=booking.mapped();
    if(b.session!=r->GetSessionID()||b.map!=map||b.fee!=Price(map)||b.until<Now()||Used(r)||!Open(r))return;
    if(!CSpellConfig::GetInstance().FindAuraTemplate(Aura(map)))return;
    if(r->GetItemBag()->SubMoney(MONEYTYPE_02,b.fee,MONEYLOG_EXCHANGE,map==Temple?6605:6650)!=errSuccess)return;
    r->SetVariable(UsedAt,int(Now()));r->SetVariable(Visits,1);r->SetVariable(PassMap,map);
    Protect(r,map);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
}
void Tick(CRole* r){
    if(r->GetState()!=rsPlaying||!r->GetScene())return;
    int map=r->GetScene()->GetSceneTempID();
    if(map!=Temple&&map!=Prison)return;
    if(Remaining(r,map))return;
    if(r->IsDead())return;
    if(auto* a=r->GetFirstAura(Aura(map)))r->RemoveAura(a,TRUE);
    Travel(r,Town,town);
}
void Forget(CRole* r){tickets.erase(r->GetObjID());}
}

