#include "stdafx.h"
#include "ws_island_faction.h"

#include "doodad.h"
#include "game_world.h"
#include "message_handler.h"
#include "world_boss_notice.h"
#include "npc.h"
#include "npc_data.h"
#include "quest_list.h"
#include "role.h"
#include "scene.h"

#include <algorithm>
#include <array>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace cqyh::island_faction {
namespace {
enum Side { None, Blood, Guard };
constexpr int BloodOfficer=6589, GuardOfficer=6590, AncientTree=6579;
constexpr int Essence=3272, Mushroom=3271;
constexpr int CrimsonTree=2788, WitheredTree=2789;
int DailyRounds=3, WinScore=5000, RoundPause=5*60*60;
int RewardFragments=1, EssenceScore=25, MushroomScore=10, BearScore=10, InvaderScore=5;
constexpr int MushroomGuide=499, MushroomGuideVariable=258, FactionGuideVariable=706;
constexpr int ContributionVariable=710, BloodDailyQuest=10000227, GuardDailyQuest=10000228;
int StartHour=10, WeeklyHour=20, WeeklyMinute=55;
constexpr int MaxMemberships=100000;
constexpr int SecondsPerDay=86400;
constexpr int Thursday=4;
constexpr std::array<std::array<int,3>,7> EssencePoints{{
    {{128253952,57999360,5029888}},{{124059648,63242240,4784128}},
    {{126025728,46465024,5226496}},{{130875392,46596096,5210112}},
    {{129040384,37289984,4882432}},{{125763584,40960000,5160960}},
    {{122880000,47775744,5128192}},
}};
constexpr auto LedgerPath="reports/ws-island-faction.txt";
constexpr auto LedgerTemp="reports/ws-island-faction.tmp";

struct Member {
    int side{};
    INT64 canRejoinAt{};
    int roundScore{};
    int personalDayScore{};
    int rewardedOn{};
    int weeklyScore{};
    std::string name;
};

struct Competition {
    int day{};
    int week{};
    int round{};
    int plannedAt{};
    int weeklyBoss{};
    int sentNotices{};
    bool spawned{};
    INT64 restartAt{};
    std::array<int,3> points{};
    std::array<int,3> wins{};
    std::map<UINT32,Member> members;
};

Competition state;
bool loaded=false;
bool ready=false;
bool dirty=false;
INT64 lastSaved=0;
INT64 nextEssence=0;
INT64 nextRewardAttempt=0;
std::vector<UINT32> outdoorEssence;
struct BearSpot { const CNpc* actor; UINT32 mushroom; INT64 growAt; };
std::map<UINT32,BearSpot> bearSpots;

const char* U8(const char8_t* v) { return reinterpret_cast<const char*>(v); }

INT64 Now() { return CGameWorld::GetInstance().GetGameTime(); }

int DayKey(const std::tm& when)
{
    return (when.tm_year+1900)*10000+(when.tm_mon+1)*100+when.tm_mday;
}

std::tm Local(INT64 now)
{
    std::tm when{};
    const time_t unixTime=now;
    localtime_s(&when,&unixTime);
    return when;
}

INT64 ThursdaySpawn(std::tm when)
{
    when.tm_mday-=(when.tm_wday+7-Thursday)%7;
    when.tm_hour=WeeklyHour;
    when.tm_min=WeeklyMinute;
    when.tm_sec=0;
    when.tm_isdst=-1;
    return std::mktime(&when);
}

bool Load()
{
    std::error_code ec;
    const bool exists=std::filesystem::exists(LedgerPath,ec);
    if (ec)
        return false;
    if (!exists)
        return true;
    std::ifstream input(LedgerPath);
    std::string token;
    int count=0;
    if (!(input>>token>>state.day>>state.week>>state.round>>state.plannedAt>>state.weeklyBoss
        >>state.sentNotices>>state.spawned>>state.restartAt>>state.points[Blood]>>state.points[Guard]
        >>state.wins[Blood]>>state.wins[Guard]>>count) || (token!="I1" && token!="I2") || count<0 || count>MaxMemberships)
        return false;
    const bool version2=token=="I2";
    for (int i=0;i<count;++i) {
        UINT32 id=0;
        Member member;
        if (!(input>>id>>member.side>>member.canRejoinAt>>member.roundScore
            >>member.personalDayScore>>member.rewardedOn) || !id ||
            member.side<None || member.side>Guard || !state.members.emplace(id,member).second)
            return false;
        if (member.roundScore<0 || member.personalDayScore<0 ||
            (version2 && (!(input>>member.weeklyScore>>std::quoted(member.name)) || member.weeklyScore<0 || member.name.size()>64)))
            return false;
        state.members[id]=member;
    }
    return state.day>=0 && state.week>=0 && state.round>=0 && state.round<=DailyRounds &&
        state.points[Blood]>=0 && state.points[Guard]>=0 && state.wins[Blood]>=0 && state.wins[Guard]>=0 && !(input>>token);
}

bool Save()
{
    if (!dirty || !ready)
        return ready;
    std::error_code ec;
    std::filesystem::create_directories("reports",ec);
    if (ec)
        return false;
    std::ofstream output(LedgerTemp,std::ios::trunc);
    output<<"I2 "<<state.day<<' '<<state.week<<' '<<state.round<<' '<<state.plannedAt<<' '
        <<state.weeklyBoss<<' '<<state.sentNotices<<' '<<state.spawned<<' '<<state.restartAt<<' '
        <<state.points[Blood]<<' '<<state.points[Guard]<<' '<<state.wins[Blood]<<' '
        <<state.wins[Guard]<<' '<<state.members.size()<<'\n';
    for (const auto& [id,member]:state.members)
        output<<id<<' '<<member.side<<' '<<member.canRejoinAt<<' '<<member.roundScore<<' '
            <<member.personalDayScore<<' '<<member.rewardedOn<<' '<<member.weeklyScore<<' '<<std::quoted(member.name)<<'\n';
    output.close();
    if (!output || !MoveFileExA(LedgerTemp,LedgerPath,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        return false;
    lastSaved=Now();
    dirty=false;
    return true;
}

bool LoadParameters()
{
    constexpr auto path="commonconfig/setting/ws_island_faction_defaults.txt";
    std::error_code ec;
    if (!std::filesystem::exists(path,ec)) return !ec;
    std::ifstream input(path);
    std::string name; int value=0;
    while (input>>name) {
        if (!(input>>value)) return false;
        int* target=nullptr;int minimum=1,maximum=1000000;
        if (name=="daily_rounds") {target=&DailyRounds;maximum=10;}
        else if (name=="win_score") target=&WinScore;
        else if (name=="round_pause_seconds") {target=&RoundPause;maximum=86400;}
        else if (name=="start_hour") {target=&StartHour;minimum=0;maximum=23;}
        else if (name=="weekly_hour") {target=&WeeklyHour;minimum=0;maximum=23;}
        else if (name=="weekly_minute") {target=&WeeklyMinute;minimum=0;maximum=59;}
        else if (name=="reward_fragments") {target=&RewardFragments;maximum=100;}
        else if (name=="essence_score") target=&EssenceScore;
        else if (name=="mushroom_score") target=&MushroomScore;
        else if (name=="bear_score") target=&BearScore;
        else if (name=="invader_score") target=&InvaderScore;
        if (!target || value<minimum || value>maximum) return false;
        *target=value;
    }
    return input.eof();
}

bool EnsureReady()
{
    if (!loaded) {
        loaded=true;
        ready=LoadParameters() && Load();
        if (!ready)
            LOG_CHECK_ERROR(ready);
    }
    return ready;
}

bool Open(INT64 at)
{
    return ready && state.round>0 && !state.restartAt && Local(at).tm_hour>=StartHour;
}

void ResetScores(bool daily)
{
    state.points={};
    for (auto& [_,member]:state.members) {
        member.roundScore=0;
        if (daily)
            member.personalDayScore=0;
    }
}

Member* Lookup(CRole* role)
{
    if (!EnsureReady())
        return nullptr;
    const auto it=state.members.find(role->GetObjID());
    return it==state.members.end() ? nullptr : &it->second;
}

int Officer(CNpc* npc)
{
    if (!npc || !npc->GetNpcData() || !npc->GetScene() || npc->GetScene()->GetSceneTempID()!=105)
        return 0;
    return npc->GetNpcData()->nTemplateID;
}

int SideOf(CNpc* npc)
{
    const int officer=Officer(npc);
    return officer==BloodOfficer ? Blood : officer==GuardOfficer ? Guard : None;
}

bool InIslands(CRole* role)
{
    auto* scene=role->GetScene();
    return scene && (scene->GetSceneTempID()==105 || scene->GetSceneTempID()==106);
}

bool NeedsMushroom(CRole* role)
{
    return role->GetQuestList().GetAcceptedQuest(MushroomGuide) && role->GetVariable(MushroomGuideVariable)<5;
}

void DeliverRewards()
{
    bool pending=false;
    for (const auto& [_,member]:state.members) pending|=member.rewardedOn<0;
    // Persist the outbox before submitting any attachment to ManageServer.
    if (!pending || !Save()) return;
    for (auto& [id,member]:state.members) {
        if (member.rewardedOn>=0) continue;
        if (CCliMessageHandler::GetInstance().DoMSSendSystemMailWithSimpleAttach(id,
            U8(u8"群岛争锋排行奖励"),U8(u8"恭喜你进入获胜阵营贡献榜前十。"),90402,RewardFragments)) {
            member.rewardedOn=-member.rewardedOn;
            dirty=true;
            if (!Save()) return;
        }
    }
}

void AddScore(CRole* role, int side, int value)
{
    if (!role || !InIslands(role))
        return;
    Tick();
    auto* member=Lookup(role);
    if (!member || member->side!=side)
        return;
    if (value<=0) return;
    const auto add=[&](int& total) { total=static_cast<int>((std::min)(INT64(INT_MAX),INT64(total)+value)); };
    member->name=role->GetName();
    add(member->personalDayScore);
    add(member->weeklyScore);
    dirty=true;
    CCliMessageHandler::GetInstance().DoUpdateRoleVariable(role,ContributionVariable);
    if (!Open(Now()))
        return;
    add(member->roundScore);
    add(state.points[side]);
    if (state.points[side]<WinScore)
        return;
    ++state.wins[side];
    state.restartAt=Now()+RoundPause;

    std::vector<std::pair<int,UINT32>> rankings;
    for (const auto& [id,candidate]:state.members)
        if (candidate.side==side && candidate.rewardedOn>=0 && candidate.rewardedOn!=state.day && candidate.roundScore>0)
            rankings.emplace_back(-candidate.roundScore,id);
    std::sort(rankings.begin(),rankings.end());
    if (rankings.size()>10)
        rankings.resize(10);
    for (const auto& [_,id]:rankings)
        state.members[id].rewardedOn=-state.day;
    if (!Save()) {
        LOG_CHECK_ERROR(FALSE);
        return;
    }
    // Queue transport has no idempotency token. Pending entries survive a
    // definite enqueue failure; delivery success is recorded after enqueue.
    DeliverRewards();
}

CScene* FirstLine(int map)
{
    CScene* first=nullptr;
    auto select=[&](UINT64,CScene* scene)->BOOL {
        if (scene->GetSceneTempID()==map && (!first || scene->GetSceneID()<first->GetSceneID()))
            first=scene;
        return TRUE;
    };
    CGameWorld::GetInstance().TraverseScene(select);
    return first;
}

bool TreeAlreadyAlive()
{
    bool alive=false;
    auto scan=[&](UINT32,CNpc* npc)->BOOL {
        const auto* data=npc->GetNpcData();
        if (data && npc->GetScene() && npc->GetScene()->GetSceneTempID()==106 &&
            (data->nTemplateID==CrimsonTree || data->nTemplateID==WitheredTree) &&
            npc->GetHp()>0 && !npc->IsDead() && !npc->IsDeleteSelf())
            alive=true;
        return TRUE;
    };
    CGameWorld::GetInstance().TraverseNpc(scan);
    return alive;
}

void Weekly(INT64 at, const std::tm& when)
{
    const auto spawnAt=ThursdaySpawn(when);
    const auto key=DayKey(Local(spawnAt));
    if (when.tm_wday!=Thursday || at<spawnAt-1800 || at>=spawnAt+1800)
        return;
    if (state.plannedAt!=key && state.plannedAt!=-key) {
        state.plannedAt=key;
        state.weeklyBoss=0;
        state.sentNotices=0;
        state.spawned=false;
        dirty=true;
    }
    if (state.spawned)
        return;
    // Keep previews current until the actual Thursday cutoff; do not discard
    // wins earned during the 30-minute warning interval.
    if (state.plannedAt==key) {
        state.weeklyBoss=state.wins[Guard]>state.wins[Blood]?CrimsonTree:
            state.wins[Blood]>state.wins[Guard]?WitheredTree:0;
        if (at>=spawnAt) { state.plannedAt=-key; dirty=true; if (!Save()) return; }
    }
    if (!state.weeklyBoss) {
        if (at>=spawnAt) { state.spawned=true; dirty=true; Save(); }
        return;
    }
    if (at>=spawnAt) {
        auto* scene=FirstLine(106);
        if (!scene)
            return;
        // MirDg28_1.navipoints quest_boss, sampled against the native PHX.
        const bool alive=TreeAlreadyAlive();
        auto* spawned=alive ? nullptr : scene->SpawnNpc(state.weeklyBoss,129208320,41967616,18710528,0,0,nullptr);
        if (alive || spawned) {
            if (spawned) cqyh::world_boss::Announce(state.weeklyBoss,106,spawned->GetObjID());
            state.spawned=true;
            dirty=true;
            Save();
        }
        return;
    }
    int lead=at>=spawnAt-600 ? 10 : 30;
    int bit=lead==10 ? 2 : 1;
    if ((state.sentNotices&bit) || at>=spawnAt-lead*60+10)
        return;
    const char* notice=state.weeklyBoss==CrimsonTree
        ? (lead==10 ? U8(u8"10分钟后，千年树妖·鲜血将在嚎哭密林刷新。") : U8(u8"30分钟后，千年树妖·鲜血将在嚎哭密林刷新。"))
        : (lead==10 ? U8(u8"10分钟后，千年树妖·凋零将在嚎哭密林刷新。") : U8(u8"30分钟后，千年树妖·凋零将在嚎哭密林刷新。"));
    if (CCliMessageHandler::GetInstance().DoMSChatMessage(CHAT_SYSTEM_ID,"",cctServer,cltLighting,0,
        FALSE,notice,static_cast<int>(strlen(notice)+1))) {
        state.sentNotices|=bit;
        dirty=true;
        Save();
    }
}

void GrowEssence(INT64 at)
{
    if (!Open(at) || at<nextEssence)
        return;
    auto* scene=FirstLine(105);
    if (!scene)
        return;
    nextEssence=at+20*60;
    auto& world=CGameWorld::GetInstance();
    if (outdoorEssence.empty())
        outdoorEssence.resize(EssencePoints.size());
    const unsigned start=g_Random(static_cast<int>(EssencePoints.size()));
    for (unsigned i=0;i<EssencePoints.size();++i) {
        const unsigned slot=(i+start)%EssencePoints.size();
        if (outdoorEssence[slot] && world.FindDoodad(outdoorEssence[slot]))
            continue;
        const auto& pos=EssencePoints[slot];
        auto* spawned=scene->SpawnDoodad(Essence,pos[0],pos[1],pos[2],0);
        if (spawned) {
            outdoorEssence[slot]=spawned->GetObjID();
            return;
        }
    }
}
}

const char* Dialog(CRole* role,CNpc* npc)
{
    const auto side=SideOf(npc);
    const int officer=Officer(npc);
    if (!side && officer!=AncientTree)
        return nullptr;
    if (!EnsureReady())
        return U8(u8"群岛争锋暂时无法读取上次记录，请稍后再来。");
    if (officer==AncientTree)
        return U8(u8"<#SO:1>查看下次活动时间<#SO/><#SO:2>查看个人贡献<#SO/><#SO:3>查看阵营总分<#SO/><#SO:5>染血之锋排行<#SO/><#SO:6>神树守护排行<#SO/><#SO:7>本周战况<#SO/><#INS:S96>关于群岛争锋<#INS/>");
    const auto* member=Lookup(role);
    if (!member || !member->side)
        return side==Blood ? U8(u8"<#SO:1>加入染血之锋<#SO/><#INS:S96>关于群岛争锋<#INS/>")
            : U8(u8"<#SO:1>加入神树守护<#SO/><#INS:S96>关于群岛争锋<#INS/>");
    if (member->side!=side)
        return U8(u8"你已经加入了另一方阵营。");
    return U8(u8"<#SO:1>查看我的本轮贡献<#SO/><#SO:2>申请退出阵营<#SO/><#INS:S96>关于群岛争锋<#INS/>");
}

bool Select(CRole* role,CNpc* npc,int option,int& result)
{
    const auto side=SideOf(npc);
    const auto officer=Officer(npc);
    if (!side && officer!=AncientTree)
        return false;
    if (result=role->CanInteract(npc);result!=errSuccess || !EnsureReady())
        return true;
    Tick();
    auto& handler=CCliMessageHandler::GetInstance();
    auto reply=[&](const char* msg) { handler.DoOpenDialog(role,npc->GetObjID(),msg); };
    auto* member=Lookup(role);
    const auto at=Now();
    if (option==1 && side && (!member || !member->side)) {
        if (member && at<member->canRejoinAt) {
            reply(U8(u8"退出阵营未满24小时，暂时无法加入。"));
        } else if (member || state.members.size()<MaxMemberships) {
            auto& selected=state.members[role->GetObjID()];
            selected.side=side;
            selected.name=role->GetName();
            dirty=true;
            if (!Save()) {
                selected.side=None;
                reply(U8(u8"阵营记录暂时无法保存，请稍后重试。"));
                return true;
            }
            role->SetVariable(FactionGuideVariable,1);
            reply(side==Blood ? U8(u8"你已加入染血之锋。") : U8(u8"你已加入神树守护。"));
        }
    } else if (option==2 && side && member && member->side==side) {
        reply(U8(u8"退出后24小时内无法重新加入。<#SO:4>确认退出<#SO/>"));
    } else if (option==4 && side && member && member->side==side) {
        const auto previous=*member;
        member->side=None;
        member->canRejoinAt=at+SecondsPerDay;
        member->roundScore=0;
        dirty=true;
        if (!Save()) { *member=previous; reply(U8(u8"退出记录尚未保存，请稍后重试。")); return true; }
        reply(U8(u8"你已退出本阵营。"));
    } else if (!side && (option==5 || option==6)) {
        const int selected=option==5 ? Blood : Guard;
        std::vector<std::pair<int,UINT32>> rows;
        for (const auto& [id,candidate]:state.members)
            if (candidate.side==selected && candidate.roundScore>0)
                rows.emplace_back(-candidate.roundScore,id);
        std::sort(rows.begin(),rows.end());
        std::string text=selected==Blood ? U8(u8"染血之锋本轮贡献榜") : U8(u8"神树守护本轮贡献榜");
        std::size_t own=0;
        for (std::size_t i=0;i<rows.size();++i) {
            if (rows[i].second==role->GetObjID()) own=i+1;
            if (i>=10) continue;
            const auto& candidate=state.members.at(rows[i].second);
            text+="\n"+std::to_string(i+1)+". "+(candidate.name.empty()?std::to_string(rows[i].second):candidate.name)+" "+std::to_string(-rows[i].first);
        }
        if (rows.empty()) text+=U8(u8"\n暂无贡献记录。");
        text+=U8(u8"\n我的排名：")+(own?std::to_string(own):std::string(U8(u8"未上榜")));
        reply(text.c_str());
    } else if (!side && option==7) {
        std::string text=U8(u8"本周胜场　染血之锋：")+std::to_string(state.wins[Blood])+U8(u8"　神树守护：")+std::to_string(state.wins[Guard]);
        text+=U8(u8"\n我的本周贡献：")+std::to_string(member?member->weeklyScore:0);
        text+=U8(u8"\n周四 ")+std::to_string(WeeklyHour)+":"+(WeeklyMinute<10?"0":"")+std::to_string(WeeklyMinute)+U8(u8" 按胜场决定树妖，平局不刷新。每日最多 ")+std::to_string(DailyRounds)+U8(u8" 轮，先到 ")+std::to_string(WinScore)+U8(u8" 分获胜。");
        reply(text.c_str());
    } else if (option==3 && !side) {
        std::string text=U8(u8"染血之锋：");
        text+=std::to_string(state.points[Blood]);
        text+=U8(u8"　神树守护：");
        text+=std::to_string(state.points[Guard]);
        reply(text.c_str());
    } else if ((option==1 && side) || (option==2 && !side)) {
        std::string text=U8(u8"本轮贡献：");
        text+=std::to_string(member ? member->roundScore : 0);
        text+=U8(u8"　今日个人贡献：");
        text+=std::to_string(member ? member->personalDayScore : 0);
        reply(text.c_str());
    } else if (option==1 && !side) {
        if (Open(at))
            reply(U8(u8"群岛争锋正在进行。"));
        else if (state.round<DailyRounds && state.restartAt>at &&
                 DayKey(Local(state.restartAt))==state.day) {
            std::string text=U8(u8"距离下一轮还有 ")+std::to_string((state.restartAt-at+59)/60)+U8(u8" 分钟。");
            reply(text.c_str());
        } else
            reply((U8(u8"每日首轮群岛争锋于 ")+std::to_string(StartHour)+U8(u8" 点开启。")).c_str());
    }
    return true;
}

bool CanGather(CRole* role,int id)
{
    if ((id!=Mushroom && id!=Essence) || !InIslands(role))
        return true;
    if (id==Mushroom && NeedsMushroom(role))
        return true;
    auto* member=Lookup(role);
    if (member && (member->side==Guard || (member->side==Blood && id==Essence)))
        return true;
    auto* message=U8(u8"你的阵营无法采集这个物品。");
    CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(), "", 0, role->GetObjID(),
        cltNormal, message, static_cast<int>(strlen(message)+1));
    return false;
}

void Gathered(CRole* role,int id)
{
    if (id==Essence) {
        auto* member=Lookup(role);
        if (member && member->side)
            AddScore(role,member->side,EssenceScore);
    } else if (id==Mushroom) {
        if (InIslands(role) && NeedsMushroom(role))
            role->SetVariable(MushroomGuideVariable,role->GetVariable(MushroomGuideVariable)+1);
        AddScore(role,Guard,MushroomScore);
    }
}

void Killed(CRole* role,CNpc* npc)
{
    bearSpots.erase(npc->GetObjID());
    if (!role || !npc->GetNpcData() || npc->IsSummoned() || npc->GetHostID() || npc->IsPet() ||
        npc->GetScene()!=role->GetScene() || !InIslands(role))
        return;
    switch (npc->GetNpcData()->nTemplateID) {
    case 2769: AddScore(role,Blood,BearScore); break;
    case 2763: AddScore(role,Blood,InvaderScore); break;
    case 2770: AddScore(role,Guard,InvaderScore); break;
    }
}

void Tick()
{
    if (!EnsureReady())
        return;
    const auto at=Now();
    const auto when=Local(at);
    const auto day=DayKey(when);
    if (state.day!=day) {
        state.day=day;
        state.round=0;
        state.restartAt=0;
        ResetScores(true);
        dirty=true;
    }
    Weekly(at,when);
    auto start=ThursdaySpawn(when);
    if (when.tm_wday==Thursday && at<start)
        start-=7*SecondsPerDay;
    const int week=DayKey(Local(start));
    if (state.week!=week) {
        state.week=week;
        state.wins={};
        for (auto& [_,member]:state.members) member.weeklyScore=0;
        dirty=true;
    }
    if (when.tm_hour>=StartHour && state.round<DailyRounds &&
        (!state.round || (state.restartAt && at>=state.restartAt))) {
        ++state.round;
        state.restartAt=0;
        ResetScores(false);
        dirty=true;
    }
    if (dirty && at>=lastSaved+5) Save();
    if (at>=nextRewardAttempt) {
        nextRewardAttempt=at+5;
        DeliverRewards();
    }
    GrowEssence(at);
}

void BearTick(CNpc* npc)
{
    if (!npc->GetNpcData() || npc->GetNpcData()->nTemplateID!=2769 || !npc->GetScene() ||
        npc->GetScene()->GetSceneTempID()!=105 || npc->IsDead() || npc->IsSummoned())
        return;
    const auto at=Now();
    auto& spot=bearSpots[npc->GetObjID()];
    if (spot.actor!=npc) {
        spot={npc,0,at+600};
        return;
    }
    if (spot.growAt>at)
        return;
    // The real bear remains present for another respawn interval before it grows a second mushroom.
    spot.growAt=at+600;
    if (spot.mushroom && CGameWorld::GetInstance().FindDoodad(spot.mushroom))
        return;
    auto* spawned=npc->GetScene()->SpawnDoodad(Mushroom,npc->GetX(),npc->GetY(),npc->GetZ(),0);
    if (spawned)
        spot.mushroom=spawned->GetObjID();
}

void Flush() { if (loaded && dirty) Save(); }

bool CanAcceptDaily(CRole* role,int quest)
{
    if (quest!=BloodDailyQuest && quest!=GuardDailyQuest)
        return true;
    const auto* member=Lookup(role);
    return member && (quest==BloodDailyQuest ? member->side==Blood : member->side==Guard);
}

int DailyContribution(CRole* role)
{
    const auto* member=Lookup(role);
    return member && member->side && state.day==DayKey(Local(Now())) ? member->personalDayScore : 0;
}

std::uint32_t PendingBossTime(const CScene* scene,int templateId)
{
    if (!ready || state.spawned || (templateId!=CrimsonTree && templateId!=WitheredTree) ||
        state.weeklyBoss!=templateId)
        return 0;
    const auto at=Now();
    const auto when=Local(at);
    const auto spawn=ThursdaySpawn(when);
    if (when.tm_wday!=Thursday || std::abs(state.plannedAt)!=DayKey(Local(spawn)) || at>=spawn || at<spawn-1800)
        return 0;
    return (!scene || scene==FirstLine(106)) ? static_cast<std::uint32_t>(spawn) : 0;
}
}
