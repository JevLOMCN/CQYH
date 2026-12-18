#pragma once
class CRole;
namespace ExternalMessage { struct C2G_CAST_SPELL_EX; }
namespace cqyh { namespace sorcerer_auto {
void Frame(CRole* role);
void Forget(CRole* role);
void Cancel(CRole* role, int spell);
bool DeferManual(CRole* role, const ExternalMessage::C2G_CAST_SPELL_EX& request);
}}
