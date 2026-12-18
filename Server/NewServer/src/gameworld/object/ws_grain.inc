namespace gathering {
constexpr int Grain=879610,Vein=879611;
int Kind(CRole* r,CNpc* n){
    if(!r||!n||!n->GetNpcData()||!r->GetScene()||n->GetScene()!=r->GetScene()||n->IsDead())return 0;
    const int id=n->GetNpcData()->nTemplateID,map=r->GetScene()->GetSceneTempID();
    if(map==127&&id>=9867&&id<=9872)return Grain;
    return map==105&&id==6314?Vein:0;
}
const char* Dialog(CRole* r,CNpc* n){
    switch(Kind(r,n)){
        case Grain:return Text(u8"公会粮仓。仅本会成员可采集，每分钟可领取一份粮食包。<#SO:879610>采集粮食<#SO/>");
        case Vein:return Text(u8"装备有耐久的鹤嘴锄或玄铁锄后可开采铁料。<#SO:879611>采集铁料<#SO/>");
        default:return nullptr;
    }
}
std::map<std::pair<UINT32,int>,UINT32> nextGather;
bool Select(CRole* r,CNpc* n,int op,int& result){
    if(op!=Grain&&op!=Vein)return false;
    result=errNpcNotFound;
    if(Kind(r,n)!=op)return true;
    result=r->CanInteract(n);if(result!=errSuccess)return true;
    if(op==Grain&&(!r->GetGuildID()||r->GetGuildID()!=r->GetScene()->GetSceneID())){
        Say(r,n,u8"请前往自己公会的属地采集。");return true;
    }
    const auto now=CGameWorld::GetInstance().GetGameTime();
    const auto key=std::make_pair(r->GetObjID(),op);
    auto it=nextGather.find(key);
    if(it!=nextGather.end()&&it->second>now){Say(r,n,u8"资源尚未恢复，请稍候。");return true;}
    auto* bag=r->GetItemBag();
    if(bag->GetFreeSlots(CONSLOT_DEFAULT)<=0){result=errItemBagFull;return true;}
    int tool=0;
    if(op==Vein){
        auto* w=bag->GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
        if(!w||w->m_iteminfo.m_nCurDur<=0||((tool=w->m_pTemplate->m_nTemplateID)!=99900007&&tool!=99900041)){
            Say(r,n,u8"请先装备有耐久的鹤嘴锄或玄铁锄。");return true;
        }
    }
    result=bag->AddItem(op==Grain?120001:120004,1,ITEMLOG_MINE,n->GetObjID(),FALSE);
    if(result==errSuccess){
        if(tool)LOG_CHECK_ERROR(bag->LoseMineDur(tool));
        nextGather[key]=now+60;
        Say(r,n,op==Grain?u8"获得粮食包一份。":u8"获得铁料包一份。");
    }
    return true;
}
void Tick(CScene* s){
    if(s->GetSceneTempID()!=142||!s->GetRoleCount())return;
    const auto now=CGameWorld::GetInstance().GetGameTime();
    static std::map<UINT32,UINT32> spawn;
    auto& next=spawn[s->GetSceneID()];
    if(now<next)return;
    next=now+12;
    for(auto i=nextGather.begin();i!=nextGather.end();)
        if(i->second<=now)i=nextGather.erase(i);else ++i;
    // 142-3501: five distinct farm cells. Lifetime is eight seconds.
    for(int x=943;x<=947;++x){
        const INT64 X=x*GRID_WIDTH+GRID_WIDTH/2,Y=(1485-x)*GRID_WIDTH+GRID_WIDTH/2;
        const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;
        if(s->GetLowerGrid(X,Y,4095LL*GRID_LAYER_HEIGHT,zone,grid)&&grid&&!grid->bOutOfPoly&&!grid->bBlockMove)
            s->SpawnDoodad(3501,X,Y,INT64(grid->uLowLayer)*GRID_LAYER_HEIGHT,0);
    }
}
}
