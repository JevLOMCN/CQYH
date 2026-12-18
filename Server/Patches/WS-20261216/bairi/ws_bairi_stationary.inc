// Included inside CCharacter::CanActiveMove, within otNpc.
if(data && m_pcGrid && m_pcGrid->uPkType == gptSafe && GetScene() &&
   GetScene()->GetSceneTempID()==102 && !static_cast<CNpc*>(this)->GetPetType()){
    switch(data->nTemplateID){
        case 4792: case 4795: case 6101: case 6112: case 6126: case 6146:
        case 6152: case 6162: case 6169: case 6192: case 6197: case 6242:
        case 6252: case 6261: case 6307: case 6441: case 6596: case 6601:
        case 6602: case 6603: case 6604: case 6605: case 6606: case 6607:
        case 6609: case 6621: case 6650: case 6693: case 6714: case 6717:
        case 6718: case 6719: case 6720: case 6721: case 6726: case 6728:
        case 6771: case 6783: case 6791: case 6798: case 6809: case 6930:
        case 6988: case 7001: case 7111: case 7119: case 8230: case 8231:
        case 8237: case 8463: case 8464: case 8465: case 9658:
            return FALSE;
    }
}
