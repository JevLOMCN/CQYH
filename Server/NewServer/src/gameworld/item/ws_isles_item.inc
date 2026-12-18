{
    const int id=item->m_pTemplate->m_nTemplateID;
    if(id==90407 || id==2368 || (id>=755&&id<=757)){
        if(id==90407){
            if(GetFreeSlots(CONSLOT_DEFAULT)<=0)return errItemBagFull;
            const int rewards[]={755,756,757,2368};
            const int code=AddItem(rewards[g_Random(4)],1,ITEMLOG_EXCHANGE,90407,TRUE);
            if(code!=errSuccess)return code;
        }else if(id==2368){
            if(!m_pOwner->GetScene()||m_pOwner->GetPetCount()>=m_pOwner->GetMaxPetCount())return errItemCannotUse;
            for(int i=0;i<m_pOwner->GetPetCount();++i){
                auto* p=CGameWorld::GetInstance().FindNpc(m_pOwner->GetPetNpcID(i));
                if(p&&p->GetNpcData()&&p->GetNpcData()->nTemplateID==2480)return errItemNotReady;
            }
            auto* p=m_pOwner->GetScene()->SpawnPet(2480,m_pOwner->GetX(),m_pOwner->GetY(),m_pOwner->GetZ(),
                m_pOwner->GetFaceDirection(),m_pOwner->GetObjID(),nullptr,soatNoPerforSpawn);
            if(!p)return errItemCannotUse;
            if(!p->TransformToPet(3,0,1,7,CONVERT_TIME(7200000),0)||!m_pOwner->AddPet(p->GetObjID(),3)){
                p->SetGenerateDrop(FALSE);p->Die(cdrSilent);p->RemoveCorpse();return errItemCannotUse;
            }
        }else{
            for(int i=43341;i<=43343;++i)if(m_pOwner->GetFirstAura(i))return errItemNotReady;
            auto* a=CSpellConfig::GetInstance().FindAuraTemplate(43341+id-755);
            if(!a||!m_pOwner->AppendAura(a,m_pOwner,m_pOwner->GetObjID(),nullptr,CONVERT_TIME(3600000),1,0,0))
                return errItemCannotUse;
        }
        _OnUseItemSuccess(conslot,itemslot,item);
        return errSuccess;
    }
}
