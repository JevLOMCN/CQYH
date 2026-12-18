from pathlib import Path
import sys
root=Path(sys.argv[1])/'Server/NewServer/src/gameworld'
dest=Path(sys.argv[2])/'Server/NewServer/src/gameworld'
changes={}
def hook(file,a,b):
 x=changes.get(file,(root/file).read_bytes())
 assert x.count(a.encode())==1,(file,a)
 changes[file]=x.replace(a.encode(),b.encode())
a='#include "ws_catalog_item_bundles.h"'
hook('item/item_bag.cpp',a,a+'\nnamespace cqyh::rift::guild_week {int Node();}')
a='namespace guild_week {'
hook('object/ws_guild_week.inc',a,a+'\nint Node(){return guild_events::Config().node;}')
p='item/ws_catalog_item_use.inc'
a='    if (const auto* bundle=cqyh::catalog_bundles::Find(item->m_pTemplate->m_nTemplateID))'
hook(p,a,'''    // Use the existing all-or-nothing gift delivery path. Require both slots
    // before the optional roll so one empty slot cannot be used to reroll.
    cqyh::catalog_bundles::Bundle guildGift{1505009};
    int guildExperience=0;
    const auto* bundle=cqyh::catalog_bundles::Find(item->m_pTemplate->m_nTemplateID);
    if(item->m_pTemplate->m_nTemplateID==1505009){
        const int node=cqyh::rift::guild_week::Node();
        if(node<1||node>5)return errItemCannotUse;
        if(GetFreeSlots(CONSLOT_DEFAULT)<2)return errItemBagFull;
        constexpr int runePercent=10,redMoonExperience=50000;
        guildGift.awards[0]=cqyh::catalog_bundles::Item(140001,node,true);
        if(g_Random(100)<runePercent)guildGift.awards[1]=cqyh::catalog_bundles::RuneForClass(1,true);
        if(node>=3)guildExperience=redMoonExperience;
        bundle=&guildGift;
    }
    if(bundle)''')
a='        if (bundle->extraExp) m_pOwner->AddExtraExp(bundle->extraExp);'
hook(p,a,a+'\n        if(guildExperience)m_pOwner->AddExp(guildExperience,FALSE,FALSE);')
changes[p]=b'{\n'+changes[p]+b'\n}\n'
for file,data in changes.items():
 p=dest/file
 p.parent.mkdir(exist_ok=True,parents=True)
 p.write_bytes(data)
