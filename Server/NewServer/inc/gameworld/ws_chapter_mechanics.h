#pragma once

class CCharacter;
class CNpc;

namespace cqyh::chapter_mechanics {
void Tick(CNpc* npc);
bool PauseAI(CCharacter* actor);
void Finished(CNpc* npc);
}
