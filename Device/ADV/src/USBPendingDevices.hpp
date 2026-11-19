#pragma once
#include <array>
namespace adv {
// Host/client callbacks and enumeration run in the same USB task. Keep every
// address reported in a hub connection burst instead of overwriting one slot.
struct USBPendingDevices {
    std::array<bool,128> pending{};
    void add(unsigned address){if(address>0&&address<pending.size())pending[address]=true;}
    unsigned take(){for(unsigned address=1;address<pending.size();address++)if(pending[address]){pending[address]=false;return address;}return 0;}
};
}
