#include "tabfile.h"
#include "attr_modifier.h"
#include "excellent_effects.h"
#include "equipment_extra.h"
#include "chat_def.h"
#include "ws_excellent_refine_npc.h"
#include "ws_excellent_legacy_types.h"

namespace WsExcellentRefine {
struct Cost { int item[2]{},count[2]{},gold=0; };
struct Equipment { int maximum=0,cls=-1,mask=0;Cost costs[3]; };
struct Attribute { int id=0,group=0,skill=0,rate[3][3]{};unsigned classes=0,equipment=0;std::string description; };
struct Settings {
    bool valid=false,enabled=false;int countMode=0,ttl=0;
    std::map<int,Equipment> equipment;std::vector<Attribute> attributes;
};
const Settings& Config() {
    static const Settings settings=[] {
        Settings result;char path[1024];CTabFile policy,consume,pool;
        const char* root=CGameWorld::GetInstance().GetConfigPath();
        snprintf(path,sizeof(path),"%s/setting/excellent_refine_policy.txt",root);
        if(!policy.Init(path,1))return result;
        int enabled=0;
        if(!policy.ReadData("Enabled",0,enabled)||!policy.ReadData("CountMode",0,result.countMode)||
           !policy.ReadData("PreviewLifetimeMs",0,result.ttl)||
           (enabled!=0&&enabled!=1)||result.countMode!=1||result.ttl<1000||result.ttl>3600000)return Settings{};
        snprintf(path,sizeof(path),"%s/setting/excellent_refine_consume.txt",root);
        if(!consume.Init(path,1))return result;
        for(int row=0;row<consume.GetRowCount();++row){
            int id=0;Equipment equip;
            if(!consume.ReadData("Equip_ID",row,id))return Settings{};
            if(!id)continue;
            if(!consume.ReadData("Refine_CountMax",row,equip.maximum)||equip.maximum<1||equip.maximum>5)return Settings{};
            if(!consume.ReadData("PoolClass",row,equip.cls)||!consume.ReadData("ClassMask",row,equip.mask)||equip.cls < -1||equip.cls>6||equip.mask<=0||equip.mask>127||(equip.cls>=0&&equip.mask!=(1u<<equip.cls)))return Settings{};
            for(int lock=0;lock<3;++lock){
                const std::string prefix=lock?"Lock"+std::to_string(lock)+"_":"";
                for(int i=0;i<2;++i){
                    if(!consume.ReadData((prefix+"Refine_Item"+std::to_string(i+1)+"ID").c_str(),row,equip.costs[lock].item[i])||
                       !consume.ReadData((prefix+"Refine_Item"+std::to_string(i+1)+"Cnt").c_str(),row,equip.costs[lock].count[i]))return Settings{};
                    const int item=equip.costs[lock].item[i],count=equip.costs[lock].count[i];
                    if((item==0)!=(count==0)||count<0||count>32767)return Settings{};
                }
                auto& cost=equip.costs[lock];
                if(!consume.ReadData((prefix+"Refine_Money").c_str(),row,cost.gold)||cost.gold<=0||cost.gold>2000000000||
                   cost.item[0]<111140||cost.item[0]>111142||cost.count[0]<=0||
                   (lock==0&&cost.item[1])||(lock==1&&cost.item[1]!=111143)||(lock==2&&cost.item[1]!=111144))return Settings{};
            }
            if(!result.equipment.emplace(id,equip).second)return Settings{};
        }
        snprintf(path,sizeof(path),"%s/setting/excellent_refine_attribute.txt",root);
        if(!pool.Init(path,1))return result;
        const char* classes[]={"IsWarriorItem","IsMageItem","IsRogueItem","IsArcherItem","IsTaoistItem","IsSpearItem","IsSorcererItem"};
        const char* types[]={"IsWeapon","IsHat","IsShoulderArmor","IsChestArmor","IsWristArmor","IsBelt","IsShoes","IsCloak","IsNecklace","IsRing","IsBracelet","IsHonor","IsJade","IsOffhand"};
        std::set<int> ids;
        for(int row=0;row<pool.GetRowCount();++row){
            Attribute attr;if(!pool.ReadData("AttributeId",row,attr.id))return Settings{};
            if(!attr.id)continue;
            if(attr.id<1||attr.id>65535||!ids.insert(attr.id).second)return Settings{};
            if(!pool.ReadData("TypeGroup",row,attr.group)||!pool.ReadData("IsSkillAttribute",row,attr.skill)||attr.group<=0||(attr.skill!=0&&attr.skill!=1))return Settings{};
            for(int level=0;level<3;++level)for(int lock=0;lock<3;++lock){
                const auto column="Lock"+std::to_string(lock)+"RefineRate_Level"+std::to_string(level+1);
                if(!pool.ReadData(column.c_str(),row,attr.rate[level][lock])||attr.rate[level][lock]<0||attr.rate[level][lock]>100000000)return Settings{};
            }
            for(int i=0;i<7;++i){int yes=0;if(!pool.ReadData(classes[i],row,yes)||(yes!=0&&yes!=1))return Settings{};if(yes)attr.classes|=1u<<i;}
            for(int i=0;i<14;++i){int yes=0;if(!pool.ReadData(types[i],row,yes)||(yes!=0&&yes!=1))return Settings{};if(yes)attr.equipment|=1u<<i;}
            char description[512]{};if(!pool.ReadData("AttrDesc",row,description,sizeof(description)))return Settings{};attr.description=description;
            result.attributes.push_back(attr);
        }
        if(result.equipment.empty()||result.attributes.size()!=410)return Settings{};
        result.enabled=enabled!=0;result.valid=true;return result;
    }();return settings;
}
bool Executable(int id) {
    const auto* data=CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(id);
    if(!data||data->m_nNodeID<=0||!data->m_nKey)return false;
    if(data->m_nKey==385&&!cqyh::excellent::ReadyAttribute(id))return false;
    if(data->m_nKey==386&&!cqyh::equipment_extra::ReadyAttribute(id))return false;
    const auto* implementation=GetModifierFunction(mttCharacter,data->m_nKey);
    return implementation&&implementation->ImplFunc&&implementation->Rollback;
}
struct Preview {
    CRole* owner=nullptr;UINT32 role=0,session=0;CScene* scene=nullptr;INT64 until=0;
    int receipt=0;INT64 created=0;int lockA=-1,lockB=-1;
    UINT8 slot=0;ItemInfo before;UINT16 attributes[5]{};
};
std::map<UINT32,Preview>& Previews(){static auto* value=new std::map<UINT32,Preview>;return *value;}
bool Same(const ItemInfo& a,const ItemInfo& b){
    if(a.m_llGuid!=b.m_llGuid||a.m_nTemplateID!=b.m_nTemplateID||a.m_byConSlot!=b.m_byConSlot||a.m_byItemSlot!=b.m_byItemSlot||
       a.m_nCurDur!=b.m_nCurDur||a.m_nMaxDur!=b.m_nMaxDur||a.m_byBindType!=b.m_byBindType||a.m_Exclusive!=b.m_Exclusive||
       a.m_byIdentified!=b.m_byIdentified||a.m_dwRoleID!=b.m_dwRoleID||a.m_dwCostMoney!=b.m_dwCostMoney||a.m_byLuck!=b.m_byLuck||
       a.m_byLevelupTimes!=b.m_byLevelupTimes||a.m_byLevelupPhyPoint!=b.m_byLevelupPhyPoint||a.m_byLevelupMagPoint!=b.m_byLevelupMagPoint||
       a.m_byLevelupTaoPoint!=b.m_byLevelupTaoPoint||a.m_byLevelupTypeHidden!=b.m_byLevelupTypeHidden||a.m_byLevelupPointHidden!=b.m_byLevelupPointHidden||
       a.m_dwSocketCombination!=b.m_dwSocketCombination)return false;
    for(unsigned i=0;i<5;++i)if(a.GetRandomAttribute(i)!=b.GetRandomAttribute(i))return false;
    for(unsigned i=0;i<6;++i)if(a.m_wRune[i]!=b.m_wRune[i])return false;
    for(unsigned i=0;i<3;++i)if(a.m_nSoulID[i]!=b.m_nSoulID[i])return false;
    return true;
}
const char* Description(int id){for(const auto& attr:Config().attributes)if(attr.id==id)return attr.description.c_str();return nullptr;}
// Use the same table as equipment tooltips, including skill tier values.
std::string Describe(const Preview& p){
    static const auto tips=[]{
        std::map<int,std::string> t;
        CTabFile table;char path[1024]{};
        snprintf(path,sizeof(path),"%s/setting/attribute.txt",CGameWorld::GetInstance().GetConfigPath());
        if(table.Init(path,1))for(int i=0;i<table.GetRowCount();++i){
            int id=0;char tip[512]{};
            if(table.ReadData("AttributeID",i,id)&&id>0&&table.ReadData("Tip",i,tip,sizeof(tip))&&*tip)t[id]=tip;
        }
        return t;
    }();
    std::string s=reinterpret_cast<const char*>(u8"洗炼预览 第");
    s+=std::to_string(p.slot+1)+reinterpret_cast<const char*>(u8"格");
    for(auto id:p.attributes)if(id){
        s+="  ";
        const auto it=tips.find(id);
        if(it!=tips.end())s+=it->second;
        else s+="#"+std::to_string(id);
    }
    return s;
}
void NotReady(CRole* role,int attribute){
    std::string text=reinterpret_cast<const char*>(u8"该装备的完整洗炼属性尚未全部开放");
    if(const char* description=Description(attribute)){text+=reinterpret_cast<const char*>(u8"（");text+=description;text+=reinterpret_cast<const char*>(u8"）");}
    text+=reinterpret_cast<const char*>(u8"，本次未消耗材料或金币。");
    CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,text.c_str(),static_cast<INT32>(text.size()+1));
}
}

void CItemBag::WsClearExcellentRefine(){if(m_pOwner)WsExcellentRefine::Previews().erase(m_pOwner->GetObjID());}
INT32 CItemBag::WsExcellentRefine(UINT8 slot,INT32 firstLock,INT32 secondLock,bool confirm,UINT16 out[5]) {
    using namespace WsExcellentRefine;
    for(unsigned i=0;i<5;++i)out[i]=0;
    if(!m_pOwner||!m_pOwner->GetScene())return errItemCannotUse;
    if(m_pOwner->IsDead())return errItemRoleDead;
    if(m_pOwner->GetMoveState()==CMS_STALL)return errItemStall;
    if(m_pOwner->GetTrade()->IsTrading())return errItemTrading;
    if(!_CheckValidItemPos(CONSLOT_DEFAULT,slot))return errItemInvalidPos;
    auto* item=GetItem(CONSLOT_DEFAULT,slot);if(!item||!item->m_pTemplate)return errItemNotFound;
    if(item->m_pTemplate->m_byType!=ITEMTYPE_EQUIP)return errItemTypeMismatch;
    if(item->m_iteminfo.m_byIdentified!=IDENTIFY_TYPE_YES)return errItemNotIdentified;
    const auto& config=Config();if(!config.valid||!config.enabled)return errItemCannotUse;
    const auto& placement=cqyh::excellent_npc::Config();
    if(!placement.valid||!placement.enabled||m_pOwner->GetScene()->GetSceneTempID()!=placement.map)return errNpcNoSuchFunction;
    auto* npc=CGameWorld::GetInstance().FindNpc(m_pOwner->GetInteractNpc());
    if(!npc||!npc->GetNpcData()||npc->GetNpcData()->nTemplateID!=placement.id)return errNpcNoSuchFunction;
    const int interaction=m_pOwner->CanInteract(npc);if(interaction!=errSuccess)return interaction;
    const int type=item->m_pTemplate->m_bySubType;
    if(type<1||type>14)return errItemUnsatisfied;
    const auto price=config.equipment.find(item->m_iteminfo.m_nTemplateID);
    if(price==config.equipment.end())return errItemCannotUse;
    // Current authored equipment identity chooses the pool, never the operator.
    const int cls=price->second.cls;
    if(cls<0){
        const char* text=reinterpret_cast<const char*>(u8"该通用装备的职业洗炼规则尚未开放，本次未消耗材料或金币。");
        CCliMessageHandler::GetInstance().DoChatMessage(m_pOwner->GetSessionID(),"",0,m_pOwner->GetObjID(),cltTvShow,text,static_cast<INT32>(std::strlen(text)+1));
        return errItemCannotUse;
    }
    if(!(item->m_pTemplate->m_byRequireClass&(1u<<cls)))return errItemUnsatisfied;
    auto& states=Previews();const auto now=CGameWorld::GetInstance().GetGameFrame();
    if(confirm){
        auto found=states.find(m_pOwner->GetObjID());if(found==states.end())return errItemCannotUse;
        const Preview preview=found->second;
        if(preview.owner!=m_pOwner||preview.role!=m_pOwner->GetObjID()||preview.session!=m_pOwner->GetSessionID()||preview.scene!=m_pOwner->GetScene()||
           preview.until<now||preview.slot!=slot||!Same(preview.before,item->m_iteminfo))return errItemCannotUse;
        for(unsigned i=0;i<5;++i)if(preview.attributes[i]&&!Executable(preview.attributes[i])){NotReady(m_pOwner,preview.attributes[i]);return errItemCannotUse;}
        states.erase(found);
        INF("excellent confirmed role=%u slot=%u",preview.role,slot);
        for(unsigned i=0;i<5;++i)item->m_iteminfo.SetRandomAttribute(i,preview.attributes[i]);
        CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,item);
        if(item->m_pTemplate->m_byLog)CCliMessageHandler::GetInstance().DoDLChangeItem(m_pOwner->GetServerGroup(),m_pOwner->GetObjID(),ITEMLOG_RANDOMIZE,item->m_iteminfo);
        return errSuccess;
    }
    if(firstLock < -1||firstLock>4||secondLock < -1||secondLock>4||(firstLock>=0&&firstLock==secondLock))return errItemInvalidPos;
    const int locks=(firstLock>=0)+(secondLock>=0),maximum=price->second.maximum;
    // Bind locks to the active preview of this exact item, otherwise use
    // equipped values on first insertion. Never take attribute IDs from the client.
    UINT16 kept[5]{};
    if(locks){
        const auto pending=states.find(m_pOwner->GetObjID());
        const Preview* source=nullptr;
        if(pending!=states.end()){
            const auto& p=pending->second;
            if(p.owner==m_pOwner&&p.role==m_pOwner->GetObjID()&&p.session==m_pOwner->GetSessionID()&&
               p.scene==m_pOwner->GetScene()&&p.slot==slot&&p.before.m_llGuid==item->m_iteminfo.m_llGuid){
                if(p.until<now||p.created>now||!Same(p.before,item->m_iteminfo))return errItemCannotUse;
                source=&p;
            }
        }
        for(int index:{firstLock,secondLock})if(index>=0){
            if(index>=maximum)return errItemInvalidPos;
            const UINT16 value=source?source->attributes[index]:item->m_iteminfo.GetRandomAttribute(index);
            if(!value)return errItemInvalidPos;
            kept[index]=value;
        }
    }
    const Cost& cost=price->second.costs[locks];const int level=cost.item[0]-111140;
    struct Weighted {int id,weight,group,skill;};std::vector<Weighted> choices;INT64 total=0;
    std::vector<Weighted> rare;int rareWeight=0;
    for(const auto& attr:config.attributes){
        const int weight=attr.rate[level][locks];
        if(!weight||!(attr.classes&(1u<<cls))||!(attr.equipment&(1u<<(type-1))))continue;
        if(!Executable(attr.id)){INF("ws_excellent_refine_not_ready role=%u equipment=%d attribute=%d",m_pOwner->GetObjID(),item->m_iteminfo.m_nTemplateID,attr.id);NotReady(m_pOwner,attr.id);return errItemCannotUse;}
        if(attr.id>=61331&&attr.id<=61342){
            if(weight>10000-rareWeight)return errItemCannotUse;
            rareWeight+=weight;rare.push_back({attr.id,weight,attr.group,0});continue;
        }
        choices.push_back({attr.id,weight,attr.group,attr.skill});total+=weight;if(total>2147483647)return errItemCannotUse;
    }
    if(choices.empty()||!total)return errItemCannotUse;
    std::map<int,int> groupCounts;int skillCount=0;
    for(int index:{firstLock,secondLock})if(index>=0){
        const int id=kept[index];int group=0,skill=0;
        for(const auto& attr:config.attributes)if(attr.id==id){group=attr.group;skill=attr.skill;break;}
        if(!group)group=WsExcellentLegacyType(id);
        if(!group||++groupCounts[group]>3||(skill&&++skillCount>1))return errItemCannotUse;
    }

    for(int index:{firstLock,secondLock})if(index>=0&&!Executable(kept[index])){NotReady(m_pOwner,kept[index]);return errItemCannotUse;}
    struct Take {Item* item;UINT8 container,slot;INT32 count,before;};std::vector<Take> takes;
    for(int part=0;part<2;++part){
        if(!cost.item[part])continue;
        const auto* material=GetItemData(cost.item[part]);if(!material||material->m_byDurType!=DURTYPE_STACK)return errItemCannotUse;
        int remaining=cost.count[part];
        for(UINT8 container:{static_cast<UINT8>(CONSLOT_DEFAULT),static_cast<UINT8>(CONSLOT_RESOURCE)})for(const auto& entry:m_cons[container]){
            Item* resource=entry.second;if(!resource||!resource->m_pTemplate||entry.first>=m_con_sizes[container]||resource->m_pTemplate->m_nTemplateID!=cost.item[part]||resource->m_iteminfo.m_nCurDur<=0||remaining<=0)continue;
            const int quantity=(std::min)(remaining,resource->m_iteminfo.m_nCurDur);
            takes.push_back({resource,container,entry.first,quantity,resource->m_iteminfo.m_nCurDur});remaining-=quantity;
        }
        if(remaining)return errItemNotEnough;
    }
    if(GetMoney(MONEYTYPE_02,TRUE)<cost.gold)return errItemNotEnoughMoneytype02;
    Preview preview;preview.owner=m_pOwner;preview.role=m_pOwner->GetObjID();preview.session=m_pOwner->GetSessionID();preview.scene=m_pOwner->GetScene();
    preview.created=now;preview.lockA=firstLock;preview.lockB=secondLock;
    preview.until=now+CONVERT_TIME(config.ttl);preview.slot=slot;preview.before=item->m_iteminfo;
    for(int index:{firstLock,secondLock})if(index>=0)preview.attributes[index]=kept[index];
    // Roll at least one unlocked line, retaining each selected slot.
    const int low=locks+1,count=low+g_Random(maximum-low+1);int generated=locks;
    // The current help promises <=3 of a basic type and <=1 skill trait.
    // Count locked slots too, and prove remaining capacity before selection.
    std::set<int> basicTypes;bool hasSkill=false;
    for(const auto& choice:choices)if(choice.skill)hasSkill=true;else basicTypes.insert(choice.group);
    int capacity=hasSkill?(std::max)(0,1-skillCount):0;
    for(int group:basicTypes)capacity+=(std::max)(0,3-groupCounts[group]);
    if(capacity<count-generated)return errItemCannotUse;
    for(int index=0;index<maximum&&generated<count;++index){
        if(preview.attributes[index])continue;
        // Each eligible rare group owns its own basis-point interval.
        // Locked or previously rolled groups fall through to the normal pool.
        int bp=g_Random(10000);
        for(const auto& v:rare){
            if(bp<v.weight){
                if(!groupCounts[v.group]){
                    preview.attributes[index]=static_cast<UINT16>(v.id);
                    ++generated;++groupCounts[v.group];
                }
                break;
            }
            bp-=v.weight;
        }
        if(preview.attributes[index])continue;
        INT64 available=0;
        for(const auto& choice:choices)if(groupCounts[choice.group]<3&&(!choice.skill||skillCount<1))available+=choice.weight;
        if(available<=0||available>2147483647)return errItemCannotUse;
        int random=g_Random(static_cast<INT32>(available));
        for(const auto& choice:choices){
            if(groupCounts[choice.group]>=3||(choice.skill&&skillCount>=1))continue;
            if(random<choice.weight){preview.attributes[index]=static_cast<UINT16>(choice.id);++generated;++groupCounts[choice.group];skillCount+=choice.skill;break;}
            random-=choice.weight;
        }
    }
    if(generated!=count)return errItemCannotUse;
    // Reserve all state memory before any debit. No callbacks/yields occur
    // between the final precheck and these world-thread inventory mutations.
    for(auto it=states.begin();it!=states.end();)if(it->second.until<now)it=states.erase(it);else ++it;
    auto entry=states.try_emplace(preview.role);const bool existed=!entry.second;const Preview old=entry.first->second;entry.first->second=preview;
    const int paid=SubMoney(MONEYTYPE_02,cost.gold,MONEYLOG_RANDOMIZE_ITEM,0);
    if(paid!=errSuccess){if(existed)entry.first->second=old;else states.erase(entry.first);return paid;}
    // Commit all material quantities together. Unlike sequential DeleteItemId,
    // this path cannot consume material1 and then fail the material2 check.
    for(const auto& take:takes)take.item->m_iteminfo.m_nCurDur=take.before-take.count;
    for(const auto& take:takes){
        const bool empty=take.item->m_iteminfo.m_nCurDur==0;
        if(empty){m_cons[take.container].erase(take.slot);CCliMessageHandler::GetInstance().DoSendItemDelete(m_pOwner,take.container,take.slot);}
        else CCliMessageHandler::GetInstance().DoSendItemChange(m_pOwner,take.item);
        if(take.item->m_pTemplate->m_byLog)CCliMessageHandler::GetInstance().DoDLLogItem(m_pOwner->GetObjID(),m_pOwner->GetServerGroup(),take.item->m_iteminfo.m_llGuid,take.item->m_pTemplate->m_nTemplateID,take.count,ITEMLOG_RANDOMIZE,empty?ITEMACTION_DEL:ITEMACTION_DEC,0);
        if(take.item->m_pTemplate->m_byStat)CCliMessageHandler::GetInstance().DoDLStatItem(m_pOwner->GetServerGroup(),take.item->m_pTemplate->m_nTemplateID,take.count,0);
        if(empty){const BOOL destroyed=CItemMgr::GetInstance().DestroyItem(take.item);LOG_CHECK_ERROR(destroyed);}
    }
    CheckWeight();
    cqyh::achievement::RecordCount(m_pOwner,cqyh::achievement::ExcellentAttributeRefinements);
    INF("excellent preview role=%u item=%d slot=%u count=%d",preview.role,preview.before.m_nTemplateID,slot,generated);
    for(unsigned i=0;i<5;++i)out[i]=preview.attributes[i];
    return errSuccess;
}
