#include "Simulator.h"

#include "Utils.h"

#include <algorithm>
#include <iomanip>
#include <ostream>
#include <stdexcept>
#include <utility>

using namespace std;

Simulator::Simulator(Program p) : program(move(p))
{
    memory = program.initialMemory;
    registers.fill(0);
    regStatus.fill("");
    pc = program.startAddress;
    initStations();
}

void Simulator::run(int maxCycles)
{
    for (cycle = 1; cycle <= maxCycles; ++cycle)
    {
        bool didSomething = false;
        updateVisibleMemoryAddresses();

        didSomething |= performOneWriteBack();

        didSomething |= startReadyExecutions();

        didSomething |= issueOneInstruction();

        didSomething |= advanceExecutions();

        registers[0] = 0;

        if (isFinished())
        {
            break;
        }

        if (!didSomething && !hasActiveStations() && !pcKnown)
        {
            throw runtime_error("Simulation deadlock: PC is unknown and no active control instruction exists.");
        }
    }

    if (cycle > maxCycles)
    {
        throw runtime_error("Maximum cycle count reached. The input program may not terminate.");
    }
}

void Simulator::printReport(ostream &out) const
{
    out << "\n=== femTomas: Tomasulo Simulation Report ===\n";
    out << "Single issue, always-not-taken conditional branch predictor.\n";
    out << "Implemented bonuses: variable hardware organization and assembly parsing.\n";

    out << "=== Hardware configuration ===\n";
    out << "LOAD stations=" << program.hardware.load.stations
        << ", cycles=" << program.hardware.load.cycles << "\n";
    out << "STORE stations=" << program.hardware.store.stations
        << ", cycles=" << program.hardware.store.cycles << "\n";
    out << "BEQ stations=" << program.hardware.beq.stations
        << ", cycles=" << program.hardware.beq.cycles << "\n";
    out << "CALL/RET stations=" << program.hardware.callRet.stations
        << ", cycles=" << program.hardware.callRet.cycles << "\n";
    out << "ADD/SUB stations=" << program.hardware.addSub.stations
        << ", cycles=" << program.hardware.addSub.cycles << "\n";
    out << "AND stations=" << program.hardware.andUnit.stations
        << ", cycles=" << program.hardware.andUnit.cycles << "\n";
    out << "MUL stations=" << program.hardware.mul.stations
        << ", cycles=" << program.hardware.mul.cycles << "\n\n";

    out << left
        << setw(5) << "ID"
        << setw(7) << "PC"
        << setw(29) << "Instruction"
        << setw(9) << "Issue"
        << setw(9) << "Start"
        << setw(9) << "Finish"
        << setw(9) << "Write"
        << "Status/Notes\n";
    out << string(88, '-') << "\n";

    for (const auto &d : dynLog)
    {
        out << left
            << setw(5) << d.id
            << setw(7) << d.pc
            << setw(29) << shorten(d.inst.text, 28)
            << setw(9) << cycleText(d.issue)
            << setw(9) << cycleText(d.start)
            << setw(9) << cycleText(d.finish)
            << setw(9) << cycleText(d.write);

        if (d.flushed)
        {
            out << "FLUSHED";
        }
        else if (d.completed)
        {
            out << "completed";
        }
        else
        {
            out << "not completed";
        }

        if (!d.note.empty())
        {
            out << " - " << d.note;
        }
        out << "\n";
    }

    out << "\n=== Metrics ===\n";
    out << "Instructions completed: " << completedInstructions << "\n";
    out << "Conditional branches encountered: " << conditionalBranches << "\n";
    out << "Branch mispredictions: " << branchMispredictions << "\n";
    out << "Total execution time (cycles spanned): " << lastCompletionCycle << "\n";

    double ipc = lastCompletionCycle == 0
                     ? 0.0
                     : static_cast<double>(completedInstructions) / lastCompletionCycle;

    out << fixed << setprecision(4);
    out << "IPC: " << ipc << "\n";

    double missPct = conditionalBranches == 0
                         ? 0.0
                         : 100.0 * branchMispredictions / conditionalBranches;
    out << "Branch misprediction percentage: " << missPct << "%\n";

    out << "\n=== Final register file ===\n";
    for (int i = 0; i < 8; ++i)
    {
        out << "R" << i << "=" << registers[i] << (i == 7 ? '\n' : ' ');
    }

    out << "\n=== Data memory touched/initialized ===\n";
    vector<uint16_t> addresses;
    for (const auto &kv : program.initialMemory)
    {
        addresses.push_back(kv.first);
    }
    for (uint16_t addr : memoryWrittenAddresses)
    {
        addresses.push_back(addr);
    }
    sort(addresses.begin(), addresses.end());
    addresses.erase(unique(addresses.begin(), addresses.end()), addresses.end());

    if (addresses.empty())
    {
        out << "(none)\n";
    }
    else
    {
        for (uint16_t addr : addresses)
        {
            auto it = memory.find(addr);
            uint16_t value = (it == memory.end()) ? 0 : it->second;
            out << "MEM[" << addr << "]=" << value << "\n";
        }
    }
}

string Simulator::cycleText(int v)
{
    return v < 0 ? "-" : to_string(v);
}

string Simulator::shorten(const string &s, size_t maxLen)
{
    if (s.size() <= maxLen)
    {
        return s;
    }
    if (maxLen <= 3)
    {
        return s.substr(0, maxLen);
    }
    return s.substr(0, maxLen - 3) + "...";
}

void Simulator::initStations()
{
    auto add = [&](const string &prefix, int count, Op type)
    {
        for (int i = 0; i < count; ++i)
        {
            ReservationStation rs;
            rs.name = prefix + to_string(i + 1);
            rs.supported = type;
            stations.push_back(rs);
        }
    };

    const HardwareConfig &h = program.hardware;

    add("L", h.load.stations, Op::LOAD);
    add("S", h.store.stations, Op::STORE);
    add("B", h.beq.stations, Op::BEQ);
    add("C", h.callRet.stations, Op::CALL);
    add("A", h.addSub.stations, Op::ADD);
    add("N", h.andUnit.stations, Op::AND);
    add("M", h.mul.stations, Op::MUL);
}

int Simulator::latency(Op op) const
{
    const HardwareConfig &h = program.hardware;

    switch (op)
    {
    case Op::LOAD:
        return h.load.cycles;
    case Op::STORE:
        return h.store.cycles;
    case Op::BEQ:
        return h.beq.cycles;
    case Op::CALL:
        return h.callRet.cycles;
    case Op::RET:
        return h.callRet.cycles;
    case Op::ADD:
        return h.addSub.cycles;
    case Op::SUB:
        return h.addSub.cycles;
    case Op::AND:
        return h.andUnit.cycles;
    case Op::MUL:
        return h.mul.cycles;
    }

    return 1;
}

bool Simulator::stationSupports(const ReservationStation &rs, Op op) const
{
    if (op == Op::RET)
    {
        return rs.supported == Op::CALL;
    }

    if (op == Op::SUB)
    {
        return rs.supported == Op::ADD;
    }

    return rs.supported == op;
}

ReservationStation *Simulator::findFreeStation(Op op)
{
    for (auto &rs : stations)
    {
        if (!rs.busy && stationSupports(rs, op))
        {
            return &rs;
        }
    }
    return nullptr;
}

DynamicInstruction &Simulator::dynById(int id)
{
    for (auto &d : dynLog)
    {
        if (d.id == id)
        {
            return d;
        }
    }
    throw runtime_error("Internal error: dynamic instruction not found");
}

const DynamicInstruction &Simulator::dynById(int id) const
{
    for (const auto &d : dynLog)
    {
        if (d.id == id)
        {
            return d;
        }
    }
    throw runtime_error("Internal error: dynamic instruction not found");
}

void Simulator::fillOperand(uint16_t reg, uint16_t &V, string &Q)
{
    if (reg == 0)
    {
        V = 0;
        Q.clear();
    }
    else if (!regStatus[reg].empty())
    {
        Q = regStatus[reg];
    }
    else
    {
        V = registers[reg];
        Q.clear();
    }
}

bool Simulator::issueOneInstruction()
{
    if (!pcKnown)
    {
        return false;
    }

    auto it = program.instructions.find(pc);
    if (it == program.instructions.end())
    {
        return false;
    }

    const Instruction &ins = it->second;
    ReservationStation *rs = findFreeStation(ins.op);
    if (rs == nullptr)
    {
        return false;
    }
    DynamicInstruction dyn;
    dyn.id = nextDynId++;
    dyn.pc = pc;
    dyn.inst = ins;
    dyn.station = rs->name;
    dyn.issue = cycle;

    dynLog.push_back(dyn);
    int dynId = dynLog.back().id;

    rs->clear();
    rs->busy = true;
    rs->dyn = dynId;
    rs->latency = latency(ins.op);
    rs->offset = ins.offset;

    switch (ins.op)
    {
    case Op::LOAD:
        fillOperand(ins.rB, rs->Vj, rs->Qj);
        if (ins.rA != 0)
        {
            regStatus[ins.rA] = rs->name;
        }
        pc = u16(static_cast<int>(pc) + 1);
        break;

    case Op::STORE:
        fillOperand(ins.rA, rs->Vj, rs->Qj);
        fillOperand(ins.rB, rs->Vk, rs->Qk);
        pc = u16(static_cast<int>(pc) + 1);
        break;

    case Op::BEQ:
        fillOperand(ins.rA, rs->Vj, rs->Qj);
        fillOperand(ins.rB, rs->Vk, rs->Qk);
        pc = u16(static_cast<int>(pc) + 1);
        break;

    case Op::CALL:
        regStatus[1] = rs->name;
        pcKnown = false;
        break;

    case Op::RET:
        fillOperand(1, rs->Vj, rs->Qj);
        pcKnown = false;
        break;

    case Op::ADD:
    case Op::SUB:
    case Op::AND:
    case Op::MUL:
        fillOperand(ins.rB, rs->Vj, rs->Qj);
        fillOperand(ins.rC, rs->Vk, rs->Qk);
        if (ins.rA != 0)
        {
            regStatus[ins.rA] = rs->name;
        }
        pc = u16(static_cast<int>(pc) + 1);
        break;
    }

    return true;
}

bool Simulator::hasOlderUnresolvedControl(const DynamicInstruction &d) const
{
    for (const auto &older : dynLog)
    {
        if (older.id >= d.id)
        {
            break;
        }
        if (older.flushed)
        {
            continue;
        }

        if (isControl(older.inst.op) && !older.completed)
        {
            return true;
        }
    }
    return false;
}

bool Simulator::operandsReady(const ReservationStation &rs) const
{
    return rs.Qj.empty() && rs.Qk.empty();
}

bool Simulator::currentEffectiveAddress(const ReservationStation &rs, const DynamicInstruction &d, uint16_t &addressOut) const
{
    if (d.inst.op == Op::LOAD)
    {
        if (!rs.Qj.empty())
        {
            return false;
        }
        addressOut = u16(static_cast<int64_t>(rs.Vj) + d.inst.offset);
        return true;
    }

    if (d.inst.op == Op::STORE)
    {
        if (!rs.Qk.empty())
        {
            return false;
        }
        addressOut = u16(static_cast<int64_t>(rs.Vk) + d.inst.offset);
        return true;
    }

    return false;
}

const ReservationStation *Simulator::stationForDyn(int dynId) const
{
    for (const auto &rs : stations)
    {
        if (rs.busy && rs.dyn == dynId)
        {
            return &rs;
        }
    }
    return nullptr;
}

bool Simulator::memoryHazardBlocks(const ReservationStation &rs, const DynamicInstruction &d, uint16_t currentAddr) const
{
    if (d.inst.op == Op::LOAD)
    {
        for (const auto &older : dynLog)
        {
            if (older.id >= d.id)
            {
                break;
            }
            if (older.flushed || older.completed)
            {
                continue;
            }
            if (older.inst.op != Op::STORE)
            {
                continue;
            }

            const ReservationStation *ors = stationForDyn(older.id);
            if (ors == nullptr || !ors->addressKnown)
            {
                return true;
            }
            if (ors->address == currentAddr)
            {
                return true;
            }
        }
    }
    else if (d.inst.op == Op::STORE)
    {
        for (const auto &older : dynLog)
        {
            if (older.id >= d.id)
            {
                break;
            }
            if (older.flushed || older.completed)
            {
                continue;
            }
            if (!isMemory(older.inst.op))
            {
                continue;
            }

            const ReservationStation *ors = stationForDyn(older.id);
            if (ors == nullptr || !ors->addressKnown)
            {
                return true;
            }
            if (ors->address == currentAddr)
            {
                return true;
            }
        }
    }

    (void)rs;
    return false;
}

bool Simulator::canStart(const ReservationStation &rs) const
{
    if (!rs.busy || rs.executing || rs.execDone)
    {
        return false;
    }

    const DynamicInstruction &d = dynById(rs.dyn);

    if (d.flushed)
    {
        return false;
    }

    if (!operandsReady(rs))
    {
        return false;
    }

    if (hasOlderUnresolvedControl(d))
    {
        return false;
    }

    if (isMemory(d.inst.op))
    {
        uint16_t addr = 0;
        if (!currentEffectiveAddress(rs, d, addr))
        {
            return false;
        }
        if (memoryHazardBlocks(rs, d, addr))
        {
            return false;
        }
    }

    return true;
}

bool Simulator::startReadyExecutions()
{
    bool did = false;

    for (auto &rs : stations)
    {
        if (!canStart(rs))
        {
            continue;
        }

        DynamicInstruction &d = dynById(rs.dyn);
        rs.executing = true;
        rs.remaining = rs.latency;
        d.start = cycle;

        if (isMemory(d.inst.op))
        {
            uint16_t addr = 0;
            if (!currentEffectiveAddress(rs, d, addr))
            {
                throw runtime_error("Internal error: memory instruction started without a known address");
            }
            rs.address = addr;
            rs.addressKnown = false;
            d.effectiveAddress = addr;

            if (d.inst.op == Op::STORE)
            {
                d.storeValue = rs.Vj;
            }
        }

        did = true;
    }

    return did;
}

void Simulator::updateVisibleMemoryAddresses()
{
    for (auto &rs : stations)
    {
        if (!rs.busy || !rs.executing || rs.addressKnown)
        {
            continue;
        }

        const DynamicInstruction &d = dynById(rs.dyn);
        if (!isMemory(d.inst.op))
        {
            continue;
        }
        if (d.start > 0 && cycle > d.start + 1)
        {
            rs.addressKnown = true;
        }
    }
}

bool Simulator::advanceExecutions()
{
    bool did = false;

    for (auto &rs : stations)
    {
        if (!rs.busy || !rs.executing || rs.execDone)
        {
            continue;
        }

        rs.remaining--;
        did = true;

        if (rs.remaining == 0)
        {
            rs.execDone = true;
            rs.executing = false;

            DynamicInstruction &d = dynById(rs.dyn);
            d.finish = cycle;
            computeResult(rs, d);

            if (d.inst.op == Op::STORE)
            {
                memory[d.effectiveAddress] = d.storeValue;
                memoryWrittenAddresses.push_back(d.effectiveAddress);
                d.write = cycle;
                d.completed = true;
                d.note = "memory[" + to_string(d.effectiveAddress) + "] <- " +
                         to_string(d.storeValue);

                completedInstructions++;
                lastCompletionCycle = max(lastCompletionCycle, cycle);
                rs.clear();
            }
        }
    }

    return did;
}

void Simulator::computeResult(ReservationStation &rs, DynamicInstruction &d)
{
    const Instruction &ins = d.inst;

    switch (ins.op)
    {
    case Op::LOAD:
    {
        auto it = memory.find(d.effectiveAddress);
        d.result = (it == memory.end()) ? 0 : it->second;
        d.note = "loaded memory[" + to_string(d.effectiveAddress) + "]";
        break;
    }

    case Op::STORE:
        break;

    case Op::BEQ:
        d.actualTaken = (rs.Vj == rs.Vk);
        d.controlTarget = d.actualTaken
                              ? u16(static_cast<int64_t>(d.pc) + 1 + ins.offset)
                              : u16(static_cast<int64_t>(d.pc) + 1);
        d.note = d.actualTaken ? "taken" : "not taken";
        break;

    case Op::CALL:
        d.result = u16(static_cast<int64_t>(d.pc) + 1);
        d.controlTarget = ins.target;
        d.note = "R1 <- return address, PC <- " + to_string(ins.target);
        break;

    case Op::RET:
        d.controlTarget = rs.Vj;
        d.note = "PC <- R1";
        break;

    case Op::ADD:
        d.result = u16(static_cast<int64_t>(rs.Vj) + rs.Vk);
        break;

    case Op::SUB:
        d.result = u16(static_cast<int64_t>(rs.Vj) - rs.Vk);
        break;

    case Op::AND:
        d.result = static_cast<uint16_t>(rs.Vj & rs.Vk);
        break;

    case Op::MUL:
        d.result = u16(static_cast<int64_t>(rs.Vj) * rs.Vk);
        break;
    }
}

bool Simulator::performOneWriteBack()
{
    int bestIndex = -1;

    for (int i = 0; i < static_cast<int>(stations.size()); ++i)
    {
        const auto &rs = stations[i];
        if (!rs.busy || !rs.execDone)
        {
            continue;
        }

        const DynamicInstruction &d = dynById(rs.dyn);
        if (d.inst.op == Op::STORE)
        {
            continue;
        }

        if (d.finish >= cycle)
        {
            continue;
        }

        if (bestIndex < 0)
        {
            bestIndex = i;
        }
        else
        {
            const DynamicInstruction &best = dynById(stations[bestIndex].dyn);
            if (d.finish < best.finish || (d.finish == best.finish && d.id < best.id))
            {
                bestIndex = i;
            }
        }
    }

    if (bestIndex < 0)
    {
        return false;
    }

    ReservationStation &rs = stations[bestIndex];
    DynamicInstruction &d = dynById(rs.dyn);

    d.write = cycle;
    d.completed = true;
    completedInstructions++;
    lastCompletionCycle = max(lastCompletionCycle, cycle);

    switch (d.inst.op)
    {
    case Op::LOAD:
    case Op::ADD:
    case Op::SUB:
    case Op::AND:
    case Op::MUL:
        writeRegisterAndBroadcast(d.inst.rA, rs.name, d.result);
        break;

    case Op::CALL:
        writeRegisterAndBroadcast(1, rs.name, d.result);
        pc = d.controlTarget;
        pcKnown = true;
        break;

    case Op::RET:
        pc = d.controlTarget;
        pcKnown = true;
        break;

    case Op::BEQ:
        conditionalBranches++;
        if (d.actualTaken)
        {
            branchMispredictions++;
            flushYoungerThan(d.id);
            pc = d.controlTarget;
            pcKnown = true;
            d.note += ", mispredicted";
        }
        else
        {
            d.note += ", predicted correctly";
        }
        break;

    case Op::STORE:
        break;
    }

    rs.clear();
    registers[0] = 0;
    regStatus[0].clear();
    return true;
}

void Simulator::writeRegisterAndBroadcast(int destReg, const string &producerTag, uint16_t value)
{
    if (destReg != 0 && regStatus[destReg] == producerTag)
    {
        registers[destReg] = value;
        regStatus[destReg].clear();
    }

    for (auto &waiter : stations)
    {
        if (!waiter.busy)
        {
            continue;
        }

        if (waiter.Qj == producerTag)
        {
            waiter.Vj = value;
            waiter.Qj.clear();
        }

        if (waiter.Qk == producerTag)
        {
            waiter.Vk = value;
            waiter.Qk.clear();
        }
    }
}

void Simulator::flushYoungerThan(int dynId)
{
    vector<string> flushedTags;

    for (auto &rs : stations)
    {
        if (!rs.busy)
        {
            continue;
        }

        DynamicInstruction &d = dynById(rs.dyn);
        if (d.id > dynId)
        {
            d.flushed = true;
            d.note = "wrong path after taken branch";
            flushedTags.push_back(rs.name);
            rs.clear();
        }
    }

    for (auto &tag : regStatus)
    {
        if (find(flushedTags.begin(), flushedTags.end(), tag) != flushedTags.end())
        {
            tag.clear();
        }
    }
}

bool Simulator::hasActiveStations() const
{
    for (const auto &rs : stations)
    {
        if (rs.busy)
        {
            return true;
        }
    }
    return false;
}

bool Simulator::isFinished() const
{
    bool noActive = !hasActiveStations();

    bool noInstructionAtPc = !pcKnown || program.instructions.find(pc) == program.instructions.end();
    return noActive && (pcKnown && noInstructionAtPc);
}
