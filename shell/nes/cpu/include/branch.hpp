#pragma once

#include "uint_definitions.h"

#define JMP 0
#define BCS 1
#define BCC 2
#define BEQ 3
#define BNE 4
#define BMI 5
#define BPL 6
#define BVS 7
#define BVC 8


void branch(u8 op, bool rel, u16 val);