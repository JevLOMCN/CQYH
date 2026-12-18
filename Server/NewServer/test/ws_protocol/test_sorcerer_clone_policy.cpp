#include "sorcerer_clone_policy.h"
#include <cassert>
#include <climits>
int main() {
    using namespace cqyh::sorcerer_clone;
    assert(!ValidRune(-1)&&ValidRune(0)&&ValidRune(2)&&!ValidRune(3));
    assert(!ValidParameters(0,-8000)&&!ValidParameters(3601,-8000));
    assert(!ValidParameters(5,-10001)&&!ValidParameters(5,1));
    assert(ValidParameters(5,-8000)&&ValidParameters(10,-7500));
    assert(SnapshotDamageEnhance(0,-8000)==-8000);
    assert(SnapshotDamageEnhance(1000,-8000)==-7800);
    assert(SnapshotDamageEnhance(1000,-6000)==-5600);
    assert(SnapshotDamageEnhance(INT_MAX,0)==INT_MAX);
    for(int delta=-10000;delta<=0;++delta) {
        const auto actual=SnapshotDamageEnhance(10000,delta);
        assert(actual>=-10000&&actual<=10000);
        if(delta<0)assert(actual<=SnapshotDamageEnhance(10000,delta+1));
    }
}
