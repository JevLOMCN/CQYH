namespace guild_events {
struct Rules {
    int base,lo,hi,node,minute,tide,fee,fruit;
};
const Rules& Config(){
    static const auto rules=[]{
        std::ifstream f("commonconfig/setting/ws_guild_events.txt");
        Rules v{};
        if(!(f>>v.base>>v.lo>>v.hi>>v.node>>v.minute>>v.tide>>v.fee>>v.fruit)||
           v.base<1||v.base>90||v.lo<1||v.lo>v.hi||v.hi>100000000||
           v.node<1||v.node>5||v.minute<1||v.minute>10000000||v.tide<1||v.tide>10||
           v.fee<1||v.fee>9999||v.fruit<1||v.fruit>10000000)return Rules{};
        return v;
    }();return rules;
}
int Limit(){return Config().base+(Config().node>=3)+(Config().node>=5);}
int Count(CRole* r){int v=r->GetVariable(1950);return v/100==CalendarDay()?v%100:0;}
int Now(){return int(CGameWorld::GetInstance().GetGameTime());}
int Kind(CRole* r,CNpc* n){
    if(!r||!n||!n->GetNpcData()||!r->GetScene()||n->GetScene()!=r->GetScene())return 0;
    int id=n->GetNpcData()->nTemplateID,map=r->GetScene()->GetSceneTempID();
    return (map==127&&(id==6905||id==6907))||(map==228&&(id==6883||id==6122))?id:0;
}
CGSGuild* Home(CRole* r){
    if(!r->GetGuildID()||r->GetGuildID()!=r->GetScene()->GetSceneID()||r->GetLevel()<20)return nullptr;
    auto* g=CGuildMgr::GetInstance().FindGuild(r->GetGuildID());
    return g&&g->GetMember(r->GetObjID())?g:nullptr;
}
bool Leader(CRole* r,CGSGuild* g){
    auto* m=g->GetMember(r->GetObjID());
    return m&&(m->nPosition==GUILD_POSITION_LEADER||m->nPosition==GUILD_POSITION_SUBLEADER||g->GetLeaderID()==r->GetObjID());
}
bool Entering(CGSGuild* g){int left=g->GetVariable(110)-Now();return left>5400&&left<=7200;}
bool Jump(CRole* r,bool spring){
    int x=spring?1018:961,y=spring?479:502,z=spring?9936:7664;
    return CGameWorld::GetInstance().JumpTo(r,spring?228:127,r->GetGuildID(),(128*x+64)*POINT_PER_CM,
        (128*y+64)*POINT_PER_CM,z*POINT_PER_CM,r->GetFaceDirection())!=0;
}
const char* Dialog(CRole* r,CNpc* n,std::string& t){
    int id=Kind(r,n);if(!id)return nullptr;
    auto* g=Home(r);
    if(!g)return Text(u8"请达到20级后前往自己公会的属地参加。");
    if(!Config().base)return Text(u8"活动配置异常，请联系管理员。");
    if(id==6122)return Text(u8"温泉灵果，先到先得。<#SO:870811>采集灵果<#SO/>");
    if(id==6883)return Text(u8"开启后30分钟内，每人每日可举办一次温泉盛宴，获得大量经验并刷新温泉灵果。<#SO:870809>开启温泉盛宴<#SO/><#SO:870808>返回公会属地<#SO/>");
    if(id==6905){
        t=Text(u8"若得神龙护佑，公会便能越来越强大！献祭5000金币，随机获得经验。今日已祈祷 ");
        t+=std::to_string(Count(r))+"/"+std::to_string(Limit());
        if(g->GetVariable(109)>Now())t+=Text(u8"<#SO:870801>进行祈祷<#SO/>");
        else t+=Text(u8"<br>公会祈祷尚未开启。<#SO:870803>管理者开启祈祷<#SO/>");
    }else{
        t=Text(u8"每日12点至23点，会长、副会长可开启公会温泉。每日一次，每周三次。开启后30分钟内可进入，持续两小时。");
        if(g->GetVariable(110)>Now())t+=Text(u8"<#SO:870807>进入后山<#SO/>");
        else t+=Text(u8"<#SO:870804>普通温泉<#SO/><#SO:870805>灵泉潮汐<#SO/>");
    }
    return t.c_str();
}
struct Confirmation{UINT32 guild,npc;int action,until,level;};
std::map<UINT32,Confirmation> prompts;
struct Fruit{UINT32 guild;int until;};
std::map<UINT32,Fruit> fruit;
bool Select(CRole* r,CNpc* n,int option,int& result){
    if(option<870800||option>=871000)return false;
    int op=option-870800,id=Kind(r,n);result=errNpcNotFound;
    if(!id||r->CanInteract(n)!=errSuccess)return true;
    result=errSuccess;
    auto* g=Home(r);auto& h=CCliMessageHandler::GetInstance();const auto& c=Config();
    auto say=[&](const char8_t* msg){Say(r,n,msg);return true;};
    if(!g||!c.base||!ReadyForEntry(r))return say(u8"请确认等级、所属公会和当前状态。");
    int lv=g->GetLevel(),now=Now();auto uid=r->GetObjID();
    auto confirm=[&](int next,const std::string& msg){
        prompts[uid]={g->GetID(),n->GetObjID(),next,now+30,lv};
        auto t=msg+Text(u8"<#SO:")+std::to_string(870800+next)+Text(u8">确定<#SO/><#SO:870800>取消<#SO/>");
        h.DoOpenDialog(r,n->GetObjID(),t.c_str());return true;
    };
    auto valid=[&](){
        auto it=prompts.find(uid);if(it==prompts.end())return false;
        auto p=it->second;prompts.erase(it);
        return p.npc==n->GetObjID()&&p.guild==g->GetID()&&p.action==op&&p.until>now&&p.level==lv;
    };
    if(!op){prompts.erase(uid);return true;}
    if((id==6905&&(op==3||op==13))||(id==6907&&(op==4||op==5||op==14||op==15))){
        const bool prayer=id==6905,tide=op==5||op==15;
        if(!Leader(r,g))return say(u8"请会长或副会长开启。");
        if(lv<1||lv>6)return say(u8"公会等级不符合要求。");
        if(g->GetVariable(prayer?109:110)>0&&
           (INT64(g->GetVariable(prayer?109:110))-7200+CGameWorld::GetInstance().GetTimeZone())/86400>=CalendarDay())
            return say(u8"今日已经开启过此活动，请明日再来。");
        int sec=int((INT64(now)+CGameWorld::GetInstance().GetTimeZone())%86400);
        if(!prayer&&(sec<43200||sec>=82800))return say(u8"请于12点至23点开启公会温泉。");
        if(!prayer&&g->GetVariable(230)==(CalendarDay()+3)/7&&g->GetVariable(129)>=3)return say(u8"本周公会温泉的开启次数已耗尽。");
        int scale=(4+lv)*(tide?3:1);
        if(op<10){
            char b[480];snprintf(b,sizeof b,Text(u8"是否开启%d级%s？将消耗公会资金%d，粮食、木材、石料、铁矿各%d。"),lv,
                Text(prayer?u8"公会祈祷":tide?u8"灵泉潮汐":u8"普通温泉"),scale*(prayer?20000:30000),scale*15000);
            return confirm(op+10,b);
        }
        if(!valid())return say(u8"请重新确认费用。");
        if(!h.DoMSNpcChangeGuildRes(uid,g->GetID(),tide?2:1,prayer?4:3,lv,870803,0))return say(u8"开启失败，请稍后重试。");
        return say(u8"已提交开启申请，请查收公会消息，重新对话即可参加。");
    }
    if(id==6905&&(op==1||op==2)){
        if(g->GetVariable(109)<=now)return say(u8"公会祈祷活动还未开启。");
        if(Count(r)>=Limit())return say(u8"今天的祈祷次数已用尽。");
        if(op==1)return confirm(2,Text(u8"是否确定进行祈祷？一共花费5000金币！"));
        if(!valid())return say(u8"请重新确认祈祷。");
        auto* bag=r->GetItemBag();
        if(bag->GetMoney(MONEYTYPE_02)<5000||bag->SubMoney(MONEYTYPE_02,5000,MONEYLOG_QUEST_REWARD,id)!=errSuccess)return say(u8"金币不足。");
        r->SetVariable(1950,CalendarDay()*100+Count(r)+1);guild_week::Record(r,553);
        int xp=c.lo+g_Random(c.hi-c.lo+1);r->AddExp(xp,FALSE,FALSE);h.DoSaveRole(r,FALSE);
        std::string msg=Text(u8"公会祈祷成功！获得经验 ");msg+=std::to_string(xp)+Text(u8"。<#SO:870801>再次祈祷<#SO/>");
        h.DoOpenDialog(r,n->GetObjID(),msg.c_str());return true;
    }
    if(id==6907&&op==7){
        if(!Entering(g))return say(u8"温泉尚未开启或已超过30分钟，无法进入。");
        if(!Jump(r,true))return say(u8"暂时无法进入后山。");
        return true;
    }
    if(id==6883&&op==8){Jump(r,false);return true;}
    if(id==6122&&op==11){
        auto it=fruit.find(n->GetObjID());
        if(it==fruit.end()||it->second.guild!=g->GetID()||it->second.until<=now||g->GetVariable(110)<=now)return say(u8"灵果已经被采走了。");
        fruit.erase(it);r->GetScene()->AddNpcLiveTimer(n->GetObjID(),now);
        r->AddExp(c.fruit,FALSE,FALSE);return say(u8"采集温泉灵果成功，获得额外经验。");
    }
    if(id==6883&&(op==9||op==10)){
        if(!Entering(g))return say(u8"温泉开启已超过30分钟。");
        if(r->GetVariable(1951)==CalendarDay())return say(u8"今日已经开启过温泉盛宴。");
        constexpr int rewards[]={0,1000000,1500000,2000000,3000000,4000000};
        if(op==9){
            char b[300];snprintf(b,sizeof b,Text(u8"确定消耗%d灵符开启温泉盛宴？你将获得%d经验，温泉中将刷新灵果。"),c.fee,rewards[c.node]);
            return confirm(10,b);
        }
        if(!valid())return say(u8"请重新确认盛宴。");
        auto* bag=r->GetItemBag();
        if(bag->GetItemCount(90226)<c.fee||bag->DeleteItemId(90226,c.fee,ITEMLOG_QUEST_REWARD,FALSE,id)!=errSuccess)return say(u8"灵符不足。");
        r->SetVariable(1951,CalendarDay());r->AddExp(rewards[c.node],FALSE,FALSE);h.DoSaveRole(r,FALSE);
        const int spots[][3]={{1016,473,9936},{1019,473,9888},{1022,473,9840},{1025,476,9872},{1022,482,9936},{1019,482,9952}};
        for(auto& p:spots){
            auto* a=r->GetScene()->SpawnNpc(6122,(p[0]*128+64)*POINT_PER_CM,(p[1]*128+64)*POINT_PER_CM,p[2]*POINT_PER_CM,0,0,nullptr);
            if(a){a->SetGenerateDrop(FALSE);fruit[a->GetObjID()]={g->GetID(),now+300};}
        }
        return say(u8"温泉盛宴已开启，请在五分钟内采集附近宝物中的温泉灵果。");
    }
    result=errNpcNotFound;return true;
}
void Tick(CScene* scene){
    if(scene->GetSceneTempID()!=228)return;
    int now=Now();
    for(auto it=fruit.begin();it!=fruit.end();){
        if(it->second.until>now){++it;continue;}
        auto* n=CGameWorld::GetInstance().FindNpc(it->first);
        if(n&&n->GetScene()&&n->GetScene()->GetSceneTempID()==228&&n->GetNpcData()->nTemplateID==6122)n->GetScene()->AddNpcLiveTimer(it->first,now);
        it=fruit.erase(it);
    }
    std::vector<UINT32> leave;
    auto reward=[&](CRole* r)->BOOL{
        auto* g=Home(r);
        if(!g||g->GetVariable(110)<=now||!Config().base){leave.push_back(r->GetObjID());return TRUE;}
        int t=r->GetVariable(1952);
        if(!r->IsDead()&&t!=now/60){
            r->SetVariable(1952,now/60);
            r->AddExp(Config().minute*(g->GetVariable(231)==2?Config().tide:1),FALSE,FALSE);
        }
        return TRUE;
    };
    scene->TraverseRole(reward);
    for(auto id:leave){
        auto* r=CGameWorld::GetInstance().FindValidRole(id);
        if(r&&r->GetScene()==scene&&(!Home(r)||!Jump(r,false)))r->JumpToReturnPos();
    }
}
}
