#ifndef FEMTOMAS_SIMULATOR_H
#define FEMTOMAS_SIMULATOR_H

#include "Types.h"

#include <array>
#include <iosfwd>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

class Simulator
{
public:
    explicit Simulator(Program p);

    void run(int maxCycles = 1000000);

    void printReport(ostream &out) const;

private:
    Program program;

    unordered_map<uint16_t, uint16_t> memory;

    vector<uint16_t> memoryWrittenAddresses;

    array<uint16_t, 8> registers{};

    array<string, 8> regStatus{};

    vector<ReservationStation> stations;

    vector<DynamicInstruction> dynLog;

    uint16_t pc = 0;
    bool pcKnown = true;
    int nextDynId = 1;
    int cycle = 0;

    int completedInstructions = 0;
    int conditionalBranches = 0;
    int branchMispredictions = 0;
    int lastCompletionCycle = 0;

    static string cycleText(int v);
    static string shorten(const string &s, size_t maxLen);

    void initStations();
    int latency(Op op) const;
    bool stationSupports(const ReservationStation &rs, Op op) const;
    ReservationStation *findFreeStation(Op op);

    DynamicInstruction &dynById(int id);
    const DynamicInstruction &dynById(int id) const;

    void fillOperand(uint16_t reg, uint16_t &V, string &Q);
    bool operandsReady(const ReservationStation &rs) const;
    void writeRegisterAndBroadcast(int destReg, const string &producerTag, uint16_t value);

    bool issueOneInstruction();
    bool startReadyExecutions();
    bool advanceExecutions();
    bool performOneWriteBack();

    bool hasOlderUnresolvedControl(const DynamicInstruction &d) const;

    bool currentEffectiveAddress(const ReservationStation &rs, const DynamicInstruction &d, uint16_t &addressOut) const;

    const ReservationStation *stationForDyn(int dynId) const;
    bool memoryHazardBlocks(const ReservationStation &rs, const DynamicInstruction &d, uint16_t currentAddr) const;
    bool canStart(const ReservationStation &rs) const;
    void updateVisibleMemoryAddresses();

    void computeResult(ReservationStation &rs, DynamicInstruction &d);
    void flushYoungerThan(int dynId);

    bool hasActiveStations() const;
    bool isFinished() const;
};

#endif
