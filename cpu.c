#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    // 1. 读取指令的第一个字节
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    if (cpu->stat != AOK) return;

    // 高 4 位是 icode，低 4 位是 ifun
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 0xF);

    // 默认没有使用寄存器
    cpu->rA = RNONE;
    cpu->rB = RNONE;

    // 默认下一条指令地址为当前地址 + 1
    uint64_t pos = cpu->pc + 1;

    int need_reg = 0;
    int need_imm = 0;

    // 2. 检查指令类型及 ifun 是否合法
    switch (cpu->icode) {
    case I_HALT:
case I_NOP:
case I_RET:
    if (cpu->ifun != 0) {
        cpu->stat = INS;
        return;
    }
    break;

case I_CALL:
    if (cpu->ifun != 0) {
        cpu->stat = INS;
        return;
    }
    need_imm = 1;
    break;

case I_PUSHQ:
case I_POPQ:
    if (cpu->ifun != 0) {
        cpu->stat = INS;
        return;
    }
    need_reg = 1;
    break;

    case I_RRMOVQ:
        if (cpu->ifun > 6) {
            cpu->stat = INS;
            return;
        }
        need_reg = 1;
        break;

    case I_IRMOVQ:
    case I_RMMOVQ:
    case I_MRMOVQ:
        if (cpu->ifun != 0) {
            cpu->stat = INS;
            return;
        }
        need_reg = 1;
        need_imm = 1;
        break;

    case I_ALU:
        if (cpu->ifun > 3) {
            cpu->stat = INS;
            return;
        }
        need_reg = 1;
        break;

    case I_JMP:
        if (cpu->ifun > 6) {
            cpu->stat = INS;
            return;
        }
        need_imm = 1;
        break;

    default:
        cpu->stat = INS;
        return;
    }

    // halt 指令直接结束
    if (cpu->icode == I_HALT) {
        cpu->stat = HLT;
        return;
    }

    // 3. 读取寄存器字节
    if (need_reg) {
        uint64_t reg_byte = read_mem(cpu, pos, 1);
        if (cpu->stat != AOK) return;

        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 0xF);

        pos++;

        // 检查寄存器编号及特殊编码
        if (cpu->icode == I_IRMOVQ) {
            if (cpu->rA != RNONE || cpu->rB == RNONE) {
                cpu->stat = INS;
                return;
            }
        } else if (cpu->icode == I_PUSHQ ||
                   cpu->icode == I_POPQ) {
            if (cpu->rA == RNONE || cpu->rB != RNONE) {
                cpu->stat = INS;
                return;
            }
        } else {
            if (cpu->rA == RNONE || cpu->rB == RNONE) {
                cpu->stat = INS;
                return;
            }
        }
    }

    // 4. 读取 8 字节立即数
    if (need_imm) {
        cpu->valC = read_mem(cpu, pos, 8);
        if (cpu->stat != AOK) return;

        pos += 8;
    }

    // 5. 计算下一条指令的地址
    cpu->valP = pos;
}

void decode(CPU *cpu)
{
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
    case I_CALL:
        srcA = RSP;
        break;

    default:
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

    default:
        break;
    }

    cpu->valA = (srcA == RNONE) ? 0 : cpu->reg[srcA];
    cpu->valB = (srcB == RNONE) ? 0 : cpu->reg[srcB];
}

void execute(CPU *cpu)
{
    uint64_t aluA = 0;
    uint64_t aluB = 0;
    uint64_t result = 0;

    switch (cpu->icode) {
    case I_RRMOVQ:
        aluA = cpu->valA;
        break;

    case I_IRMOVQ:
    case I_RMMOVQ:
    case I_MRMOVQ:
        aluA = cpu->valC;
        break;

    case I_ALU:
        aluA = cpu->valA;
        break;

    case I_CALL:
    case I_PUSHQ:
        aluA = (uint64_t)-8;
        break;

    case I_RET:
    case I_POPQ:
        aluA = 8;
        break;

    default:
        break;
    }

    switch (cpu->icode) {
    case I_RMMOVQ:
    case I_MRMOVQ:
    case I_ALU:
    case I_CALL:
    case I_PUSHQ:
    case I_RET:
    case I_POPQ:
        aluB = cpu->valB;
        break;

    default:
        break;
    }

    switch (cpu->icode) {
    case I_ALU:
        switch (cpu->ifun) {
        case 0:
            result = aluB + aluA;
            break;
        case 1:
            result = aluB - aluA;
            break;
        case 2:
            result = aluB & aluA;
            break;
        case 3:
            result = aluB ^ aluA;
            break;
        default:
            cpu->stat = INS;
            return;
        }

        cpu->zf = (result == 0);
        cpu->sf = (int)(result >> 63);

        if (cpu->ifun == 0) {
            cpu->of = (int)((~(aluA ^ aluB) & (aluB ^ result)) >> 63);
        } else if (cpu->ifun == 1) {
            cpu->of = (int)(((aluA ^ aluB) & (aluB ^ result)) >> 63);
        } else {
            cpu->of = 0;
        }
        break;

    default:
        result = aluA + aluB;
        break;
    }

    cpu->valE = result;

    if (cpu->icode == I_RRMOVQ || cpu->icode == I_JMP) {
        cpu->cnd = check_cond(cpu, cpu->ifun);
    } else {
        cpu->cnd = 1;
    }
}

void memory_stage(CPU *cpu)
{
    cpu->valM = 0;

    switch (cpu->icode) {
    case I_RMMOVQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;

    case I_MRMOVQ:
        cpu->valM = read_mem(cpu, cpu->valE, 8);
        break;

    case I_PUSHQ:
        write_mem(cpu, cpu->valE, 8, cpu->valA);
        break;

    case I_POPQ:
    case I_RET:
        cpu->valM = read_mem(cpu, cpu->valA, 8);
        break;

    case I_CALL:
        write_mem(cpu, cpu->valE, 8, cpu->valP);
        break;

    default:
        break;
    }
}

void write_back(CPU *cpu)
{
    int dstE = RNONE;
    int dstM = RNONE;

    switch (cpu->icode) {
    case I_RRMOVQ:
        if (cpu->cnd) {
            dstE = cpu->rB;
        }
        break;

    case I_IRMOVQ:
    case I_ALU:
        dstE = cpu->rB;
        break;

    case I_CALL:
    case I_RET:
    case I_PUSHQ:
    case I_POPQ:
        dstE = RSP;
        break;

    default:
        break;
    }

    switch (cpu->icode) {
    case I_MRMOVQ:
        dstM = cpu->rA;
        break;

    case I_POPQ:
        dstM = cpu->rA;
        break;

    default:
        break;
    }

    if (dstE != RNONE) {
        cpu->reg[dstE] = cpu->valE;
    }

    if (dstM != RNONE) {
        cpu->reg[dstM] = cpu->valM;
    }
}

void update_pc(CPU *cpu)
{
    switch (cpu->icode) {
    case I_CALL:
        cpu->pc = cpu->valC;
        break;

    case I_JMP:
        if (cpu->cnd) {
            cpu->pc = cpu->valC;
        } else {
            cpu->pc = cpu->valP;
        }
        break;

    case I_RET:
        cpu->pc = cpu->valM;
        break;

    default:
        cpu->pc = cpu->valP;
        break;
    }
}