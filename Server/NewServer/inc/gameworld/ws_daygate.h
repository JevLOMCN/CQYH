#pragma once
class CScene;class CNpc;class CRole;
namespace cqyh::daygate {
bool Handles(CRole*,CNpc*);
int Talk(CRole*,CNpc*,int);
void Enter(CRole*,CScene*);
void Tick(CRole*);
void Forget(CRole*);
bool Active(CRole*,CScene*);
}
