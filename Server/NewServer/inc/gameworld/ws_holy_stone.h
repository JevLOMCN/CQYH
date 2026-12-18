#pragma once
class CRole;
namespace cqyh::holy_stone {
// Active main-hand only. Equipped items retain their own progress when removed.
int Min(CRole*);
int Max(CRole*);
}
