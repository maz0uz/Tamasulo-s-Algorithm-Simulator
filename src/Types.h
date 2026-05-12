#ifndef FEMTOMAS_TYPES_H
#define FEMTOMAS_TYPES_H

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>

using namespace std;

enum class Op
{
    LOAD,
    STORE,
    BEQ,
    CALL,
    RET,
    ADD,
    SUB,
    AND,
    MUL
};

bool isControl(Op op);

bool isMemory(Op op);

struct UnitConfig
{
    int stations;
    int cycles;

    UnitConfig(int s = 0, int c = 0) : stations(s), cycles(c) {}
};

struct HardwareConfig
{
    UnitConfig load;
    UnitConfig store;
    UnitConfig beq;
    UnitConfig callRet;
    UnitConfig addSub;
    UnitConfig andUnit;
    UnitConfig mul;

    HardwareConfig();
};

struct Instruction
{
    Op op{};

    int rA = -1;
    int rB = -1;
    int rC = -1;

    int offset = 0;

    uint16_t target = 0;

    string text;
};

struct Program
{
    uint16_t startAddress = 0;
    map<uint16_t, Instruction> instructions;
    unordered_map<uint16_t, uint16_t> initialMemory;
    HardwareConfig hardware;
};

struct DynamicInstruction
{
    int id = 0;
    uint16_t pc = 0;
    Instruction inst;
    string station;

    int issue = -1;
    int start = -1;
    int finish = -1;
    int write = -1;

    bool flushed = false;
    bool completed = false;
    string note;

    bool actualTaken = false;
    uint16_t controlTarget = 0;
    uint16_t result = 0;
    uint16_t effectiveAddress = 0;
    uint16_t storeValue = 0;
};

struct ReservationStation
{
    string name;
    Op supported{};

    bool busy = false;
    int dyn = -1;

    bool executing = false;
    bool execDone = false;
    int remaining = 0;
    int latency = 0;

    uint16_t Vj = 0;
    uint16_t Vk = 0;
    string Qj;
    string Qk;
    int offset = 0;

    bool addressKnown = false;
    uint16_t address = 0;

    void clear();
};

#endif