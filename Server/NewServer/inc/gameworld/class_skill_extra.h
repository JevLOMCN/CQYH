#pragma once
namespace cqyh { namespace class_skill {
// Extended imported variables are a read-only sidecar. Never index the
// four-slot persisted ExtraParam with X5..X12 or change its ABI implicitly.
int Extra(int spellID,int level,int rune,int slot);
}}
