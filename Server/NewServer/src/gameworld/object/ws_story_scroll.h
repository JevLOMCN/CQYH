#pragma once

namespace cqyh::story_scroll {
// Green achievement.txt ConditionType0=adGetItem. A collection is awarded
// only by the ordinary server-side check of all its prerequisite records.
struct Entry { int item; int achievement; int collection; };
inline constexpr Entry entries[] = {
    {90176,57,60},{90177,58,60},{90178,59,60},
    {90179,61,64},{90180,62,64},{90181,63,64},
    {90168,65,68},{90172,66,68},{90173,67,68},
    {90167,69,73},{90169,70,73},{90170,71,73},{90171,72,73}
};
inline constexpr const Entry* Find(int item)
{
    for (const auto& e : entries)
        if (e.item == item) return &e;
    return nullptr;
}

template<class Achievements>
void OnAcquired(Achievements& list, int item)
{
    const auto* e = Find(item);
    if (!e) return;
    if (list.CanComplete(e->achievement) == errSuccess)
        list.Complete(e->achievement);
    if (list.CanComplete(e->collection) == errSuccess)
        list.Complete(e->collection);
}

// Only intercept authored guaranteed, single-item rolls. Keep random loot,
// disabled templates and all multi-drop objects on their original path.
template<class Group>
int DirectItem(int chanceCount, int chance, const Group* group)
{
    if (chanceCount != 1 || chance != 1000000 || !group || !group->m_bEnabled ||
        group->m_nDataCount != 1) return 0;
    const auto& d = group->m_DropData[0];
    return d.m_nWeight > 0 && d.m_nCountMin == 1 && d.m_nCountMax == 1 &&
        Find(d.m_nItemID) ? d.m_nItemID : 0;
}
}
