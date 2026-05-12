#include "Parser.h"
#include "Simulator.h"

#include <exception>
#include <fstream>
#include <iostream>

using namespace std;


int main(int argc, char **argv) {
    try {

        Program program;

        if (argc == 2) {
            ifstream file(argv[1]);
            if (!file) {
                cerr << "Could not open input file: " << argv[1] << "\n";
                return 1;
            }
            program = parseProgram(file);
        }

        Simulator sim(program);
        sim.run();
        sim.printReport(cout);
        return 0;
    } catch (const exception &e) {
        cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
