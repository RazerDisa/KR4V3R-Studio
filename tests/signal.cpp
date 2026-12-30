#include "../native/SignalGuard.hpp"
#include <cassert>
int main() {
    StudioSignalGuard guard;
    assert(!guard.update(false, 5000, 0, 3000));
    assert(!guard.update(true, 6000, 1, 3000));
    assert(!guard.update(true, 8999, 0, 3000));
    assert(!guard.update(true, 9000, 8900, 3000));
    assert(!guard.update(true, 11899, 8900, 3000));
    assert(guard.update(true, 11900, 8900, 3000));
    assert(!guard.update(true, 15000, 8900, 3000));
    assert(!guard.update(false, 16000, 0, 3000));
    assert(!guard.update(true, 17000, 0, 3000));
    assert(guard.update(true, 20000, 0, 3000));
}
