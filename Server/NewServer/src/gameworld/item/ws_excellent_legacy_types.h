inline int WsExcellentLegacyType(int id){
    const auto* data=CDataManager<ATTRIBUTE_DATA>::GetInstance().GetData(id);
    if(!data||data->m_nKey!=cmi_A)return 0;
    switch(data->m_nParam[0]){
    case catAccurate:return 1;
    case catAgility:return 2;
    case catArcheryAtk:return 5;
    case catMagAtk:return 11;
    case catMagDef:return 12;
    case catMagDodge:return 13;
    case catMaxArcheryAtk:return 16;
    case catMaxHp:return 17;
    case catMaxMagAtk:return 18;
    case catMaxMagDef:return 19;
    case catMaxMp:return 20;
    case catMaxPhyAtk:return 21;
    case catMaxPhyDef:return 22;
    case catMaxStabAtk:return 23;
    case catMaxTaoAtk:return 24;
    case catPhyAtk:return 25;
    case catPhyDef:return 26;
    case catStabAtk:return 31;
    case catTaoAtk:return 32;
    default:return 0;
    }
}
