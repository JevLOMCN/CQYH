#pragma once
class CCharacter;
class CRole;
class CBullet;
namespace cqyh::strengthen {
void Applied(CCharacter*,CCharacter*,CBullet*);
int ArmorLoss(CCharacter*);
int ShotDelay(CCharacter*,int frames);
void Crystal(CCharacter*);
void Shield(CCharacter*,CBullet*);
void SoulHit(CRole*,int);
void Reset(CRole*,int spell=0);
}
