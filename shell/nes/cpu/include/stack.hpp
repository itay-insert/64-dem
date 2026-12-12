#pragma once
#include "uint_definitions.h"


void jump_to_subroutine(u16 addr);
void return_from_subroutine(void);
void return_from_interrupt(void);
void brk(void);