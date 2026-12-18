#pragma once
#include "ws_strengthen_policy.h"
class CRole;
namespace cqyh::strengthen {
// This passive family never uses ordinary proficiency. A tagged dormant
// spell record keeps the normal spell id and level in the existing save block.
constexpr unsigned Dormant=0x5354;
int Stored(CRole*,const Skill&);
void Store(CRole*,const Skill&,int);
void Forget(CRole*);
void Sync(CRole*);
int Handle(CRole*,const unsigned char*,unsigned);
int Learn(CRole*,int book,int spell);
bool Commit(CRole*,int);
bool Paid(CRole*,int);
}
