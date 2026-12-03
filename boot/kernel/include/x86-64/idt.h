#ifndef IDT_H
#define IDT_H
#include "uint_definitions.h"
#include "c_compat.h"

KERNEL_EXTERN_C_BEGIN

#define INTERRUPT_GATE 0x0E

void idt_set_gate(u8 entry, u64 address, u8 ist, u8 type);
void idt_reload(void);
void setup_execptions(void);
KERNEL_EXTERN_C_END

#endif
