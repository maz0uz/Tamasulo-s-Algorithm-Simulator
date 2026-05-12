#include "Parser.h"

#include "Utils.h"

#include <cctype>
#include <istream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;
struct ProgramLine
{
    int lineNo;
    uint16_t address;
    string text;

    ProgramLine(int ln, uint16_t addr, const string &t)
        : lineNo(ln), address(addr), text(t) {}
};

static string stripComments(string line)
{
    size_t hash = line.find('#');
    size_t slash = line.find("//");

    size_t cut = line.size();
    if (hash != string::npos && hash < cut)
    {
        cut = hash;
    }
    if (slash != string::npos && slash < cut)
    {
        cut = slash;
    }

    return line.substr(0, cut);
}

static bool isGoodLabelName(const string &label)
{
    if (label.empty())
    {
        return false;
    }

    unsigned char first = static_cast<unsigned char>(label[0]);
    if (!isalpha(first) && label[0] != '_')
    {
        return false;
    }

    for (size_t i = 1; i < label.size(); ++i)
    {
        unsigned char ch = static_cast<unsigned char>(label[i]);
        if (!isalnum(ch) && label[i] != '_')
        {
            return false;
        }
    }

    return true;
}

static bool tryParseInteger(const string &text, int64_t &value)
{
    try
    {
        value = parseInteger(text);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

static int64_t parseIntegerOrLabel(const string &text, const map<string, uint16_t> &labels)
{
    int64_t number = 0;
    if (tryParseInteger(text, number))
    {
        return number;
    }

    map<string, uint16_t>::const_iterator it = labels.find(text);
    if (it == labels.end())
    {
        throw runtime_error("Unknown label or bad integer: " + text);
    }

    return it->second;
}

static void setHardwareUnit(UnitConfig &unit, const string &unitName, const vector<string> &tokens)
{
    if (tokens.size() != 3)
    {
        throw runtime_error(unitName + " hardware format: " + unitName + " <stations> <cycles>");
    }

    int64_t stationCount = parseInteger(tokens[1]);
    int64_t cycleCount = parseInteger(tokens[2]);

    if (stationCount < 1 || stationCount > 1000)
    {
        throw runtime_error(unitName + " station count must be at least 1");
    }
    if (cycleCount < 1 || cycleCount > 1000000)
    {
        throw runtime_error(unitName + " cycle count must be at least 1");
    }

    unit.stations = static_cast<int>(stationCount);
    unit.cycles = static_cast<int>(cycleCount);
}

static void parseHardwareLine(HardwareConfig &hardware, const vector<string> &tokens)
{
    string name = upper(tokens[0]);

    if (name == "LOAD")
    {
        setHardwareUnit(hardware.load, "LOAD", tokens);
    }
    else if (name == "STORE")
    {
        setHardwareUnit(hardware.store, "STORE", tokens);
    }
    else if (name == "BEQ")
    {
        setHardwareUnit(hardware.beq, "BEQ", tokens);
    }
    else if (name == "CALLRET" || name == "CALL/RET")
    {
        setHardwareUnit(hardware.callRet, "CALLRET", tokens);
    }
    else if (name == "ADDSUB" || name == "ADD/SUB")
    {
        setHardwareUnit(hardware.addSub, "ADDSUB", tokens);
    }
    else if (name == "AND")
    {
        setHardwareUnit(hardware.andUnit, "AND", tokens);
    }
    else if (name == "MUL")
    {
        setHardwareUnit(hardware.mul, "MUL", tokens);
    }
    else
    {
        throw runtime_error("Unknown hardware unit: " + tokens[0]);
    }
}

Instruction parseInstructionLine(const string &rawLine)
{
    map<string, uint16_t> noLabels;
    return parseInstructionLine(rawLine, 0, noLabels);
}

Instruction parseInstructionLine(const string &rawLine, uint16_t currentAddress, const map<string, uint16_t> &labels)
{
    vector<string> t = tokenizeAssemblyLine(rawLine);
    if (t.empty())
    {
        throw runtime_error("Empty instruction line");
    }

    string op = upper(t[0]);
    Instruction ins;
    ins.text = trim(rawLine);

    if (op == "LOAD")
    {
        if (t.size() != 4)
        {
            throw runtime_error("LOAD format: LOAD rA, offset(rB)");
        }
        ins.op = Op::LOAD;
        ins.rA = parseReg(t[1]);
        ins.offset = static_cast<int>(parseInteger(t[2]));
        ins.rB = parseReg(t[3]);

        if (ins.offset < -16 || ins.offset > 15)
        {
            throw runtime_error("LOAD offset must be a 5-bit signed value (-16..15)");
        }
    }
    else if (op == "STORE")
    {
        if (t.size() != 4)
        {
            throw runtime_error("STORE format: STORE rA, offset(rB)");
        }
        ins.op = Op::STORE;
        ins.rA = parseReg(t[1]);
        ins.offset = static_cast<int>(parseInteger(t[2]));
        ins.rB = parseReg(t[3]);

        if (ins.offset < -16 || ins.offset > 15)
        {
            throw runtime_error("STORE offset must be a 5-bit signed value (-16..15)");
        }
    }
    else if (op == "BEQ")
    {
        if (t.size() != 4)
        {
            throw runtime_error("BEQ format: BEQ rA, rB, offsetOrLabel");
        }
        ins.op = Op::BEQ;
        ins.rA = parseReg(t[1]);
        ins.rB = parseReg(t[2]);

        int64_t numeric = 0;
        if (tryParseInteger(t[3], numeric))
        {
            ins.offset = static_cast<int>(numeric);
        }
        else
        {
            map<string, uint16_t>::const_iterator it = labels.find(t[3]);
            if (it == labels.end())
            {
                throw runtime_error("Unknown BEQ target label: " + t[3]);
            }
            int64_t target = it->second;
            ins.offset = static_cast<int>(target - (static_cast<int64_t>(currentAddress) + 1));
        }
    }
    else if (op == "CALL")
    {
        if (t.size() != 2)
        {
            throw runtime_error("CALL format: CALL addressOrLabel");
        }
        ins.op = Op::CALL;
        int64_t target = parseIntegerOrLabel(t[1], labels);
        if (target < 0 || target > 65535)
        {
            throw runtime_error("CALL target must be 0..65535");
        }
        ins.target = static_cast<uint16_t>(target);
    }
    else if (op == "RET")
    {
        if (t.size() != 1)
        {
            throw runtime_error("RET format: RET");
        }
        ins.op = Op::RET;
    }
    else if (op == "ADD" || op == "SUB" || op == "AND" || op == "MUL")
    {
        if (t.size() != 4)
        {
            throw runtime_error(op + " format: " + op + " rA, rB, rC");
        }
        if (op == "ADD")
            ins.op = Op::ADD;
        if (op == "SUB")
            ins.op = Op::SUB;
        if (op == "AND")
            ins.op = Op::AND;
        if (op == "MUL")
            ins.op = Op::MUL;
        ins.rA = parseReg(t[1]);
        ins.rB = parseReg(t[2]);
        ins.rC = parseReg(t[3]);
    }
    else
    {
        throw runtime_error("Unknown instruction opcode: " + t[0]);
    }

    return ins;
}

Program parseProgram(istream &in)
{
    Program program;

    bool inProgram = false;
    bool inHardware = false;
    bool sawProgram = false;

    vector<pair<int, string>> rawProgramLines;

    string line;
    int lineNo = 0;

    while (getline(in, line))
    {
        lineNo++;

        vector<string> tokens = tokenizeAssemblyLine(line);
        if (tokens.empty())
        {
            continue;
        }

        string head = upper(tokens[0]);

        try
        {
            if (inHardware)
            {
                if (head == "ENDHARDWARE")
                {
                    inHardware = false;
                }
                else
                {
                    parseHardwareLine(program.hardware, tokens);
                }
            }
            else if (!inProgram && head == "HARDWARE")
            {
                if (tokens.size() != 1)
                {
                    throw runtime_error("HARDWARE must appear on a line by itself");
                }
                inHardware = true;
            }
            else if (!inProgram && head == "START")
            {
                if (tokens.size() != 2)
                {
                    throw runtime_error("START format: START address");
                }
                int64_t addr = parseInteger(tokens[1]);
                if (addr < 0 || addr > 65535)
                {
                    throw runtime_error("START address must be 0..65535");
                }
                program.startAddress = static_cast<uint16_t>(addr);
            }
            else if (!inProgram && head == "MEM")
            {
                if (tokens.size() != 3)
                {
                    throw runtime_error("MEM format: MEM address value");
                }
                int64_t addr = parseInteger(tokens[1]);
                int64_t value = parseInteger(tokens[2]);
                if (addr < 0 || addr > 65535)
                {
                    throw runtime_error("MEM address must be 0..65535");
                }
                program.initialMemory[static_cast<uint16_t>(addr)] = u16(value);
            }
            else if (head == "PROGRAM")
            {
                if (inProgram)
                {
                    throw runtime_error("PROGRAM section started more than once");
                }
                inProgram = true;
                sawProgram = true;
            }
            else if (head == "END")
            {
                break;
            }
            else
            {
                if (!sawProgram)
                {
                    inProgram = true;
                    sawProgram = true;
                }

                rawProgramLines.push_back(make_pair(lineNo, line));
            }
        }
        catch (const exception &e)
        {
            throw runtime_error("Line " + to_string(lineNo) + ": " + e.what());
        }
    }

    if (inHardware)
    {
        throw runtime_error("HARDWARE section was not closed with ENDHARDWARE");
    }

    map<string, uint16_t> labels;
    vector<ProgramLine> cleanedProgramLines;
    uint32_t nextAddress = program.startAddress;

    for (size_t i = 0; i < rawProgramLines.size(); ++i)
    {
        int sourceLineNo = rawProgramLines[i].first;
        string rest = trim(stripComments(rawProgramLines[i].second));

        if (rest.empty())
        {
            continue;
        }

        try
        {
            while (true)
            {
                size_t colon = rest.find(':');
                if (colon == string::npos)
                {
                    break;
                }

                string label = trim(rest.substr(0, colon));
                if (!isGoodLabelName(label))
                {
                    throw runtime_error("Bad label name: " + label);
                }
                if (labels.count(label))
                {
                    throw runtime_error("Duplicate label: " + label);
                }

                labels[label] = static_cast<uint16_t>(nextAddress & 0xFFFF);

                rest = trim(rest.substr(colon + 1));
                if (rest.empty())
                {
                    break;
                }
            }

            if (!rest.empty())
            {
                uint16_t addr = static_cast<uint16_t>(nextAddress & 0xFFFF);
                cleanedProgramLines.push_back(ProgramLine(sourceLineNo, addr, rest));
                nextAddress = (nextAddress + 1) & 0xFFFF;
            }
        }
        catch (const exception &e)
        {
            throw runtime_error("Line " + to_string(sourceLineNo) + ": " + e.what());
        }
    }

    for (size_t i = 0; i < cleanedProgramLines.size(); ++i)
    {
        const ProgramLine &pl = cleanedProgramLines[i];

        try
        {
            if (program.instructions.count(pl.address))
            {
                throw runtime_error("Duplicate instruction address " + to_string(pl.address));
            }

            Instruction ins = parseInstructionLine(pl.text, pl.address, labels);
            program.instructions[pl.address] = ins;
        }
        catch (const exception &e)
        {
            throw runtime_error("Line " + to_string(pl.lineNo) + ": " + e.what());
        }
    }

    if (program.instructions.empty())
    {
        throw runtime_error("No instructions were provided.");
    }

    return program;
}
