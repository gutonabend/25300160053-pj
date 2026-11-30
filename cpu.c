#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);

    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */
    cpu->rA = RNONE;
    cpu->rB = RNONE;
    cpu->valC = 0;

   
    switch (cpu->icode) {
        case I_HALT:
        case I_NOP:
        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
        case I_CALL:
        case I_RET:
        case I_PUSHQ:
        case I_POPQ:
            if (cpu->ifun != 0) {
                cpu->stat = INS;
                return;
            }
            break;
        case I_RRMOVQ:
        case I_JMP:
            if (cpu->ifun > 6) {
                cpu->stat = INS;
                return;
            }
            break;
        case I_ALU:
            if (cpu->ifun > 3) {
                cpu->stat = INS;
                return;
            }
            break;
        default:
            cpu->stat = INS;
            return;
    }

    int need_reg = 0;
    int need_valC = 0;
    switch (cpu->icode) {
        case I_RRMOVQ:
        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
        case I_ALU:
        case I_PUSHQ:
        case I_POPQ:
            need_reg = 1;
            break;
    }
    switch (cpu->icode) {
        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
        case I_JMP:
        case I_CALL:
            need_valC = 1;
            break;
    }

    if (need_reg) {
        uint64_t reg_byte =
            read_mem(cpu, cpu->pc + 1, 1);

        if (cpu->stat != AOK) return;

        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);

        if (cpu->icode == I_IRMOVQ) {
            if (cpu->rA != RNONE || cpu->rB == RNONE) {
                cpu->stat = INS;
                return;
            }
        }
        else if (cpu->icode == I_PUSHQ ||
                 cpu->icode == I_POPQ) {
            if (cpu->rA == RNONE || cpu->rB != RNONE) {
                cpu->stat = INS;
                return;
            }
        }
        else {
            if (cpu->rA == RNONE || cpu->rB == RNONE) {
                cpu->stat = INS;
                return;
            }
        }
    }

    if (need_valC) {
        uint64_t offset = need_reg ? 2 : 1;

        cpu->valC = read_mem(
            cpu,
            cpu->pc + offset,
            8
        );

        if (cpu->stat != AOK) return;
    }

    int instr_len = 1;

    if (need_reg && need_valC)
        instr_len = 10;
    else if (need_valC)
        instr_len = 9;
    else if (need_reg)
        instr_len = 2;

    cpu->valP = cpu->pc + instr_len;

    if (cpu->icode == I_HALT)
        cpu->stat = HLT;
}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的值写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */

    if (cpu->stat != AOK)
        return;


    int srcA = RNONE;
    int srcB = RNONE;

    switch (cpu->icode) {

        case I_RRMOVQ:
        case I_RMMOVQ:
        case I_ALU:
        case I_PUSHQ:
            srcA = cpu->rA;
            break;
     
        case I_POPQ:
        case I_RET:
            srcA = RSP;
            break;
    }

    switch (cpu->icode) {
        case I_RMMOVQ:
        case I_MRMOVQ:
        case I_ALU:
            srcB = cpu->rB;
            break;
        case I_PUSHQ:
        case I_POPQ:
        case I_CALL:
        case I_RET:
            srcB = RSP;
            break;
    }

  
    cpu->valA = (srcA == RNONE) ? 0 : cpu->reg[srcA];
    cpu->valB = (srcB == RNONE) ? 0 : cpu->reg[srcB];
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
   if (cpu->stat != AOK) return;

    cpu->valE = 0;
    cpu->cnd = 0;

    switch (cpu->icode) {
    case I_RRMOVQ:
        cpu->valE = cpu->valA;
        cpu->cnd = check_cond(cpu, cpu->ifun);
        break;

    case I_IRMOVQ:
        cpu->valE = cpu->valC;
        break;

    case I_RMMOVQ:
    case I_MRMOVQ:
        cpu->valE = cpu->valB + cpu->valC;
        break;

    case I_ALU: {
        uint64_t a = cpu->valA;
        uint64_t b = cpu->valB;

        switch (cpu->ifun) {
        case 0: cpu->valE = b + a; break;  // addq
        case 1: cpu->valE = b - a; break;  // subq
        case 2: cpu->valE = b & a; break;  // andq
        case 3: cpu->valE = b ^ a; break;  // xorq
        default:
            cpu->stat = INS;
            return;
        }

        int signA = (int)(a >> 63);
        int signB = (int)(b >> 63);
        int signE = (int)(cpu->valE >> 63);

        cpu->zf = (cpu->valE == 0);
        cpu->sf = signE;

        if (cpu->ifun == 0) {
            cpu->of = (signA == signB) && (signE != signB);
        } else if (cpu->ifun == 1) {
            cpu->of = (signA != signB) && (signE != signB);
        } else {
            cpu->of = 0;
        }
        break;
    }

    case I_CALL:
    case I_PUSHQ:
        cpu->valE = cpu->valB - 8;
        break;

    case I_RET:
    case I_POPQ:
        cpu->valE = cpu->valB + 8;
        break;

    case I_JMP:
        cpu->cnd = check_cond(cpu, cpu->ifun);
        break;

    default:
        break;
    }
}

void memory_stage(CPU *cpu)
{
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */
   if (cpu->stat != AOK) return;

    cpu->valM = 0;

    switch (cpu->icode) {
    case I_RMMOVQ:
    case I_PUSHQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;

    case I_CALL:
        write_mem(cpu, cpu->valE, 8, cpu->valP);
        break;

    case I_MRMOVQ:
        cpu->valM = read_mem(cpu, cpu->valE, 8);
        break;

    case I_POPQ:
    case I_RET:
        cpu->valM = read_mem(cpu, cpu->valA, 8);
        break;

    default:
        break;
    }
}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    if (cpu->stat != AOK && cpu->stat != ADR) return;

    int dstE = RNONE;
    int dstM = RNONE;

    switch (cpu->icode) {
    case I_RRMOVQ:
        if (cpu->cnd) dstE = cpu->rB;
        break;

    case I_IRMOVQ:
    case I_ALU:
        dstE = cpu->rB;
        break;

    case I_MRMOVQ:
        dstM = cpu->rA;
        break;

    case I_CALL:
    case I_RET:
    case I_PUSHQ:
        dstE = RSP;
        break;

    case I_POPQ:
        dstE = RSP;
        dstM = cpu->rA;
        break;

    default:
        break;
    }

    if (dstE != RNONE) cpu->reg[dstE] = cpu->valE;
    if (dstM != RNONE) cpu->reg[dstM] = cpu->valM;
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、条件跳转、ret 或顺序执行选择下一条指令的地址。 */
   if (cpu->stat != AOK) return;

    switch (cpu->icode) {
    case I_CALL:
        cpu->pc = cpu->valC;
        break;

    case I_JMP:
        cpu->pc = cpu->cnd ? cpu->valC : cpu->valP;
        break;

    case I_RET:
        cpu->pc = cpu->valM;
        break;

    default:
        cpu->pc = cpu->valP;
        break;
    }
}
