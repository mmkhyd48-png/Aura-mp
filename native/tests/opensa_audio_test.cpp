#include "AudioBank.h"
#include "RadioStream.h"
#include <cassert>

int main() {
    SfxBanks banks;
    assert(!banks.load("/path/that/does/not/exist"));
    RadioStream stream;
    assert(!stream.open("/path/that/does/not/exist"));
    TrackTable table;
    assert(!table.load("/path/that/does/not/exist"));
}
