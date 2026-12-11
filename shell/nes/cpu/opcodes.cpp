#include "opcodes.hpp"
#include "regs.hpp"
#include "alu.hpp"

extern ALU *alu;
extern RegisterUnit *regs;


const u8 valid_opcodes[] = {
    0x69, 0x65, 0x75, 0x6D, 0x7D, 0x79, 0x61, 0x71, // ADC (add with carry) opcodes


    0x29, 0x25, 0x35, 0x2D, 0x3D, 0x39, 0x21, 0x31, // AND opcodes


    0x0A, 0x06, 0x16, 0x0E, 0x1E, // ASL (arithmetic shift left) opcodes


    0x24, 0x2C, // BIT opcodes
    

    // branch opcodes
    
    0x10, // BPL (branch if plus)


    0x30, // BMI (branch if minus)


    0x50, // BVC (branch if not overflow)


    0x70, // BVS (branch if overflow)


    0x90, // BCC (branch if not carry)


    0xB0, // BCS (branch if carry)


    0xD0, // BNE (branch if not equal)


    0xF0, // BEQ (branch if equal)



    // BRK opcode
    0x00,


    0xC9, 0xC5, 0xD5, 0xCD, 0xDD, 0xD9, 0xC1, 0xD1, // CMP (compare) opcodes


    0xE0, 0xE4, 0xEC, // CPX opcodes


    0xC0, 0xC4, 0xCC, // CPY opcodes


    0xC6, 0xD6, 0xCE, 0xDE, // DEC (decrement) opcodes


    0x49, 0x45, 0x55, 0x4D, 0x5D, 0x59, 0x41, 0x51, // EOR (exclusive or) opcodes


    // flag instructions
    0x18, // CLC (clear carry)
    0x38, // SEC (set carry)
    0x58, // CLI (Clear interrupt)
    0x78, // SEI (set interrupt)
    0xB8, // CLV (clear overflow)
    0xD8, // CLD (clear decimal)
    0xF8, // SED (set decimal)


    0xE6, 0xF6, 0xEE, 0xFE, // INC (increment) opcodes


    0x4C, 0x6C, // JMP (jump) opcodes


    0x20, // JSR (jump to subroutine)


    0xA9, 0xA5, 0xB5, 0xAD, 0xBD, 0xB9, 0xA1, 0xB1, // LDA (load accumulator) opcodes


    0xA2, 0xA6, 0xB6, 0xAE, 0xBE, // LDX (load X register) opcodes


    0xA0, 0xA4, 0xB4, 0xAC, 0xBC, // LDY (load Y register) opcodes


    0x4A, 0x46, 0x56, 0x4E, 0x5E, // LSR (logical shift right) opcodes


    0xEA, // NOP (No Operation) opcode


    0x09, 0x05, 0x15, 0x0D, 0x1D, 0x19, 0x01, 0x11, // ORA (or with accumulator) opcodes


    // register instructions
    0xAA, // TAX (transfer a to x)
    0x8A, // TXA (transfer x to a)
    0xCA, // DEX (decrement x)
    0xE8, // INX (increment x)
    0xA8, // TAY (trasnfer a to y)
    0x98, // TYA (transfer y to a)
    0x88, // DEY (decrement y)
    0xC8, // INY (increment y)


    0x2A, 0x26, 0x36, 0x2E, 0x3E, // ROL (rotate left) opcodes


    0x6A, 0x66, 0x76, 0x6E, 0x7E, // ROR (rotate right) opcodes


    0x40, // RTI (return from interrupt)


    0x60, // RTS (return from subroutine)


    0xE9, 0xE5, 0xF5, 0xED, 0xFD, 0xF9, 0xE1, 0xF1, // SBC (subtract with carry) opcodes


    0x85, 0x95, 0x8D, 0x9D, 0x99, 0x81, 0x91, // STA (store accumulator) opcodes


    // stack instructions
    0x9A, // TXS (transfer x to s)
    0xBA, // TSX (transfer s to x)
    0x48, // PHA (push a)
    0x68, // PLA (pull a)
    0x08, // PHP (push pflags)
    0x28, // PLP (pull pflags)


    0x86, 0x96, 0x8E, // STX (store X register) opcodes


    0x84, 0x94, 0x8C, // STY (store Y register) opcodes
}


u8 imm = 0;
u8 pg_z = 0;
u16 addr = 0;


void adc_imm(void) {
    alu->a = accumulator;
    alu->b = imm;
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_pgz(void) {
    alu->a = accumulator;
    alu->b = memory[pg_z];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_absolute(void) {
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_absolute_x(void) {
    addr += regs->x;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_absolute_y(void) {
    addr += regs->y;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}



void adc_indirect_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    addr = load_16(&memory[addr]);
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}



void adc_indirect_y(void) {
    addr = load_16(&memory[pg_z]);
    addr += regs->y;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void and_imm(void) {
    alu->a = accumulator;
    alu->b = imm;
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_pg_z(void) {
    alu->a = accumulator;
    alu->b = memory[pg_z];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_absolute(void) {
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}

void and_absolute_x(void) {
    addr += (u16)regs->x;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_absolute_y(void) {
    addr += (u16)regs->y;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_indirect_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    addr = load_16(&memory[addr]);
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}


void and_indirect_y(void) {
    addr = load_16(&memory[pg_z]);
    addr += (u16)regs->y;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void asl_a(void) {
    alu->a = accumulator;
    alu->b = accumulator;
    alu->ShiftingUnit(1);
    accumulator = alu->a;
}



void asl_pg_z(void) {
    alu->a = accumulator;
    alu->b = memory[pg_z];
    alu->ShiftingUnit(1);
    accumulator = alu->a
}



void asl_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->ShiftingUnit(1);
    accumulator = alu->a;
}



void asl_absolute(void) {
    alu->a = accumulator;
    alu->b = memory[addr];
    alu->ShiftingUnit(1);
    accumulator = alu->a;
}



void asl_absolute_x(void) {
     addr += (u16)regs->x;
     alu->a = accumulator;
     alu->b = memory[addr];
     accumulator = alu->a;
}




const void *OpcodeTable[] = {adc_imm, adc_pgz, adc_pg_z_x, adc_absolute, adc_absolute_x, 
adc_absolute_y, adc_indirect_x, adc_indirect_y, and_imm, and_pg_z, and_pg_z_x, and_absolute, and_absolute_x, and_absolute_y, and_indirect_x, and_indirect_y, asl_a, asl_pg_z, asl_pg_z_x, asl_absolute, asl_absolute_x};

