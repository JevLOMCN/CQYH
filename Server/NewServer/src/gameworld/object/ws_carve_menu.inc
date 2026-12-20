#include "ws_carve_names.inc"
        constexpr int slots[]={NES_NECK,NES_SHOULDER,NES_JADE,NES_HONOR};
        constexpr const char8_t* labels[]={u8"项链",u8"肩甲",u8"玉佩",u8"勋章"};
        constexpr int stones[]={21001,21002,21004,21005,21003,21006,21007};
        const int job=role->GetClass();
        if(job<0||job>=7)return errItemCannotUse;
        struct Quote { UINT32 session,npc,expires; INT64 guid; int action,oldRune; };
        static std::map<UINT32,Quote> quotes;
        const auto now=UINT32(CGameWorld::GetInstance().GetGameTime());
        const auto uid=role->GetObjID();
        auto quoted=quotes.extract(uid);
        auto name=[](int tid){for(auto& n:gearNames)if(tid==n.id)return n.name;return u8"不支持刻印";};
        std::u8string page;
        auto link=[&](int code,std::u8string title){
            auto s=std::to_string(code);
            page+=u8"<#SO:";page.append(s.begin(),s.end());page+=u8">"+title+u8"<#SO/>";
        };
        if(!op||op==841000){
            page=u8"选择已穿戴的装备激活铭文刻印。每次需要1000灵符及5颗本职业非绑定铭文石，勋章需要10颗。";
            for(int i=0;i<4;i++){
                auto* it=bag->GetItem(CONSLOT_EQUIPPED,slots[i]);
                link(841100+i*100,std::u8string(labels[i])+u8" · "+(it?name(it->m_iteminfo.m_nTemplateID):u8"未穿戴"));
            }
            page+=u8"<#INS:S57>铭文刻印说明<#INS/>";
            return say(page.c_str());
        }
        if(op<841100||op>=845100)return errItemInvalidPos;
        const int action=(op-841100)/1000,i=(op-841100)%1000/100,k=(op-841100)%100;
        if(i>=4||action>2)return errItemInvalidPos;
        const int slot=slots[i],base=841100+i*100;
        auto* it=bag->GetItem(CONSLOT_EQUIPPED,slot);
        if(!it||!it->m_bAttrEffective)return say(u8"请先穿戴此部位可生效的装备。<#SO:841000>返回部位列表<#SO/>");
        auto& info=it->m_iteminfo;
        bool eligible=false;
        for(auto& n:gearNames)if(n.id==info.m_nTemplateID)eligible=true;
        if(!eligible)return say(u8"这件装备不支持刻印。<#SO:841000>返回部位列表<#SO/>");
        page=name(info.m_nTemplateID);
        page+=u8"　当前铭文：";
        if(!info.m_wRune[0])page+=u8"无";
        for(auto& s:seals)if(s.id==info.m_wRune[0])page+=s.name;
        const int count=4;
        int index=0;
        for(auto& s:seals){
            if(s.job!=job)continue;
            int j=index++;
            if(!action){
                if(j/count==k)link(base+1000+j,s.name);
                continue;
            }
            if(j!=k)continue;
            if(action==1){
                if(info.m_wRune[0]==s.id)return say(u8"该铭文已激活。<#SO:841000>返回部位列表<#SO/>");
                std::erase_if(quotes,[&](auto& entry){return entry.second.expires<now;});
                quotes[uid]={role->GetSessionID(),npc->GetObjID(),now+30,INT64(info.m_llGuid),op+1000,info.m_wRune[0]};
                page+=slot==NES_HONOR?u8"<br>消耗1000灵符、10颗本职业非绑定铭文石，覆盖原铭文。":u8"<br>消耗1000灵符、5颗本职业非绑定铭文石，覆盖原铭文。";
                link(op+1000,std::u8string(u8"确认激活 · ")+s.name);
                link(base+k/count,u8"取消");
                return say(page.c_str());
            }
            if(!quoted||quoted.mapped().session!=role->GetSessionID()||quoted.mapped().npc!=npc->GetObjID()||
               quoted.mapped().expires<now||quoted.mapped().action!=op||quoted.mapped().guid!=INT64(info.m_llGuid)||
               quoted.mapped().oldRune!=info.m_wRune[0])return say(u8"装备已变化或确认已过期。<#SO:841000>重新选择<#SO/>");
            int rc=bag->WsTownService(102,slot,stones[job],s.id);
            page=rc==errSuccess?std::u8string(u8"刻印成功，已激活 ")+s.name:u8"刻印失败，请检查灵符、非绑定铭文石和其他部位的重复铭文。";
            link(841000,u8"返回部位列表");
            return say(page.c_str());
        }
        if(action||k*count>=index)return errItemInvalidPos;
        if(k)link(op-1,u8"上一页");
        if((k+1)*count<index)link(op+1,u8"下一页");
        link(841000,u8"返回部位列表");
        return say(page.c_str());
