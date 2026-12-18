// Included in ws_rift_host.inc after the shared world and calendar helpers.
namespace wing_trial {
constexpr int Map=129, Guide=6599, Portal=6598, LedgerSlot=1955, Base=870500;
struct Rules {
    int open=0,seconds=0,bonus[3]{},count[9]{},power[9]{};
};
const Rules& Settings(){
    static const Rules value=[]{
        Rules v;
        std::ifstream in("commonconfig/setting/ws_wing_trial.txt");
        std::string line;
        if(!std::getline(in,line)||line!="# WS_WING_TRIAL_V1")return Rules{};
        int row=0;
        while(std::getline(in,line)){
            if(line.empty()||line[0]=='#')continue;
            std::istringstream s(line);
            if(row==0){
                if(!(s>>v.open>>v.seconds>>v.bonus[0]>>v.bonus[1]>>v.bonus[2])||
                    v.open<0||v.open>3||v.seconds<60||v.seconds>3600||
                    v.bonus[0]<0||v.bonus[0]>v.bonus[1]||v.bonus[1]>v.bonus[2]||v.bonus[2]>200)return Rules{};
            }else{
                int i=3*(row-1),tier;
                if(row>3||!(s>>tier)||tier!=row)return Rules{};
                for(int j=i;j<i+3;++j)if(!(s>>v.count[j])||v.count[j]<1||v.count[j]>9999||(j>i&&v.count[j]<v.count[j-1]))return Rules{};
                for(int j=i;j<i+3;++j)if(!(s>>v.power[j])||v.power[j]<0||v.power[j]>1000000)return Rules{};
            }
            s>>std::ws;if(!s.eof())return Rules{};
            ++row;
        }
        return row==4?v:Rules{};
    }();
    return value;
}
int Week(){return (CalendarDay()+3)/7;}
int Tier(int level){return level<1?0:level<20?1:level<40?2:3;}
int Best(CRole* r){
    const int raw=r->GetVariable(LedgerSlot);
    return raw/32==Week()?raw%32:0;
}
void Record(CRole* r,int score){
    r->SetVariable(LedgerSlot,Week()*32+score);
    LOG_CHECK_ERROR(CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE));
}
struct Ticket {Member who;int tier,week;INT64 until;};
struct Trial {Ticket entry;UINT32 exit=0,enemy=0;int cleared=0;INT64 next=0;};
std::map<UINT32,Ticket> tickets;
std::map<UINT64,Trial> trials;
bool Match(CRole* r,CNpc* n,bool outside){
    if(!r||!n||!n->GetNpcData()||!r->GetScene()||r->GetScene()!=n->GetScene())return false;
    int map=r->GetScene()->GetSceneTempID();
    if(outside)return (map==147||map==102)&&n->GetNpcData()->nTemplateID==Guide;
    if(map!=Map||n->GetNpcData()->nTemplateID!=Portal)return false;
    auto it=trials.find(Instance(r->GetScene()));
    return it!=trials.end()&&SameRole(r,it->second.entry.who)&&it->second.exit==n->GetObjID();
}
const char* Root(CRole* r,CNpc* n,std::string& text){
    if(Match(r,n,false))return Text(u8"<#Dft>是否决定要离开此处，返回盟重省？<#SO:870511>确定离开<#SO/><#SO:870512>领奖并离开<#SO/><#SO:870513>稍作停留<#SO/>");
    if(!Match(r,n,true))return nullptr;
    text=Text(u8"<#Dft>阁下是否想要前往吉光幻境？我可助你进入。");
    int best=Best(r);
    if(best>=16)text+=Text(u8"<br>阁下已领取过本周奖励啦，请下周继续努力。");
    else if(best>0&&best<=9){
        char buf[160];
        snprintf(buf,sizeof(buf),Text(u8"<br>本周最佳：%s第%d波，领取后本周不能再次挑战。"),
          Text(best<=3?u8"初级":best<=6?u8"中级":u8"高级"),(best-1)%3+1);
        text+=buf;
    }
    text+=Text(u8"<#SO:870501>前往吉光幻境<#SO/><#SO:870502>领取本周奖励<#SO/><#INS:S102>活动说明<#INS/>");
    return text.c_str();
}
bool Claim(CRole* r,CNpc* n,int& result){
    int score=Best(r);
    if(score>=16){Say(r,n,u8"阁下已领取过本周奖励啦，请下周继续努力。");return false;}
    if(score<1||score>9){Say(r,n,u8"阁下似乎尚未通过吉光幻境的考验，还请继续努力。");return false;}
    const int tier=(score-1)/3,qty=Settings().count[score-1];
    if(!qty||!ReadyForEntry(r)){Say(r,n,u8"暂时无法领取，请稍后再试。");return false;}
    result=r->GetItemBag()->AddItem(90411+tier,qty,ITEMLOG_QUEST_REWARD,Guide,TRUE);
    if(result!=errSuccess){Say(r,n,u8"未能发放奖励，请整理背包后重新领取。");return false;}
    r->AddExp((tier+1)*1000000LL,FALSE,FALSE);
    Record(r,score|16);
    r->Say(r->GetObjID(),cltTvShow,Text(u8"吉光幻境本周奖励已领取。"));
    return true;
}
void Return(CRole* r){
    if(!CGameWorld::GetInstance().JumpTo(r,147,0,116672*POINT_PER_CM,66624*POINT_PER_CM,6272*POINT_PER_CM,r->GetFaceDirection()))
        r->JumpToReturnPos();
}
bool Select(CRole* r,CNpc* n,int option,int& result){
    if(option<=Base||option>Base+13)return false;
    const int op=option-Base;
    result=errNpcNotFound;
    if(!Match(r,n,op<11)||r->CanInteract(n)!=errSuccess)return true;
    result=errSuccess;
    if(op>=11){
        if(op==11||(op==12&&Claim(r,n,result)))Return(r);
        return true;
    }
    if(op==2){Claim(r,n,result);return true;}
    if(op!=1&&op!=3&&op!=4)return true;
    if(Best(r)>=16){Say(r,n,u8"本周已领取过奖励，无法再次进入幻境挑战。");return true;}
    if(r->GetTeamID()){Say(r,n,u8"抱歉，您还在队伍中，无法进入吉光幻境哦。");return true;}
    if(r->GetLevel()<40){Say(r,n,u8"请提升至40级再来挑战吉光幻境。");return true;}
    const int tier=Tier(r->GetWingLevel());
    if(!tier){Say(r,n,u8"您的幻翼等级不足，请达到1级以上再来挑战吧。");return true;}
    if(tier>Settings().open){Say(r,n,u8"当前难度尚未开放。");return true;}
    auto& h=CCliMessageHandler::GetInstance();
    if(op==1){
        h.DoOpenDialog(r,n->GetObjID(),Text(u8"<#Dft>吉光幻境中会连续出现幻翼英灵挑战进入的勇士，阁下若能成功击败其中的英灵，将会根据挑战难度和挑战成绩获得不同品质及数量的吉光片羽。<#SO:870503>选择当前幻翼等级对应的难度<#SO/><#SO:870505>我再想想<#SO/>"));
        return true;
    }
    if(op==3){
        const auto& v=Settings();int i=3*tier-3;
        char buf[600];
        snprintf(buf,sizeof(buf),Text(u8"<#Dft>您选择了挑战：吉光幻境(%s)，推荐战力：%d / %d / %d<br>通过1、2、3波可分别领取%d、%d、%d个对应吉光片羽和%d万经验。每周只领一次。是否确认进入？<#SO:870504>前往挑战<#SO/><#SO:870505>我再想想<#SO/>"),
            Text(tier==1?u8"初级":tier==2?u8"中级":u8"高级"),v.power[i],v.power[i+1],v.power[i+2],v.count[i],v.count[i+1],v.count[i+2],tier*100);
        h.DoOpenDialog(r,n->GetObjID(),buf);return true;
    }
    auto& world=CGameWorld::GetInstance();const auto now=world.GetGameFrame();
    std::erase_if(tickets,[now](const auto& pair){return pair.second.until<=now;});
    if(!ReadyForEntry(r)||tickets.contains(r->GetObjID())){Say(r,n,u8"请结束交易、摆摊或施法，稍后再试。");return true;}
    tickets.emplace(r->GetObjID(),Ticket{{r->GetObjID(),r->GetSessionID()},tier,Week(),now+30*GAME_FPS});
    if(!world.JumpTo(r,Map,0,130624*POINT_PER_CM,14528*POINT_PER_CM,7696*POINT_PER_CM,r->GetFaceDirection())){
        tickets.erase(r->GetObjID());Say(r,n,u8"吉光幻境暂时无法进入，请稍后再试。");
    }
    return true;
}
void Enter(CRole* r,CScene* s){
    auto key=Instance(s);
    if(auto it=trials.find(key);it!=trials.end()){
        if(!SameRole(r,it->second.entry.who))r->JumpToReturnPos();
        return;
    }
    auto token=tickets.extract(r->GetObjID());
    auto now=CGameWorld::GetInstance().GetGameFrame();
    if(!token||!SameRole(r,token.mapped().who)||token.mapped().until<=now||
       token.mapped().week!=Week()||r->GetTeamID()||Best(r)>=16||Tier(r->GetWingLevel())!=token.mapped().tier){
        s->Close(1);r->JumpToReturnPos();return;
    }
    Trial t{token.mapped()};
    t.entry.until=now+Settings().seconds*GAME_FPS;
    t.next=now+3*GAME_FPS;
    trials.emplace(key,t);
    r->Say(r->GetObjID(),cltTvShow,Text(u8"挑战已开启，请小心应对！"));
}
bool Spawn(CScene* s,Trial& t,CRole* r){
    int index=3*(t.entry.tier-1)+t.cleared;
    auto* enemy=s->SpawnNpc(5811+index,131264*POINT_PER_CM,14528*POINT_PER_CM,7696*POINT_PER_CM,0,0,nullptr);
    if(!enemy)return false;
    enemy->SetGenerateDrop(FALSE);
    const int gap=Settings().power[index]-r->GetPow();
    if(gap>=200){
        const int bonus=Settings().bonus[gap>=600?2:gap>=400?1:0];
        auto& attrs=enemy->GetAttrList();
        for(int key:{catMaxHp,catPhyAtk,catMaxPhyAtk,catMagAtk,catMaxMagAtk})
            attrs.AddAttrBase(enemy,key,attrs.ForceGetAttr(key)*bonus/100);
        enemy->SetHp(attrs.ForceGetAttr(catMaxHp));
    }
    t.enemy=enemy->GetObjID();
    char buf[140];
    snprintf(buf,sizeof(buf),Text(u8"吉光幻境第%d波，推荐战力%d。"),t.cleared+1,Settings().power[index]);
    r->Say(r->GetObjID(),cltTvShow,buf);
    return true;
}
void Tick(CScene* s){
    auto& world=CGameWorld::GetInstance();auto now=world.GetGameFrame();
    if((now+s->GetSceneID())%GAME_FPS)return;
    auto it=trials.find(Instance(s));if(it==trials.end())return;
    Trial& t=it->second;
    CRole* r=world.FindValidRole(t.entry.who.id);
    auto end=[&](){trials.erase(it);s->Close(1);};
    if(!SameRole(r,t.entry.who)||r->GetScene()!=s){end();return;}
    if(now>=t.entry.until||t.entry.week!=Week()||r->GetTeamID()||r->IsDead()){
        end();if(!r->IsDead())Return(r);return;
    }
    if(r->GetState()!=rsPlaying)return;
    if(!t.exit){
        auto* n=s->SpawnNpc(Portal,130368*POINT_PER_CM,14528*POINT_PER_CM,7696*POINT_PER_CM,0,0,nullptr);
        if(!n){end();Return(r);return;}
        t.exit=n->GetObjID();
        r->SetVariable(409,1);
    }
    if(t.cleared<3&&!t.enemy&&now>=t.next&&!Spawn(s,t,r)){end();Return(r);}
}
void Died(CNpc* npc,CRole* r,int cause){
    if(!r||cause==cdrSuicide||!npc->IsDead()||npc->GetHp()>0||npc->GetScene()!=r->GetScene())return;
    auto it=trials.find(Instance(r->GetScene()));if(it==trials.end())return;
    Trial& t=it->second;
    const auto now=CGameWorld::GetInstance().GetGameFrame();
    if(!SameRole(r,t.entry.who)||t.enemy!=npc->GetObjID()||t.cleared>=3||r->GetTeamID()||
       t.entry.until<=now||t.entry.week!=Week()||Best(r)>=16)return;
    t.enemy=0;t.next=now+4*GAME_FPS;
    int score=3*(t.entry.tier-1)+ ++t.cleared;
    if(score>Best(r))Record(r,score);
    r->Say(r->GetObjID(),cltTvShow,Text(t.cleared==3?u8"三波挑战成功！请找离开传送领奖，或回盟重省找青羽领取。":u8"本波挑战成功，下一波即将开始！"));
}
} // namespace wing_trial

