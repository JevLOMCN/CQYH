#ifndef _ROBOT
namespace {
int GatherTier(CRole* role,CScene* scene,INT64 x,INT64 y,INT64 z){
    if(!role||!scene||role->IsDead())return 0;
    const auto* data=scene->GetSceneData();
    const ZONE_DATA* zone=nullptr;const GRID_DATA* cell=nullptr;
    if(!data||!scene->GetLowerGrid(x,y,z,zone,cell)||!cell)return 0;
    const int map=scene->GetSceneTempID();
    int tier=cell->uMineLevel==2?2:1;
    if(!cell->bMine&&!cell->uMineLevel){
        // Stone mine has configured drop groups but no PHX ore flags.
        if(map!=131||cell->bOutOfPoly||cell->bBlockMove||cell->uPkType==gptSafe)return 0;
    }
    if(!data->MineDrop[tier][0].nDropGroupID)return 0;
    const auto* w=role->GetItemBag()->GetItem(CONSLOT_EQUIPPED,NES_MAIN_HAND);
    if(!w||w->m_iteminfo.m_nCurDur<=0)return 0;
    const int id=w->m_pTemplate->m_nTemplateID;
    if(map==131)return id==99900007||id==99900041?tier:0;
    return id>0&&(id==data->nMineItemID1||id==data->nMineItemID2)?tier:0;
}
}
#endif
