#ifndef FEMTOMAS_PARSER_H
#define FEMTOMAS_PARSER_H

#include "Types.h"

#include <iosfwd>
#include <map>
#include <string>

using namespace std;

Instruction parseInstructionLine(const string &rawLine);

Instruction parseInstructionLine(const string &rawLine, uint16_t currentAddress, const map<string, uint16_t> &labels);
Program parseProgram(istream &in);

#endif
