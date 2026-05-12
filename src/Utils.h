#ifndef FEMTOMAS_UTILS_H
#define FEMTOMAS_UTILS_H

#include <cstdint>
#include <string>
#include <vector>

using namespace std;

uint16_t u16(int64_t value);

int64_t parseInteger(const string &s);

string trim(const string &s);

string upper(string s);

vector<string> tokenizeAssemblyLine(string line);

int parseReg(const string &tok);

#endif
