#pragma once
class CRole;
class CMissile;
namespace cqyh { namespace dragon {
void SmokePulse(CMissile* missile);
void SmokeTick(CRole* owner);
void SmokeForget(CRole* owner);
}}
