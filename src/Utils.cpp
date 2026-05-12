#include "Utils.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>

using namespace std;

uint16_t u16(int64_t value)
{
    return static_cast<uint16_t>(value & 0xFFFF);
}

int64_t parseInteger(const string &s)
{
    size_t idx = 0;
    int base = 10;

    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
    {
        base = 16;
    }

    long long value = stoll(s, &idx, base);

    if (idx != s.size())
    {
        throw runtime_error("Bad integer: " + s);
    }

    return value;
}

string trim(const string &s)
{
    size_t first = 0;
    while (first < s.size() && isspace(static_cast<unsigned char>(s[first])))
    {
        first++;
    }

    size_t last = s.size();
    while (last > first && isspace(static_cast<unsigned char>(s[last - 1])))
    {
        last--;
    }

    return s.substr(first, last - first);
}

string upper(string s)
{
    for (char &ch : s)
    {
        ch = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    }
    return s;
}

vector<string> tokenizeAssemblyLine(string line)
{
    size_t hash = line.find('#');
    size_t slash = line.find("//");
    size_t cut = min(hash == string::npos ? line.size() : hash, slash == string::npos ? line.size() : slash);
    line = line.substr(0, cut);

    for (char &ch : line)
    {
        if (ch == ',' || ch == '(' || ch == ')' || ch == ':' || ch == '\t')
        {
            ch = ' ';
        }
    }

    stringstream ss(line);
    vector<string> tokens;
    string tok;
    while (ss >> tok)
    {
        tokens.push_back(tok);
    }
    return tokens;
}

int parseReg(const string &tok)
{
    string t = upper(tok);

    if (t.size() != 2 || t[0] != 'R' || t[1] < '0' || t[1] > '7')
    {
        throw runtime_error("Bad register '" + tok + "' (expected R0..R7)");
    }

    return t[1] - '0';
}
