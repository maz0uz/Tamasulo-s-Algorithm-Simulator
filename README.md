# femTomas - Tomasulo Algorithm Simulator

**CSCE 3301 - Computer Architecture**  
**Spring 2026 - Project 2**

## Team Members

| Name | ID |
|---|---|
| Amonios Beshara | 900232679 |
| Mohamed Azouz | 900225230 |

---

## Project Summary

**femTomas** is a C++ console simulator for a simplified 16-bit RISC processor using the non-speculative version of **Tomasulo's algorithm**.

The simulator models the three back-end stages required by the project:

1. Issue
2. Execute
3. Write

The processor is **single-issue** and uses an **always-not-taken predictor** for `BEQ` conditional branches.

The simulator outputs:

- A per-instruction timing table showing:
  - issue cycle
  - execution start cycle
  - execution finish cycle
  - write cycle
- Total execution time in cycles
- IPC
- Number of conditional branches
- Number of branch mispredictions
- Branch misprediction percentage
- Final register values
- Memory values written during execution

---

## Bonus Features Implemented

This version includes the following two bonus features.

### 1. Variable Hardware Organization

The input file may contain an optional `HARDWARE` section where the user specifies:

- the number of reservation stations for each unit type
- the number of execution cycles for each unit type

Supported unit names:

| Unit Name | Description |
|---|---|
| `LOAD` | Load unit |
| `STORE` | Store unit |
| `BEQ` | Conditional branch unit |
| `CALLRET` | Shared call/return unit |
| `ADDSUB` | Shared add/subtract unit |
| `AND` | Bitwise AND unit |
| `MUL` | Multiply unit |

### 2. Assembly Parser With Labels

The parser supports assembly programs with labels. Labels may appear on their own line or on the same line as an instruction.

Example:

```asm
loop:
    SUB R1, R1, R2
    BEQ R1, R0, done
    BEQ R0, R0, loop

done: STORE R1, 2(R0)
```

The parser automatically converts:

- `BEQ` labels into PC-relative offsets
- `CALL` labels into absolute target addresses

---

## Source Code Files

The source code is stored in the `src` folder.

| File | Purpose |
|---|---|
| `src/main.cpp` | Program entry point. Reads the input file, calls the parser, creates the simulator, runs the simulation, and prints the final report. |
| `src/Types.h` / `src/Types.cpp` | Defines the main data structures used by the project. |
| `src/Utils.h` / `src/Utils.cpp` | Contains helper functions for trimming strings, parsing numbers/registers, removing comments, tokenizing assembly lines, and forcing values into 16-bit form. |
| `src/Parser.h` / `src/Parser.cpp` | Contains the parser. It handles `START`, `MEM`, `HARDWARE`, `PROGRAM`, `END`, labels, and assembly instructions. |
| `src/Simulator.h` / `src/Simulator.cpp` | Contains the Tomasulo simulation engine. |

Main structures defined in `Types` include:

- `Op`
- `UnitConfig`
- `HardwareConfig`
- `Instruction`
- `Program`
- `DynamicInstruction`
- `ReservationStation`

The simulator handles:

- reservation stations
- register status table
- instruction issue
- execution start
- execution progress
- write-back
- load/store hazards
- branch misprediction handling
- performance metric calculation
- final report printing

---

## Building the Project

This project uses standard C++ and was built using `g++`.

Recommended compile command from inside the `src` folder:

```powershell
g++ -std=c++17 .\main.cpp .\Types.cpp .\Utils.cpp .\Parser.cpp .\Simulator.cpp -o femTomas.exe
```

Although the command above uses C++17, the code may also compile with older standards depending on your compiler setup.

---

## Running the Simulator

Run the program with an input file.

From inside the `src` folder on Windows:

```powershell
.\femTomas.exe ..\Tests\test1.ft
```

The program prints the simulation report directly to the console.

To save the output to a file:

```powershell
.\femTomas.exe ..\Tests\test1.ft > output_test1.txt
```

> **Important:** The current program is intended to be run with an input file argument.

---

## Input File Format

A typical input file looks like this:

```asm
HARDWARE
LOAD 2 8
STORE 2 8
BEQ 2 1
CALLRET 1 1
ADDSUB 4 2
AND 2 1
MUL 1 8
ENDHARDWARE

START 0

MEM 0 5
MEM 1 10

PROGRAM
LOAD R1, 0(R0)
LOAD R2, 1(R0)
ADD R3, R1, R2
STORE R3, 2(R0)
END
```

The `HARDWARE` section is optional. If it is not provided, the simulator uses the default project hardware configuration.

### Default Hardware Configuration

| Unit | Reservation Stations | Execution Cycles |
|---|---:|---:|
| `LOAD` | 2 | 8 |
| `STORE` | 2 | 8 |
| `BEQ` | 2 | 1 |
| `CALLRET` | 1 | 1 |
| `ADDSUB` | 4 | 2 |
| `AND` | 2 | 1 |
| `MUL` | 1 | 8 |

---

## Input Directives

### `START`

```asm
START <address>
```

Sets the starting address of the program.

Example:

```asm
START 0
```

### `MEM`

```asm
MEM <address> <value>
```

Initializes one memory word before simulation begins.

Example:

```asm
MEM 0 5
```

This means:

```text
memory[0] = 5
```

### `PROGRAM`

```asm
PROGRAM
```

Marks the beginning of the assembly program.

### `END`

```asm
END
```

Marks the end of the input file.

### `HARDWARE`

```asm
HARDWARE
<unit> <reservation_station_count> <execution_cycles>
ENDHARDWARE
```

This section is optional and must appear before the program instructions.

Example:

```asm
HARDWARE
LOAD 2 8
STORE 2 8
BEQ 2 1
CALLRET 1 1
ADDSUB 2 2
AND 2 1
MUL 1 12
ENDHARDWARE
```

This example makes `MUL` take 12 cycles and gives `ADD/SUB` only 2 reservation stations.

---

## Supported Instructions

### `LOAD`

```asm
LOAD rA, offset(rB)
```

Loads `memory[rB + offset]` into `rA`.

Example:

```asm
LOAD R1, 0(R0)
```

The offset must be a 5-bit signed value from `-16` to `+15`.

### `STORE`

```asm
STORE rA, offset(rB)
```

Stores `rA` into `memory[rB + offset]`.

Example:

```asm
STORE R1, 2(R0)
```

The offset must be a 5-bit signed value from `-16` to `+15`.

### `BEQ`

```asm
BEQ rA, rB, offsetOrLabel
```

If `rA == rB`, branches to:

```text
PC + 1 + offset
```

If a label is used, the parser calculates the correct offset automatically.

Example:

```asm
BEQ R1, R0, done
```

### `CALL`

```asm
CALL addressOrLabel
```

Stores `PC + 1` in `R1` and branches to the target address or label.

Example:

```asm
CALL multiplyRoutine
```

### `RET`

```asm
RET
```

Branches to the address stored in `R1`.

### `ADD`

```asm
ADD rA, rB, rC
```

Computes:

```text
rA = rB + rC
```

### `SUB`

```asm
SUB rA, rB, rC
```

Computes:

```text
rA = rB - rC
```

### `AND`

```asm
AND rA, rB, rC
```

Computes:

```text
rA = rB & rC
```

### `MUL`

```asm
MUL rA, rB, rC
```

Computes the lower 16 bits of:

```text
rB * rC
```

and stores the result in `rA`.

---

## Label Format

Labels can be written on their own line:

```asm
loop:
    SUB R1, R1, R2
```

Labels can also be written on the same line as an instruction:

```asm
done: STORE R1, 2(R0)
```

Label names may be used as `BEQ` or `CALL` targets.

---

## Comments

Comments start with `#`.

Example:

```asm
ADD R1, R2, R3   # this adds R2 and R3
```

Blank lines are allowed.

---

## Important Assumptions

- The processor has 8 registers: `R0` through `R7`.
- `R0` is always zero and cannot be changed.
- Registers and memory values are treated as 16-bit values.
- Memory is word-addressable.
- Fetch and decode are assumed to take 0 cycles.
- The instruction queue is assumed to already contain the program.
- The simulator models only issue, execute, and write stages.
- The simulator is single-issue.
- `BEQ` uses an always-not-taken branch predictor.
- Instructions after a predicted-not-taken branch may be issued, but they are not allowed to execute or write until older control instructions are resolved.
- `CALL` and `RET` share the `CALLRET` functional unit.
- `ADD` and `SUB` share the `ADDSUB` functional unit.
- No floating-point instructions are supported.
- No input/output instructions are supported.
- No interrupts or exceptions are modeled.
- No cache or virtual memory is modeled.
- There is a one-to-one mapping between reservation stations and functional units.

---

## Load/Store Offset Rule

For `LOAD` and `STORE`, the immediate offset must be between `-16` and `+15`.

Legal:

```asm
LOAD R1, 15(R0)
LOAD R2, -16(R3)
STORE R4, 2(R1)
```

Illegal:

```asm
LOAD R1, 20(R0)
STORE R2, 100(R0)
```

The final memory address may be larger than 15 if the base register contains a larger value. Only the immediate offset is limited to `-16` through `+15`.

---

## Test Files

The `Tests` folder contains the test programs used for this submission.

| Test File | Purpose |
|---|---|
| `Tests/test1.ft` | Tests `LOAD`, `STORE`, `ADD`, and `SUB` with data dependencies. |
| `Tests/test2.ft` | Tests `AND` and `MUL`, including a dependency from `AND` into `MUL`. |
| `Tests/test3.ft` | Tests a `BEQ` label where the branch is not taken. |
| `Tests/test4.ft` | Tests a `BEQ` label where the branch is taken, causing a branch misprediction under the always-not-taken predictor. |
| `Tests/test5.ft` | Tests a loop using labels. This is the required loop-style test. |
| `Tests/test6.ft` | Tests `CALL` and `RET` using a label target. |
| `Tests/test7.ft` | Tests the `HARDWARE` section by changing `MUL` latency and `ADD/SUB` station count. |
| `Tests/test8.ft` | Tests reservation station pressure by using only one `ADD/SUB` reservation station. |
| `Tests/test9.ft` | Tests `offset(base)` addressing where the offset is legal but the final memory address is larger. |

Together, the tests cover all supported instructions and include at least one loop.

---

## Known Issues and Limitations

- The program is a console application, not a GUI.
- The simulator does not support multiple issue.
- The simulator does not implement 1-bit or 2-bit dynamic branch predictors.
- The simulator does not simulate a cache hierarchy.
- The simulator expects the input file to follow the specified syntax.
- The simulator validates `LOAD` and `STORE` offsets as 5-bit signed values from `-16` to `+15`.

---

## How to Run All Tests Manually

From inside the `src` folder on Windows:

```powershell
.\femTomas.exe ..\Tests\test1.ft
.\femTomas.exe ..\Tests\test2.ft
.\femTomas.exe ..\Tests\test3.ft
.\femTomas.exe ..\Tests\test4.ft
.\femTomas.exe ..\Tests\test5.ft
.\femTomas.exe ..\Tests\test6.ft
.\femTomas.exe ..\Tests\test7.ft
.\femTomas.exe ..\Tests\test8.ft
.\femTomas.exe ..\Tests\test9.ft
```

---

## Features Not Implemented

The following bonus features are not implemented:

- GUI application
- Educational step-by-step GUI
- Multiple-issue simulation
- 1-bit and 2-bit dynamic branch predictors
- Cache hierarchy simulation
