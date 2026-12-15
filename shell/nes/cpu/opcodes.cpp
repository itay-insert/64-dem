#include "opcodes.hpp"
#include "regs.hpp"
#include "alu.hpp"
#include "branch.hpp"
#include "stack.hpp"
#include "flags.hpp"
#include "mem.hpp"
#include <vector>

#define CMP 0x04
#define DEC 1

#define AND 0
#define OR 1
#define XOR 2


#define ASL 0
#define LSR 1
#define ROL 2
#define ROR 3

extern ALU *alu;
extern RegisterUnit *regs;

// there are at least 151 valid 6502 opcodes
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
};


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
    alu->b = read_mem(pg_z);
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_absolute_x(void) {
    addr += regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(0);
    accumulator = alu->a;
}


void adc_absolute_y(void) {
    addr += regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(0);
    accumulator = alu->a;
}



void adc_indirect_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    addr = load_16(addr);
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(0);
    accumulator = alu->a;
}



void adc_indirect_y(void) {
    addr = load_16(pg_z);
    addr += regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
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
    alu->b = read_mem(pg_z);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}

void and_absolute_x(void) {
    addr += (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_absolute_y(void) {
    addr += (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void and_indirect_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    addr = load_16(addr);
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}


void and_indirect_y(void) {
    addr = load_16(pg_z);
    addr += (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(0);
    accumulator = alu->a;
}



void asl_a(void) {
    alu->a = accumulator;
    alu->b = 1;
    alu->ShiftingUnit(0);
    accumulator = alu->a;
}



void asl_pg_z(void) {
    alu->b = 1;
    alu->a = read_mem(pg_z);
    alu->ShiftingUnit(0);
    write_mem(pg_z, alu->a);
}



void asl_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(0);
    write_mem(addr, alu->a);
}



void asl_absolute(void) {
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(0);
    write_mem(addr, alu->a);
}



void asl_absolute_x(void) {
    addr += (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(0); 
    write_mem(addr, alu->a);
}


void bit_pg_z(void) {
    alu->a = accumulator;
    alu->b = read_mem(pg_z);
    alu->ALU_op(0x05); // BIT
}


void bit_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(0x05); // BIT
}


void bpl(void) {
    branch(BPL, true, (u16)pg_z);
}


void bmi(void) {
    branch(BMI, true, (u16)pg_z);
}

void bvc(void) {
    branch(BVC, true, (u16)pg_z);
}


void bvs(void) {
    branch(BVS, true, (u16)pg_z);
}


void bcc(void) {
    branch(BCC, true, (u16)pg_z);
}


void bcs(void) {
    branch(BCS, true, (u16)pg_z);
}


void bne(void) {
    branch(BNE, true, (u16)pg_z);
}


void beq(void) {
    branch(BEQ, true, (u16)pg_z);
}


void cmp_imm(void) {
    alu->a = accumulator;
    alu->b = imm;
    alu->ALU_op(CMP);
}


void cmp_pg_z(void) {
    alu->a = accumulator;
    alu->b = read_mem(pg_z);
    alu->ALU_op(CMP);
}


void cmp_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}


void cmp_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}


void cmp_absolute_x(void) {
    addr = addr + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}


void cmp_absolute_y(void) {
    addr = addr + (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}


void cmp_indirect_x(void) {
    addr = load_16((u16)((u16)pg_z + (u16)regs->x));
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}


void cmp_indirect_y(void) {
    addr = load_16(pg_z) + (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}



void cpx_imm(void) {
    alu->a = regs->x;
    alu->b = imm;
    alu->ALU_op(CMP);
}


void cpx_pg_z(void) {
    alu->a = regs->x;
    alu->b = read_mem(pg_z);
    alu->ALU_op(CMP);
}


void cpx_absolute(void) {
    alu->a = regs->x;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}


void cpy_imm(void) {
    alu->a = regs->y;
    alu->b = imm;
    alu->ALU_op(CMP);
}


void cpy_pg_z(void) {
    alu->a = regs->y;
    alu->b = read_mem(pg_z);
    alu->ALU_op(CMP);
}


void cpy_absolute(void) {
    alu->a = regs->y;
    alu->b = read_mem(addr);
    alu->ALU_op(CMP);
}

void dec_pg_z(void) {
    alu->a = read_mem(pg_z);
    alu->incdec_unit(DEC);
    write_mem(pg_z, alu->a);
}


void dec_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = read_mem(addr);
    alu->incdec_unit(DEC);
    write_mem(addr, alu->a);
}


void dec_absolute(void) {
    alu->a = read_mem(addr);
    alu->incdec_unit(DEC);
    write_mem(addr, alu->a);
}


void dec_absolute_x(void) {
    addr += (u16)regs->x;
    alu->a = read_mem(addr);
    alu->incdec_unit(DEC);
    write_mem(addr, alu->a);
}


void eor_imm(void) {
    alu->a = accumulator;
    alu->b = imm;
    alu->BitwiseUnit(2);
    accumulator = alu->a;
};


void eor_pg_z(void) {
    alu->a = accumulator;
    alu->b = read_mem(pg_z);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}


void eor_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}


void eor_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}


void eor_absolute_x(void) {
    addr += (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}



void eor_absolute_y(void) {
    addr += (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}


void eor_indirect_x(void) {
    addr = load_16((u16)((u16)pg_z + (u16)regs->x));
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}


void eor_indirect_y(void) {
    addr = load_16(pg_z) + (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(2);
    accumulator = alu->a;
}


void clc(void) {
    set_Flags(CLC); // clear carry
}

void sec(void) {
    set_Flags(SEC); // set carry
}

void cli(void) {
    set_Flags(CLI); // clear interrupt
}


void sei(void) {
    set_Flags(SEI); // set interrupt
}


void clv(void) {
    set_Flags(CLV); // clear overflow
}


void cld(void) {
    set_Flags(CLD); // clear decimal
}


void sed(void) {
    set_Flags(SED); // set decimal
}


void inc_pg_z(void) {
    alu->a = read_mem(pg_z);
    alu->incdec_unit(INC);
    write_mem(pg_z, alu->a);
}


void inc_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = read_mem(addr);
    alu->incdec_unit(INC);
    write_mem(addr, alu->a);
}


void inc_absolute(void) {
    alu->a = read_mem(addr);
    alu->incdec_unit(INC);
    write_mem(addr, alu->a);
}


void inc_absolute_x(void) {
    addr += (u16)regs->x;
    alu->a = read_mem(addr);
    alu->incdec_unit(INC);
    write_mem(addr, alu->a);
}


void jmp_absolute(void) {
    branch(JMP, false, addr);
}

void jmp_indirect(void) {
    addr = load_16(addr);
    branch(JMP, false, addr);
}

void jsr(void) {
    jump_to_subroutine(addr);
}


void lda_imm(void) {
    accumulator = imm;
}

void lda_pg_z(void) {
    accumulator = read_mem(pg_z);
}


void lda_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    accumulator = read_mem(addr);
}

void lda_absolute(void) {
    accumulator = read_mem(addr);
}


void lda_absolute_x(void) {
    addr += (u16)regs->x;
    accumulator = read_mem(addr);
}


void lda_absolute_y(void) {
    addr += (u16)regs->y;
    accumulator = read_mem(addr);
}


void lda_indirect_x(void) {
    addr = load_16((u16)((u16)pg_z + (u16)regs->x));
    accumulator = read_mem(addr);
}


void lda_indirect_y(void) {
    addr = load_16(pg_z) + (u16)regs->y;
    accumulator = read_mem(addr);
}


void ldx_imm(void) {
    regs->x = imm;
}


void ldx_pg_z(void) {
    regs->x = read_mem(pg_z);
}


void ldx_pg_z_y(void) {
    addr = (u16)pg_z + (u16)regs->y;
    regs->x = read_mem(addr);
}


void ldx_absolute(void) {
    regs->x = read_mem(addr);
}


void ldx_absolute_y(void) {
    addr += (u16)regs->y;
    regs->x = read_mem(addr);
}


void ldy_imm(void) {
    regs->y = imm;
}


void ldy_pg_z(void) {
    regs->y = read_mem(pg_z);
}


void ldy_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    regs->y = read_mem(addr);
}


void ldy_absolute(void) {
    regs->y = read_mem(addr);
}


void ldy_absolute_x(void) {
    addr += (u16)regs->x;
    regs->y = read_mem(addr);
}


void lsr_a(void) {
    alu->a = accumulator;
    alu->b = 1;
    alu->ShiftingUnit(LSR);
    accumulator = alu->a;
}


void lsr_pg_z(void) {
    alu->b = 1;
    alu->a = read_mem(pg_z);
    alu->ShiftingUnit(LSR);
    write_mem(pg_z, alu->a);
}


void lsr_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(LSR);
    write_mem(addr, alu->a);
}


void lsr_absolute(void) {
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(LSR);
    write_mem(addr, alu->a);
}


void lsr_absolute_x(void) {
    addr += (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(LSR);
    write_mem(addr, alu->a);
}


void nop(void) {
    __asm__ volatile("NOP");
}


void ora_imm(void) {
    alu->a = accumulator;
    alu->b = imm;
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
};


void ora_pg_z(void) {
    alu->a = accumulator;
    alu->b = read_mem(pg_z);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}


void ora_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}


void ora_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}


void ora_absolute_x(void) {
    addr += (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}



void ora_absolute_y(void) {
    addr += (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}


void ora_indirect_x(void) {
    addr = load_16((u16)((u16)pg_z + (u16)regs->x));
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}


void ora_indirect_y(void) {
    addr = load_16(pg_z) + (u16)regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->BitwiseUnit(OR);
    accumulator = alu->a;
}


void tax(void) {
    regs->x = accumulator;
}


void txa(void) {
    accumulator = regs->x;
}


void dex(void) {
    alu->a = regs->x;
    alu->incdec_unit(DEC);
    regs->x = alu->a;
}


void inx(void) {
    alu->a = regs->x;
    alu->incdec_unit(INC);
    regs->x = alu->a;
}


void tay(void) {
    regs->y = accumulator;
}


void tya(void) {
    accumulator = regs->y;
}

void dey(void) {
    alu->a = regs->y;
    alu->incdec_unit(DEC);
    regs->y = alu->a;
}


void iny(void) {
    alu->a = regs->y;
    alu->incdec_unit(INC);
    regs->y = alu->a;
}


void rol_a(void) {
    alu->a = accumulator;
    alu->b = 1;
    alu->ShiftingUnit(ROL);
    accumulator = alu->a;
}


void rol_pg_z(void) {
    alu->b = 1;
    alu->a = read_mem(pg_z);
    alu->ShiftingUnit(ROL);
    write_mem(pg_z, alu->a);
}


void rol_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(ROL);
    write_mem(addr, alu->a);
}


void rol_absolute(void) {
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(ROL);
    write_mem(addr, alu->a);
}


void rol_absolute_x(void) {
    addr += (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(ROL);
    write_mem(addr, alu->a);
}



void ror_a(void) {
    alu->a = accumulator;
    alu->b = 1;
    alu->ShiftingUnit(ROR);
    accumulator = alu->a;
}


void ror_pg_z(void) {
    alu->b = 1;
    alu->a = read_mem(pg_z);
    alu->ShiftingUnit(ROR);
    write_mem(pg_z, alu->a);
}


void ror_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(ROR);
    write_mem(addr, alu->a);
}


void ror_absolute(void) {
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(ROR);
    write_mem(addr, alu->a);
}


void ror_absolute_x(void) {
    addr += (u16)regs->x;
    alu->b = 1;
    alu->a = read_mem(addr);
    alu->ShiftingUnit(ROR);
    write_mem(addr, alu->a);
}


void sbc_imm(void) {
    alu->a = accumulator;
    alu->b = imm;
    alu->AddSubUnit(1);
    accumulator = alu->a;
}


void sbc_pgz(void) {
    alu->a = accumulator;
    alu->b = read_mem(pg_z);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}


void sbc_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}


void sbc_absolute(void) {
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}


void sbc_absolute_x(void) {
    addr += regs->x;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}


void sbc_absolute_y(void) {
    addr += regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}



void sbc_indirect_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    addr = load_16(addr);
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}



void sbc_indirect_y(void) {
    addr = load_16(pg_z);
    addr += regs->y;
    alu->a = accumulator;
    alu->b = read_mem(addr);
    alu->AddSubUnit(1);
    accumulator = alu->a;
}


void sta_pg_z(void) {
    write_mem(pg_z, accumulator);
}

void sta_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    write_mem(addr, accumulator);
}


void sta_absolute(void) {
    write_mem(addr, accumulator);
}

void sta_absolute_x(void) {
    addr += (u16)regs->x;
    write_mem(addr, accumulator);
}

void sta_absolute_y(void) {
    addr += (u16)regs->y;
    write_mem(addr, accumulator);
}

void sta_indirect_x(void) {
    addr = load_16((u16)((u16)pg_z + (u16)regs->x));
    write_mem(addr, accumulator);
}


void sta_indirect_y(void) {
    addr = load_16(pg_z) + (u16)regs->y;
    write_mem(addr, accumulator);
}



void txs(void) {
    sp = regs->x;
}

void tsx(void) {
    regs->x = sp;
}

void pha(void) {
    stack_transfers(PHA);
}


void pla(void) {
    stack_transfers(PLA);
}

void php(void) {
    stack_transfers(PHP);
}


void plp(void) {
    stack_transfers(PLP);
}


void stx_pg_z(void) {
    write_mem(pg_z, regs->x);
}

void stx_pg_z_y(void) {
    addr = (u16)pg_z + (u16)regs->y;
    write_mem(addr, regs->x);
}


void stx_absolute(void) {
    write_mem(addr, regs->x);
}

void sty_pg_z(void) {
    write_mem(pg_z, regs->y);
}

void sty_pg_z_x(void) {
    addr = (u16)pg_z + (u16)regs->x;
    write_mem(addr, regs->y);
}


void sty_absolute(void) {
    write_mem(addr, regs->y);
}

using OpcodeHandler = void(*)();

std::vector<OpcodeHandler> OpcodeTable = {
    adc_imm,
    adc_pgz,
    adc_pg_z_x,
    adc_absolute,
    adc_absolute_x,
    adc_absolute_y,
    adc_indirect_x,
    adc_indirect_y,
    and_imm,
    and_pg_z,
    and_pg_z_x,
    and_absolute,
    and_absolute_x,
    and_absolute_y,
    and_indirect_x,
    and_indirect_y,
    asl_a,
    asl_pg_z,
    asl_pg_z_x,
    asl_absolute,
    asl_absolute_x,
    bit_pg_z,
    bit_absolute,
    bpl, bmi, bvc, bvs, bcc, bcs, bne, beq,
    brk, 
    cmp_imm, cmp_pg_z, cmp_pg_z_x, cmp_absolute, cmp_absolute_x, cmp_absolute_y,
    cmp_indirect_x, cmp_indirect_y,
    cpx_imm, cpx_pg_z, cpx_absolute,
    cpy_imm, cpy_pg_z, cpy_absolute,
    dec_pg_z, dec_pg_z_x, dec_absolute, dec_absolute_x,
    eor_imm, eor_pg_z, eor_pg_z_x, eor_absolute, eor_absolute_x, eor_absolute_y, eor_indirect_x,
    eor_indirect_y,
    clc, sec, cli, sei, clv, cld, sed,
    inc_pg_z, inc_pg_z_x, inc_absolute, inc_absolute_x,
    jmp_absolute, jmp_indirect,
    jsr,
    lda_imm, lda_pg_z, lda_pg_z_x, lda_absolute, lda_absolute_x, lda_absolute_y, lda_indirect_x,
    lda_indirect_y,
    ldx_imm, ldx_pg_z, ldx_pg_z_y, ldx_absolute, ldx_absolute_y,
    ldy_imm, ldy_pg_z, ldy_pg_z_x, ldy_absolute, ldy_absolute_x,
    lsr_a, lsr_pg_z, lsr_pg_z_x, lsr_absolute, lsr_absolute_x,
    nop,
    ora_imm, ora_pg_z, ora_pg_z_x, ora_absolute, ora_absolute_x, ora_absolute_y, ora_indirect_x,
    ora_indirect_y,
    tax, txa, dex, inx, tay, tya, dey, iny,
    rol_a, rol_pg_z, rol_pg_z_x, rol_absolute, rol_absolute_x,
    ror_a, ror_pg_z, ror_pg_z_x, ror_absolute, ror_absolute_x,
    return_from_interrupt,
    return_from_subroutine,
    sbc_imm, sbc_pg_z, sbc_pg_z_x, sbc_absolute, sbc_absolute_x, sbc_absolute_y, 
    sbc_indirect_x, sbc_indirect_y, 
    sta_pg_z, sta_pg_z_x, sta_absolute, sta_absolute_x, sta_absolute_y, sta_indirect_x,
    sta_indirect_y,
    txs, tsx, pha, pla, php, plp,
    stx_pg_z, stx_pg_z_y, stx_absolute,
    sty_pg_z, sty_pg_z_x, sty_absolute
};



void match_opcode(u8 Base) {
    for (u8 i = 0; i < 151; i++) {
        if (Base == valid_opcodes[i]) { // search for a matching opcode
            OpcodeTable[i](); // call the corresponding opcode function if matched
            return;
        }
    }

    nop(); // else call nop
}