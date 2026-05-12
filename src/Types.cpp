#include "Types.h"

using namespace std;

HardwareConfig::HardwareConfig()
    : load(2, 8),
      store(2, 8),
      beq(2, 1),
      callRet(1, 1),
      addSub(4, 2),
      andUnit(2, 1),
      mul(1, 8) {
}

bool isControl(Op op) {
    return op == Op::BEQ || op == Op::CALL || op == Op::RET;
}

bool isMemory(Op op) {
    return op == Op::LOAD || op == Op::STORE;
}

void ReservationStation::clear() {
    busy = false;
    dyn = -1;

    executing = false;
    execDone = false;
    remaining = 0;
    latency = 0;

    Vj = 0;
    Vk = 0;
    Qj.clear();
    Qk.clear();
    offset = 0;

    addressKnown = false;
    address = 0;
}
