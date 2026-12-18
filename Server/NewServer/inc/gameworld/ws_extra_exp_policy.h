#pragma once
namespace cqyh { namespace extra_exp {
constexpr int Limit=2100000000;
inline int Add(int current,int amount) {
    const long long normalized=current<0?0:current>Limit?Limit:current;
    const long long next=normalized+static_cast<long long>(amount);
    return next<0?0:next>Limit?Limit:static_cast<int>(next);
}
}}
