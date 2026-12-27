#include "i8080.h"

//T-states for every 8-bit opcode
unsigned char clock_cycles8080[] = {
    4, 10, 7, 5, 5, 5, 7, 4, 4, 10, 7, 5, 5, 5, 7, 4, //0x00..0x0F
    4, 10, 7, 5, 5, 5, 7, 4, 4, 10, 7, 5, 5, 5, 7, 4, //0x10..0x1F
    4, 10, 16, 5, 5, 5, 7, 4, 4, 10, 16, 5, 5, 5 ,7, 4, //0x20..0x2F
    4, 10, 13, 5, 10, 10, 10, 4, 4, 10, 13, 5, 5, 5, 7, 4, //0x30..0x3F

    5, 5, 5, 5, 5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 7, 5, //0x40..0x4F
    5, 5, 5, 5, 5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 7, 5, //0x50..0x5F
    5, 5, 5, 5, 5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 7, 5, //0x60..0x6F
    7, 7, 7, 7, 7, 7, 7, 7, 5, 5, 5, 5, 5, 5, 7, 5, //0x70..0x7F

    4, 4, 4, 4, 4, 4, 7, 4, 4, 4, 4, 4, 4, 4, 7, 4, //0x80..0x8F
    4, 4, 4, 4, 4, 4, 7, 4, 4, 4, 4, 4, 4, 4, 7, 4, //0x90..0x9F
    4, 4, 4, 4, 4, 4, 7, 4, 4, 4, 4, 4, 4, 4, 7, 4, //0xA0..0xAF
    4, 4, 4, 4, 4, 4, 7, 4, 4, 4, 4, 4, 4, 4, 7, 4, //0xB0..0xBF

    11, 10, 10, 10, 17, 11, 7, 11, 11, 10, 10, 10, 17, 17, 7, 11, //0xC0..0xCF
    11, 10, 10, 10, 17, 11, 7, 11, 11, 10, 10, 10, 17, 17, 7, 11, //0xD0..0xDF
    11, 10, 10, 18, 17, 11, 7, 11, 11, 5, 10, 4, 17, 17, 7, 11, //0xE0..0xEF
    11, 10, 10, 4, 17, 11, 7, 11, 11, 5, 10, 4, 17, 17, 7, 11, //0xF0..0xFF
};

int parity(int x, int size){
    int parity_count = 0;
    for(int i = 0; i < size; i++){
        parity_count += x & 1; //masks x with 1 to check LSB and increase by 1 or 0
        x = x >> 1; //shift right by 1 bit, so the next bit moves into the LSB position
    }
    return (parity_count % 2 == 0); //returns 1 for even and 0 for odd
}

void update_logic_flags(State8080 *state){
    state->SF.cy = state->SF.ac = 0;
    state->SF.zf = (state->A == 0);
    state->SF.s = (0x80 == (state->A & 0x80));
    state->SF.pf = parity(state->A, 8);
}

void update_arithmetic_flags(State8080 *state, uint16_t result){
    state->SF.zf = ((result & 0xff) == 0); //checks whether the result is 0 or not.
    state->SF.s = (0x80 == (result & 0x80)); //checks the MSB of the result to set the sign flag
    state->SF.pf = parity(result & 0xff, 8); //checks parity over the 8-bit result
    state->SF.ac = (result > 0x09); //compares result against 0x09 (9 in decimal)
}

void bcd_arithmetic_flags(State8080 *state, uint16_t result){
    state->SF.cy = ((result & 0x100) != 0); //sets the carry flag to 1 if any carry is generated at the 8th bit(9th-bit position)
    state->SF.zf = ((result & 0xff) == 0);
    state->SF.s = (0x80 == (result & 0x80));
    state->SF.pf = parity(result & 0xff, 8);
    state->SF.ac = (result > 0x90);
}

void unimplemented_instruction(State8080 *state){
    printf("Error: Unimplemented instruction\n");
    state->PC--;
    decode8080(state->memory, state->PC);
    printf("\n");
    exit(1);
}

//opcode functions

//add with carry to accumulator
void ADC(State8080 *state, uint8_t addend){
    uint16_t result = (uint16_t)state->A + (uint16_t)addend + (uint16_t)state->SF.cy; //casting to 16-bit makes carry detection clear.
    bcd_arithmetic_flags(state, result);
    state->A = result & 0xFF;
}

//add to accumulator
void ADD(State8080 *state, uint8_t addend){
    uint16_t result = (uint16_t)state->A + (uint16_t)addend;
    bcd_arithmetic_flags(state, result); 
    state->A = result & 0xFF;
}


//Logical AND with Accumulator
void ANA(State8080 *state, uint8_t var){
    uint16_t result = (uint16_t)state->A & (uint16_t)var;
    bcd_arithmetic_flags(state, result);
    state->SF.cy = 0;
    state->A = result;
}

//jumps to a 16-bit target address while saving the return address on the stack
void CALL(State8080 *state, unsigned char *opcode){
    uint16_t ret = state->PC+2;
    state->memory[state->SP - 1] = (ret >> 8) & 0xff;
    state->memory[state->SP - 2] = ret & 0xff;
    state->SP = state->SP - 2;
    state->PC = (opcode[2] << 8) | opcode[1];
}

//Complement Accumulator content
void CMA(State8080 *state){
    state->A = ~(state->A);
}

//Complement Carry flag
void CMC(State8080 *state){
    state->SF.cy = ~(state->SF.cy);
}

//Compare with Accumulator which subs an 8-bit value from A purely to update the condition flags without modifying A itself.
void CMP(State8080 *state, uint8_t var){
    uint16_t result = state->A - var;
    state->SF.zf = (result == 0);
    state->SF.s = (0x80 == (result & 0x80));
    state->SF.pf = parity(result, 8);
    state->SF.cy = (state->A < var);
}

void DAA(State8080 *state){
    uint8_t fourLSB = ((state->A << 4) >> 4);
    if((fourLSB > 0x09) || (state->SF.ac == 1)){
        uint16_t resultLSB = fourLSB + 0X06;
        state->A = state->A + 0x06;
        bcd_arithmetic_flags(state, resultLSB);
    }

    uint8_t fourMSB = (state->A >> 4);
    if((fourMSB > 0x09) || (state->SF.cy == 1)){
        uint16_t resultMSB = fourMSB + 0x06;
        state->A = state->A + 0x06;
        bcd_arithmetic_flags(state, resultMSB);
    } 
}

//add a register pair value with HL and then store result in HL
void DAD(State8080 *state, uint32_t regPair){
    uint32_t HL = (state->H << 8) | state->L;
    uint32_t result = HL + regPair;
    
    //update the carry flag
    state->SF.cy = ((result & 0xffff0000) > 0);

    //store answer
    state->H = (result & 0xff00) >> 8;
    state->L = (result & 0xff);
}

//decrement
void DCR(State8080 *state, uint8_t *reg){
    uint16_t result = *reg-1;

    //updating flags
    state->SF.zf = (result == 0);
    state->SF.s = (0x80 == (result & 0x80));
    state->SF.pf = parity(result, 8);
    
    *reg = (result & 0xff);
}

//decrement register pair
void DCX(uint8_t *msb_reg, uint8_t *lsb_reg){
    (*lsb_reg)--;

    //underflow
    if(*lsb_reg == 0xff){
        (*msb_reg)--;
    }
}

//increment register
void INR(State8080 *state, uint8_t *reg){
    uint16_t result = *reg+1;
    *reg = (result & 0x00ff);

    update_arithmetic_flags(state, result);
}

//increment register pair
void INX(uint8_t *msb_reg, uint8_t *lsb_reg){
    (*lsb_reg)++;

    //overflow
    if(*lsb_reg == 0){
        (*msb_reg)++;
    }
}

//jump instruction
void JMP(State8080 *state, unsigned char *opcode){
    state->PC = (opcode[2] << 8) | (opcode[1]);
}

//load accumulator with contents from a memory location
void LDA(State8080 *state, unsigned char *opcode){
    uint16_t address = (opcode[2] << 8) | (opcode[1]);
    state->A = state->memory[address];
}

//load accumulator indirect -- loads accumulator with a value at a memory location which is pointed by a register pair
void LDAX(State8080 *state, uint8_t *msb_reg, uint8_t *lsb_reg){
    uint16_t reg_pair = (*msb_reg << 8) | *lsb_reg;
    state->A = state->memory[reg_pair];
}

//(L) = ((byte 3)(byte 2))
//(H) = ((byte 3)(byte 2) + 1)
//The content of the memory location, whose address is specified in byte 2 and byte 3
//of the instruction, is moved to register L.
//The content of the memory location at the succeeding address is moved to register H.
void LHLD(State8080 *state, unsigned char *opcode){
    uint16_t memLocation = (opcode[2] << 8) | opcode[1];

    state->L = state->memory[memLocation];
    state->H = state->memory[memLocation + 1];
}


//Load register pair immediate
void LXI(uint8_t *msb_reg, uint8_t *lsb_reg, unsigned char *opcode){
    *lsb_reg = opcode[1];
    *msb_reg = opcode[2];
}


//bitwise OR between accumulator and a register
void ORA(State8080 *state, uint8_t var){
    uint16_t result = (uint16_t)state->A | (uint16_t)var;
    bcd_arithmetic_flags(state, var);
    state->SF.cy = 0;
    state->SF.ac = 0;
    state->A = result;
}

//pops two bytes(16 bits) off the top of the stack and loads them into a specified 16-bit register pair
void POP(State8080 *state, uint8_t *msb_reg, uint8_t *lsb_reg){
    *lsb_reg = state->memory[state->SP];
    *msb_reg = state->memory[state->SP + 1];
    
    //incrementing the stack pointer by 2
    state->SP += 2;
}

//pops two bytes from the top of the stack to restore the flag register and accumulator
//increments the SP by 2
void POP_PSW(State8080 *state){
    uint8_t PSW = state->memory[state->SP];

    //carry flag (CY) <- ((SP))_0
    state->SF.cy = ((PSW & 0x1) != 0);

    //parity flag (P) <- ((SP))_2
    state->SF.pf = ((PSW & 0x4) != 0);

    //auxiliary flag (AC) <- ((SP))_4
    state->SF.ac = ((PSW & 0x10) != 0);

    //zero flag (Z) <- ((SP))_6
    state->SF.zf = ((PSW & 0x40) != 0);

    //sign flag (S) <- ((SP))_7
    state->SF.s = ((PSW & 0x80) != 0);

    state->A = state->memory[state->SP + 1];
    state->SP += 2;
}

void PUSH(State8080 *state, uint8_t msb_reg, uint8_t lsb_reg){
    state->memory[state->SP - 1] = msb_reg;
    state->memory[state->SP - 2] = lsb_reg;

    state->SP -= 2;
}

void PUSH_PSW(State8080 *state){
    state->memory[state->SP-2] = (state->SF.cy & 0x01) | //0th position
                                 (0x02) |                //1st
                                 (state->SF.cy << 2) |   //2nd
                                 (state->SF.ac << 4) |   //4th
                                 (state->SF.zf << 6) |   //6th
                                 (state->SF.s << 7) |    //7th
                                 (0x00);                 //0 in other positions

    state->memory[state->SP - 1] = state->A;
    state->SP -= 2;
}

//Shift register A 1 bit left
//carry set to pre-shift bit 7
void RAL(State8080 *state){
    uint8_t temp = state->A;
    uint8_t msb = (state->A >> 7);
    state->A = (temp << 1) | (state->SF.cy);
    state->SF.cy = msb;
}

//Shift register A 1 bit right
//carry set to pre-shift bit 0
void RAR(State8080 *state){
    uint8_t temp = state->A;
    uint8_t msb = (state->SF.cy & 0x01) << 7;
    state->A = (temp >> 1) | msb;
    state->SF.cy = (temp << 7) >> 7;
}


//unconditional subroutine return
void RET(State8080 *state){
    state->PC = (state->memory[state->SP + 1]) << 8 | (state->memory[state->SP]);
    state->SP += 2;
}

//Shift register A 1 bit left and set lsb to pre-shift msb
//carry set to pre shift bit 7
void RLC(State8080 *state){
    uint8_t temp = state->A;
    state->A = temp << 1 | temp >> 7;

    state->SF.cy = ((temp >> 7) > 0);
}

//Shift register A 1 bit right and set msb to pre-shift lsb
//Carry set to pre shift bit 0
void RRC(State8080 *state){
    uint8_t temp = state->A;
    state->A = temp >> 1 | temp << 7;

    state->SF.cy = ((state->A >> 7) > 0);
}

//((byte 3)(byte 2 )) = (L)
//((byte 3)(byte 2)+1) = (H)
//The content of register L is moved to the memory location whose address is specified in byte 2 and byte 3
//The content of register H is moved to the succeeding memory location
void SHLD(State8080 *state, unsigned char *opcode){
    uint16_t memLocation = (opcode[2] << 8) | opcode[1];

    state->memory[memLocation] = state->L;
    state->memory[memLocation + 1] = state->H;
}

//copies a value from A into a 16-bit mem addr
void STA(State8080 *state, unsigned char *opcode){
    uint16_t address = (opcode[2] << 8) | opcode[1];
    state->memory[address] = state->A;
}

//subtract with borrow - subtracts the A content with a 8-bit value plus the cy flag
void SBB(State8080 *state, uint8_t subtrahend){
    uint16_t result = (uint16_t)state->A - (uint16_t)subtrahend - (uint16_t)state->SF.cy;
    bcd_arithmetic_flags(state, result);
    state->A = result & 0xff;
}

//subtract - subtracts a 8-bit value from A
void SUB(State8080 *state, uint8_t subtrahend){
    uint16_t result = (uint16_t)state->A - (uint16_t)subtrahend;
    bcd_arithmetic_flags(state, result);
    state->A = result & 0xff;
}

//exhcnage H and L with D and E
void XCHG(State8080 *state){
    uint8_t reg_D = state->D;
    uint8_t reg_E = state->E;

    state->D = state->H;
    state->E = state->L;

    state->H = reg_D;
    state->L = reg_E;
}

//exclusive OR with Accumulator (A)
void XRA(State8080 *state, uint8_t var){
    uint16_t result = (uint16_t)state->A ^ (uint16_t)var;
    bcd_arithmetic_flags(state, result);
    state->SF.cy = 0;
    state->SF.ac = 0;
    state->A = result;
}

//The content of L is exchanged with memory addr specified by the content of SP
//The content of H is exchanged with memory addr + 1 specified by the content of SP
void XTHL(State8080 *state){
    state->L = state->memory[state->SP];
    state->H = state->memory[state->SP + 1];
}

int emulate(State8080 *state, bool printTrace){
    //opcode is a pointer to the current instruction in memory
    unsigned char *opcode = &(state->memory[state->PC]);
    //print out log of CPU operations
    if(printTrace){
        decode8080(state->memory, state->PC);
    }

    state->PC += 1;
    uint16_t address = (state->H << 8) | (state->L);

    switch(*opcode){

        /* 0x00 - 0x0F */
        case 0x00: break; //NOP
        case 0x01: //LXI B,D16
            LXI(&state->B, &state->PC, opcode);
            state->PC +=2;
            break;
        case 0x02:{ //STAX B
            uint16_t BC = (state->B << 8) | (state->C);
            state->memory[BC] = state->A;
        }
            break;
        case 0x03: //INX B
            INX(&state->B, &state->C);
            break;
        case 0x04: //INR B
            INR(state, &state->B);
            break;
        case 0x05: //DCR B
            DCR(state, &state->B);
            break;
        case 0x06: //MVI B,D8
            state->B = opcode[1];
            state->PC += 1;
            break;
        case 0x07: //RLC
            RLC(state);
            break;
        case 0x08: //*NOP
            break;
        case 0x09: //DAD B
            {
                uint32_t BC = (state->B << 8) | (state->PC);
                DAD(state, BC);
            }
            break;
        case 0x0A: //LDAX B
            LDAX(state, &state->B, &state->C);
            break;
        case 0x0B: //DCX B
            DCX(&state->B, &state->C);
            break;
        case 0x0C: //INR B
            INR(state, &state->C);
            break;
        case 0x0D: //DCR B
            DCR(state, &state->C);
            break;
        case 0x0E: //MVI C,D8
            state->C = opcode[1];
            state->PC += 1;
            break;
        case 0x0F: //RRC
            RRC(state);
            break;

        /* 0x10 - 0x1F */
        case 0x10: break; //NOP
        case 0x11: //LXI D,D16
            LXI(&state->D, &state->E, opcode);
            state->PC += 2;
            break;
        case 0x12: //STAX D
        {
            uint16_t DE = (state->D << 8) | (state->E);
            state->memory[DE] = state->A;
        }
        break;
        case 0x13: //INX D
            INX(&state->D, &state->E);
            break;
        case 0x14: //INR D
            INR(state, &state->D);
            break;
        case 0x15: //DCR D
            DCR(state, &state->D);
            break;
        case 0x16: //MVI D,D8
            state->D = opcode[1];
            state->PC += 1;
            break;
        case 0x17: //RAL
            RAL(state);
            break;
        case 0x18: break; //*NOP
        case 0x19: //DAD D
        {
            uint16_t DE = (state->D << 8) | (state->E);
            DAD(state, DE);
        }
            break;
        case 0x1A: //LDAX D
            LDAX(state, &state->D, &state->E);
            break;
        case 0x1B: //DCX D
            DCX(&state->D, &state->E);
            break;
        case 0x1C: //INR E
            INR(state, &state->E);
            break;
        case 0x1D: //DCR E
            DCR(state, &state->E);
            break;
        case 0x1E: //MVI E,D8
            state->E = opcode[1];
            state->PC += 1;
            break;
        case 0x1F: //RAR
            RAR(state);
            break;

        /* 0x20 - 0x2F */
        case 0x20: break; //NOP
        case 0x21: //LXI H,D16
            LXI(&state->H, &state->L, opcode);
            state->PC += 2;
            break;
        case 0x22: //SHLD a16
            SHLD(state, opcode);
            state->PC += 2;
            break;
        case 0x23: //INX H
            INX(&state->H, &state->L);
            break;
        case 0x24: //INR H
            INR(state, &state->H);
            break;
        case 0x25: //DCR H
            DCR(state, &state->H);
            break;
        case 0x26: //MVI H,D8
            state->H = opcode[1];
            state->PC += 1;
            break;
        case 0x27: //DAA
            DAA(state);
            break;
        case 0x28: break; //NOP
        case 0x29: //DAD H
        {
            uint32_t HL = (state->H << 8) | (state->L);
            DAD(state, HL);
        }
        break;
        case 0x2A: //LHLD adr
            LHLD(state, opcode);
            state->PC += 2;
            break;
        case 0x2B: //DCX H
            DCX(&state->H, &state->L);
            break;
        case 0x2C: //INR L
            INR(state, &state->L);
            break;
        case 0x2D: //DCR L
            DCR(state, &state->L);
            break;
        case 0x2E: //MVI L,D8
            state->L = opcode[1];
            state->PC += 1;
            break;
        case 0x2F: //CMA
            CMA(state);
            break;
        
        /* 0x30 - 0x3F */
        case 0x30: break; //NOP
        case 0x31: //LXI SP,D16
            state->SP = (opcode[2] << 8) | opcode[1];
            state->PC += 2;
            break;
        case 0x32: //STA a16
            STA(state, opcode);
            state->PC += 2;
            break;
        case 0x33: //INX SP
            state->SP++;
            break;
        case 0x34: //INR M
            INR(state, &state->memory[address]);
            break;
        case 0x35: //DCR M
            DCR(state, &state->memory[address]);
            break;
        case 0x36: //MVI M,D8
            state->memory[address] = opcode[1];
            state->PC += 1;
            break;
        case 0x37: //STC
            state->SF.cy = 1;
            break;
        case 0x38: break; //NOP
        case 0x39: //DAD SP
        {
            uint32_t SP = state->SP;
            DAD(state, SP);
        }
        break;
        case 0x3A: //LDA addr
            LDA(state, opcode);
            state->PC += 2;
            break;
        case 0x3B: //DCX SP
            state->SP--;
            break;
        case 0x3C: //INR A
            INR(state, &state->A);
            break;
        case 0x3D: //DCR A
            DCR(state, &state->A);
            break;
        case 0x3E: //MVI A,D8
            state->A = opcode[1];
            state->PC += 1;
            break;
        case 0x3F: //CMC
            CMC(state);
            break;

        /* 0x40 - 0x4F */
        case 0x40: //MOV B,B
            state->B = state->B;
            break;
        case 0x41: //MOV B,C
            state->B = state->C;
            break;
        case 0x42: //MOV B,D
            state->B = state->D;
            break;
        case 0x43: //MOV B,E
            state->B = state->E;
            break;
        case 0x44: //MOV B,H
            state->B = state->H;
            break;
        case 0x45: //MOV B,L
            state->B = state->L;
            break;
        case 0x46: //MOV B,M
            state->B = state->memory[address];
            break;
        case 0x47: //MOV B,A
            state->B = state->A;
            break;
        case 0x48: //MOV C,B
            state->C = state->B;
            break;
        case 0x49: //MOV C,C
            state->C = state->C;
            break;
        case 0x4A: //MOV C,D
            state->C = state->D;
            break;
        case 0x4B: //MOV C,E
            state->C = state->E;
            break;
        case 0x4C: //MOV C,H
            state->C = state->H;
            break;
        case 0x4D: //MOV C,L
            state->C = state->L;
            break;
        case 0x4E: //MOV C,M
            state->C = state->memory[address];
            break;
        case 0x4F: //MOV C,A
            state->C = state->A;
            break;

        //0x50..0x5F
        case 0x50: //MOV D,B
            state->D = state->B;
            break;
        case 0x51: //MOV D,C
            state->D = state->C;
            break;
        case 0x52: //MOV D,D
            state->D = state->D;
            break;
        case 0x53: //MOV D,E
            state->D = state->E;
            break;
        case 0x54: //MOV D,H
            state->D = state->H;
            break;
        case 0x55: //MOV D,L
            state->D = state->L;
            break;
        case 0x56: //MOV D,M
            state->D = state->memory[address];
            break;
        case 0x57: //MOV D,A
            state->D = state->A;
            break;
        case 0x58: //MOV E,B
            state->E = state->B;
            break;
        case 0x59: //MOV E,C
            state->E = state->C;
            break;
        case 0x5A: //MOV E,D
            state->E = state->D;
            break;
        case 0x5B: //MOV E,E
            state->E = state->E;
            break;
        case 0x5C: //MOV E,H
            state->E = state->H;
            break;
        case 0x5D: //MOV E,L
            state->E = state->L;
            break;
        case 0x5E: //MOV E,M
            state->E = state->memory[address];
            break;
        case 0x5F: //MOV E,A
            state->E = state->A;
            break;

        //0x60..0x6F
        case 0x60: //MOV H,B
            state->H = state->B;
            break;
        case 0x61: //MOV H,C
            state->H = state->C;
            break;
        case 0x62: //MOV H,D
            state->H = state->D;
            break;
        case 0x63: //MOV H,E
            state->H = state->E;
            break;
        case 0x64: //MOV H,H
            state->H = state->H;
            break;
        case 0x65: //MOV H,L
            state->H = state->L;
            break;
        case 0x66: //MOV H,M
            state->H = state->memory[address];
            break;
        case 0x67: //MOV H,A
            state->H = state->A;
            break;
        case 0x68: //MOV L,B
            state->L = state->B;
            break;
        case 0x69: //MOV L,C
            state->L = state->C;
            break;
        case 0x6A: //MOV L,D
            state->L = state->D;
            break;
        case 0x6B: //MOV L,E
            state->L = state->E;
            break;
        case 0x6C: //MOV L,H
            state->L = state->H;
            break;
        case 0x6D: //MOV L,L
            state->L = state->L;
            break;
        case 0x6E: //MOV L,M
            state->L = state->memory[address];
            break;
        case 0x6F: //MOV L,A
            state->L = state->A; 
            break;
        
        //0x70..0x7F
        case 0x70: //MOV M,B
            state->memory[address] = state->B;
            break;
        case 0x71: //MOV M,C
            state->memory[address] = state->C;
            break;
        case 0x72: //MOV M,D
            state->memory[address] = state->D;
            break;
        case 0x73: //MOV M,E
            state->memory[address] = state->E;
            break;
        case 0x74: //MOV M,H
            state->memory[address] = state->H;
            break;
        case 0x75: //MOV M,L 
            state->memory[address] = state->L;
            break;
        case 0x76: //HLT
            exit(0);
            break;
        case 0x77: //MOV M,A
            state->memory[address] = state->A;
            break;
        case 0x78: //MOV A,B
            state->A = state->B;
            break;
        case 0x79: //MOV A,C
            state->A = state->C;
            break;
        case 0x7A: //MOV A,D
            state->A = state->D;
            break;
        case 0x7B: //MOV A,E
            state->A = state->E;
            break;
        case 0x7C: //MOV A,H
            state->A = state->H;
            break;
        case 0x7D: //MOV A,L
            state->A = state->L;
            break;
        case 0x7E: //MOV A,M
            state->A = state->memory[address];
            break;
        case 0x7F: //MOV A,A
            state->A = state->A;
            break;
        
        //0x80..0x8F
        case 0x80: // ADD B
            ADD(state, state->B);
            break;
        case 0x81: // ADD C
            ADD(state, state->C);
            break;
        case 0x82: // ADD D
            ADD(state, state->D);
            break;
        case 0x83: // ADD E
            ADD(state, state->E);
            break;
        case 0x84: // ADD H
            ADD(state, state->H);
            break;
        case 0x85: // ADD L
            ADD(state, state->L);
            break;
        case 0x86: // ADD M
            ADD(state, state->memory[address]);
            break;
        case 0x87: // ADD A
            ADD(state, state->A);
            break;
        case 0x88: // ADC B
            ADC(state, state->B);
            break;
        case 0x89: // ADC C
            ADC(state, state->C);
            break;
        case 0x8A: // ADC D
            ADC(state, state->D);
            break;
        case 0x8B: // ADC E
            ADC(state, state->E);
            break;
        case 0x8C: // ADC H
            ADC(state, state->H);
            break;
        case 0x8D: // ADC L
            ADC(state, state->L);
            break;
        case 0x8E: // ADC M
            ADC(state, state->memory[address]);
            break;
        case 0x8F: // ADC A
            ADC(state, state->A);
            break;
        //0x90..09F
        case 0x90: //SUB B
            SUB(state, state->B);
            break;
        case 0x91: //SUB C
            SUB(state, state->C);
            break;
        case 0x92: //SUB D
            SUB(state, state->D);
            break;
        case 0x93: //SUB E
            SUB(state, state->E);
            break;
        case 0x94: //SUB H
            SUB(state, state->H);
            break;
        case 0x95: //SUB L
            SUB(state, state->L);
            break;
        case 0x96: //SUB M
            SUB(state, state->memory[address]);
            break;
        case 0x97: //SUB A
            SUB(state, state->A);
            break;
        case 0x98: //SBB B
            SBB(state, state->B);
            break;
        case 0x99: //SBB C
            SBB(state, state->C);
            break;
        case 0x9A: //SBB D
            SBB(state, state->D);
            break;
        case 0x9B: //SBB E
            SBB(state, state->E);
            break;
        case 0x9C: //SBB H
            SBB(state, state->H);
            break;
        case 0x9D: //SBB L
            SBB(state, state->L);
            break;
        case 0x9E: //SBB M
            SBB(state, state->memory[address]);
            break;
        case 0x9F: //SBB A
            SBB(state, state->A);
            break;
        
        //0xA0..0xAF
        case 0xA0: //ANA B
            ANA(state, state->B);
            break;
        case 0xA1: //ANA C
            ANA(state, state->C);
            break;
        case 0xA2: //ANA D
            ANA(state, state->D);
            break;
        case 0xA3: //ANA E
            ANA(state, state->E);
            break;
        case 0xA4: //ANA H
            ANA(state, state->H);
            break;
        case 0xA5: //ANA L
            ANA(state, state->L);
            break;
        case 0xA6: //ANA M
            ANA(state, state->memory[address]);
            break;
        case 0xA7: //ANA A
            ANA(state, state->A);
            break;
        case 0xA8: //XRA B
            XRA(state, state->B);
            break;
        case 0xA9: //XRA C
            XRA(state, state->C);
            break;
        case 0xAA: //XRA D
            XRA(state, state->D);
            break;
        case 0xAB: //XRA E
            XRA(state, state->E);
            break;
        case 0xAC: //XRA H
            XRA(state, state->H);
            break;
        case 0xAD: //XRA L
            XRA(state, state->L);
            break;
        case 0xAE: //XRA M
            XRA(state, state->memory[address]);
            break;
        case 0xAF: //XRA A
            XRA(state, state->A);
            break;
        
        //0xB0..0xBF
        case 0xB0: //ORA B
            ORA(state, state->B);
            break;
        case 0xB1: //ORA C
            ORA(state, state->C);
            break;
        case 0xB2: //ORA D
            ORA(state, state->D);
            break;
        case 0xB3: //ORA E
            ORA(state, state->E);
            break;
        case 0xB4: //ORA H
            ORA(state, state->H);
            break;
        case 0xB5: //ORA L
            ORA(state, state->L);
            break;
        case 0xB6: //ORA M
            ORA(state, state->memory[address]);
            break;
        case 0xB7: //ORA A
            ORA(state, state->A);
            break;
        case 0xB8: //CMP B
            CMP(state, state->B);
            break;
        case 0xB9: //CMP C
            CMP(state, state->C);
            break;
        case 0xBA: //CMP D
            CMP(state, state->D);
            break;
        case 0xBB: //CMP E
            CMP(state, state->E);
            break;
        case 0xBC: //CMP H
            CMP(state, state->H);
            break;
        case 0xBD: //CMP L
            CMP(state, state->L);
            break;
        case 0xBE: //CMP M
            CMP(state, state->memory[address]);
            break;
        case 0xBF: //CMP A
            CMP(state, state->A);
            break;
        
        //0xC0..0xCF
        case 0xC0: //RNZ
            if(state->SF.zf == 0){
                RET(state);
            } break;
        case 0xC1: //POP B
            POP(state, &state->B, &state->C);
            break;
        case 0xC2: //JNZ adr16
            if(state->SF.zf == 0){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xC3: //JMP adr16
            JMP(state, opcode);
            break;
        case 0xC4: //CNZ adr16
            if(state->SF.zf == 0){
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xC5: //PUSH B
            PUSH(state, state->B, state->C);
            break;
        case 0xC6: //ADI D8
            ADD(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xC7: //RST 0
        {
            unsigned char tmp[3];
            tmp[1] = 0;
            tmp[2] = 0;
            CALL(state, tmp);
        }
        break;
        case 0xC8: //RZ
            if(state->SF.zf == 1){
                RET(state);
            } 
            break;
        case 0xC9: //RET
            RET(state);
            break;
        case 0xCA: //JZ a16
            if(state->SF.zf == 1){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xCB: //not a defined instruction; treated as NOP
            break;
        case 0xCC: //CZ a16
            if (state->SF.zf == 1)
            {
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xCD: //CALL a16
            CALL(state, opcode);
            break;
        case 0xCE: //ACI D8
            ADC(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xCF: //RST 1
            {
                unsigned char tmp[3];
                tmp[1] = 8;
                tmp[2] = 0;
                CALL(state, tmp);
            }
            break;
        
        //0xD0..0xDF
        case 0xD0: //RNC
            if(state->SF.cy == 0){
                RET(state);
            }
            break;
        case 0xD1: //POP D
            POP(state, &state->D, &state->E);
            break;
        case 0xD2: //JNC a16
            if(state->SF.cy == 0){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xD3: //OUT D8(later)
            break;
        case 0xD4: //CNC a16
            if(state->SF.cy == 0){
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xD5: //PUSH D
            PUSH(state, state->D, state->E);
            break;
        case 0xD6: //SUI D8
            SUB(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xD7: //RST 2
            {
                unsigned char tmp[3];
                tmp[1] = 16;
                tmp[2] = 0;
                CALL(state, tmp);
            }
            break;
        case 0xD8: //RC
            if(state->SF.cy == 1){
                RET(state);
            }
            break;
        case 0xD9: //duplicate of RET
            break;
        case 0xDA: //JC a16
            if(state->SF.cy == 1){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xDB: //IN D8(later)
            break;
        case 0xDC: //CC a16
            if(state->SF.cy == 1){
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xDD: // -
            break;
        case 0xDE: //SBI D8
            SBB(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xDF: //RST 3
        {
            unsigned char tmp[3];
            tmp[1] = 24;
            tmp[2] = 0;
            CALL(state, tmp);
        }
        break;

        //0xE0..0xEF
        case 0xE0: //RPO
            if(state->SF.pf == 0){
                RET(state);
            }
            break;
        case 0xE1: //POP H
            POP(state, &state->H, &state->L);
            break;
        case 0xE2: //JPO a16
            if(state->SF.pf == 0){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xE3: //XTHL
            XTHL(state);
            break;
        case 0xE4: //CPO a16
            if(state->SF.pf == 0){
                CALL(state,opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xE5: //PUSH H
            PUSH(state, state->H, state->L);
            break;
        case 0xE6: //ANI D8
            ANA(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xE7: //RST 4
            {
                unsigned char tmp[3];
                tmp[1] = 32;
                tmp[2] = 0;
                CALL(state,tmp);
            }
            break;
        case 0xE8: //RPE
            if(state->SF.pf == 1){
                RET(state);
            }
            break;
        case 0xE9: //PCHL
            state->PC = address;
            break;
        case 0xEA: //JPE a16
            if(state->SF.pf == 1){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xEB: //XCHG
            XCHG(state);
            break;
        case 0xEC: //CPE a16
            if(state->SF.pf == 1){
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xED: // -
            break;
        case 0xEE: //XRI D8
            XRA(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xEF: //RST 5
            {
                unsigned char tmp[3];
                tmp[1] = 40;
                tmp[2] = 0;
                CALL(state, tmp);
            }
            break;
        
        //0xF0..0xFF
        case 0xF0: //RP
            if(state->SF.s == 0){
                RET(state);
            }
            break;
        case 0xF1: //POP PSW
            POP_PSW(state);
            break;
        case 0xF2: //JP a16
            if(state->SF.s == 0){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xF3: //DI
            state->interrupt_enable = 0;
            break;
        case 0xF4: //CP a16
            if(state->SF.s == 0){
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xF5: //PUSH PSW
            PUSH_PSW(state);
            break;
        case 0xF6: //ORI D8
            ORA(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xF7: //RST 6
            {
                unsigned char tmp[3];
                tmp[1] = 48;
                tmp[2] = 0;
                CALL(state, tmp);
            }
            break;
        case 0xF8: //RM
            if(state->SF.s == 1){
                RET(state);
            } break;
        case 0xF9: //SPHL
            state->SP = address;
            break;
        case 0xFA: //JM a16
            if(state->SF.s == 1){
                JMP(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xFB: //EI
            state->interrupt_enable = 1;
            break;
        case 0xFC: //CM a16
            if(state->SF.s == 1){
                CALL(state, opcode);
            } else {
                state->PC += 2;
            }
            break;
        case 0xFD: //-
            break;
        case 0xFE: //CPI D8
            CMP(state, opcode[1]);
            state->PC += 1;
            break;
        case 0xFF: //RST 7
            {
                unsigned char tmp[3];
                tmp[1] = 56;
                tmp[2] = 0;
                CALL(state, tmp);
            }
            break;
        
        default:
            unimplemented_instruction(state);
            break;
    }
    return clock_cycles8080[*opcode];
}

//reads raw bytes from codebuffer stating at address pc, prints the memory add and readable 8080 assembly mnemonic
int decode8080(unsigned char *codebuffer, int pc){
    unsigned char *code = &codebuffer[pc];
    int opbytes = 1;
    printf("%04x", pc);
    switch(*code){
        //0x00..0x0F
        case 0x00: prinf("NOP"); break;
        case 0x01:
            printf("LXI B,#$%02x%02x", code[2], code[1]); //little endian that's why first code[2] then code[1] to convert into big endian
            opbytes = 3;
            break;
        case 0x02: printf("STAX B"); break;
        case 0x03: printf("INX B"); break;
        case 0x04: printf("INR B"); break;
        case 0x05: printf("DCR B"); break;
        case 0x06: printf("MVI B, #$%02x", code[1]); opbytes = 2; break;
        case 0x07: printf("RLC"); break;
        case 0x08: printf("NOP"); break;
        case 0x09: printf("DAD B"); break;
        case 0x0A: printf("LDAX B"); break;
        case 0x0B: printf("DCX B"); break;
        case 0x0C: printf("INR C"); break;
        case 0x0D: printf("DCR C"); break;
        case 0x0E: printf("MVI C, #$%02x", code[1]); opbytes = 2; break;
        case 0x0F: printf("RRC"); break;
        
        //0x10..0x1F
        case 0x10: printf("NOP"); break;
        case 0x11: printf("LXI D, #$%02x%02x", code[2], code[1]); opbytes = 3; break;
        case 0x12: printf("STAX D"); break;
        case 0x13: printf("INX D"); break;
        case 0x14: printf("INR D"); break;
        case 0x15: printf("DCR D"); break;
        case 0x16: printf("MVI D, #$%02x", code[1]); opbytes = 2; break;
        case 0x17: printf("RAL"); break;
        case 0x18: printf("NOP"); break;
        case 0x19: printf("DAD H"); break;
        case 0x1A: printf("LDAX D"); break;
        case 0x1B: printf("DCX D"); break;
        case 0x1C: printf("INR E"); break;
        case 0x1D: printf("DCR E"); break;
        case 0x1E: printf("MVI E, #$%02x", code[1]); opbytes = 2; break;
        case 0x1F: printf("RAR"); break;

        //0x20..0x2F
        case 0x20: printf("NOP"); break;
        case 0x21: printf("LXI D, #$%02x%02x", code[2], code[1]); opbytes = 3; break;
        case 0x22: printf("SHLD $%02x%02x", code[2], code[1]); opbytes = 3; break; 
        case 0x23: printf("INX H"); break;
        case 0x24: printf("INR H"); break;
        case 0x25: printf("DCR H"); break;
        case 0x26: printf("MVI H, #$%02x", code[1]); opbytes = 2; break;
        case 0x27: printf("DAA"); break;
        case 0x28: printf("NOP"); break;
        case 0x29: printf("DAD H"); break;
        case 0x2A: printf("LHLD $%02x%02x", code[2], code[1]); opbytes = 3; break;
        case 0x2B: printf("DCX H"); break;
        case 0x2C: printf("INR L"); break;
        case 0x2D: printf("DCR L"); break;
        case 0x2E: printf("MVI L, #$%02x", code[1]); opbytes = 2; break;
        case 0x2F: printf("CMA"); break;

        //0x30..0x3F
        case 0x30: printf("NOP"); break;
        case 0x31: printf("LXI SP, #$%02x%02x", code[2], code[1]); opbytes = 3; break;
        case 0x32: printf("STA $%02x%02x", code[2], code[1]); opbytes = 3; break;
        case 0x33: printf("INX SP"); break;
        case 0x34: printf("INR M"); break;
        case 0x35: printf("DCR M"); break;
        case 0x36: printf("MVI M, #$%02x", code[1]); opbytes = 2; break;
        case 0x37: printf("STC"); break;
        case 0x38: printf("NOP"); break;
        case 0x39: printf("DAD SP"); break;
        case 0x3A: printf("LDA $%02x%02x", code[2], code[1]); opbytes = 3; break;
        case 0x3B: printf("DCX SP"); break;
        case 0x3C: printf("INR A"); break;
        case 0x3D: printf("DCR A"); break;
        case 0x3E: printf("MVI A, #$%02x", code[1]); opbytes = 2; break;
        case 0x3F: printf("CMC"); break;

        //0x40..0x4F
        case 0x40: printf("MOV B,B"); break;
        case 0x41: printf("MOV B,C"); break;
        case 0x42: printf("MOV B,D"); break;
        case 0x43: printf("MOV B,E"); break;
        case 0x44: printf("MOV B,H"); break;
        case 0x45: printf("MOV B,L"); break;
        case 0x46: printf("MOV B,M"); break;
        case 0x47: printf("MOV B,A"); break;
        case 0x48: printf("MOV C,B"); break;
        case 0x49: printf("MOV C,C"); break;
        case 0x4A: printf("MOV C,D"); break;
        case 0x4B: printf("MOV C,E"); break;
        case 0x4C: printf("MOV C,H"); break;
        case 0x4D: printf("MOV C,L"); break;
        case 0x4E: printf("MOV C,M"); break;
        case 0x4F: printf("MOV C,A"); break;

        //0x50..0x5F
        case 0x50: printf("MOV D,B"); break;
		case 0x51: printf("MOV D,C"); break;
		case 0x52: printf("MOV D,D"); break;
		case 0x53: printf("MOV D,E"); break;
		case 0x54: printf("MOV D,H"); break;
		case 0x55: printf("MOV D,L"); break;
		case 0x56: printf("MOV D,M"); break;
		case 0x57: printf("MOV D,A"); break;
		case 0x58: printf("MOV E,B"); break;
		case 0x59: printf("MOV E,C"); break;
		case 0x5A: printf("MOV E,D"); break;
		case 0x5B: printf("MOV E,E"); break;
		case 0x5C: printf("MOV E,H"); break;
		case 0x5D: printf("MOV E,L"); break;
		case 0x5E: printf("MOV E,M"); break;
		case 0x5F: printf("MOV E,A"); break;

        //0x60..0x6F
        case 0x60: printf("MOV H,B"); break;
		case 0x61: printf("MOV H,C"); break;
		case 0x62: printf("MOV H,D"); break;
		case 0x63: printf("MOV H,E"); break;
		case 0x64: printf("MOV H,H"); break;
		case 0x65: printf("MOV H,L"); break;
		case 0x66: printf("MOV H,M"); break;
		case 0x67: printf("MOV H,A"); break;
		case 0x68: printf("MOV L,B"); break;
		case 0x69: printf("MOV L,C"); break;
		case 0x6A: printf("MOV L,D"); break;
		case 0x6B: printf("MOV L,E"); break;
		case 0x6C: printf("MOV L,H"); break;
		case 0x6D: printf("MOV L,L"); break;
		case 0x6E: printf("MOV L,M"); break;
		case 0x6F: printf("MOV L,A"); break;

        //0x70..0x7F
        case 0x70: printf("MOV M,B"); break;
		case 0x71: printf("MOV M,C"); break;
		case 0x72: printf("MOV M,D"); break;
		case 0x73: printf("MOV M,E"); break;
		case 0x74: printf("MOV M,H"); break;
		case 0x75: printf("MOV M,L"); break;
		case 0x76: printf("HLT");     break;
		case 0x77: printf("MOV M,A"); break;
		case 0x78: printf("MOV A,B"); break;
		case 0x79: printf("MOV A,C"); break;
		case 0x7A: printf("MOV A,D"); break;
		case 0x7B: printf("MOV A,E"); break;
		case 0x7C: printf("MOV A,H"); break;
		case 0x7D: printf("MOV A,L"); break;
		case 0x7E: printf("MOV A,M"); break;
		case 0x7F: printf("MOV A,A"); break;

        //0x80..0x8F
        case 0x80: printf("ADD B"); break;
        case 0x81: printf("ADD C"); break;
        case 0x82: printf("ADD D"); break;
        case 0X83: printf("ADD E"); break;
        case 0X84: printf("ADD H"); break;
        case 0X85: printf("ADD L"); break;
        case 0X86: printf("ADD M"); break;
        case 0X87: printf("ADD A"); break;
        case 0X88: printf("ADC B"); break;
        case 0X89: printf("ADC C"); break;
        case 0X8A: printf("ADC D"); break;
        case 0X8B: printf("ADC E"); break;
        case 0X8C: printf("ADC H"); break;
        case 0X8D: printf("ADC L"); break;
        case 0X8E: printf("ADC M"); break;
        case 0X8F: printf("ADC A"); break;

        //0x90..0x9F
        case 0x90: printf("SUB B"); break;
		case 0x91: printf("SUB C"); break;
		case 0x92: printf("SUB D"); break;
		case 0x93: printf("SUB E"); break;
		case 0x94: printf("SUB H"); break;
		case 0x95: printf("SUB L"); break;
		case 0x96: printf("SUB M"); break;
		case 0x97: printf("SUB A"); break;
		case 0x98: printf("SBB B"); break;
		case 0x99: printf("SBB C"); break;
		case 0x9A: printf("SBB D"); break;
		case 0x9B: printf("SBB E"); break;
		case 0x9C: printf("SBB H"); break;
		case 0x9D: printf("SBB L"); break;
		case 0x9E: printf("SBB M"); break;
		case 0x9F: printf("SBB A"); break;

        //0xA0..0xAF
        case 0xA0: printf("ANA B"); break;
		case 0xA1: printf("ANA C"); break;
		case 0xA2: printf("ANA D"); break;
		case 0xA3: printf("ANA E"); break;
		case 0xA4: printf("ANA H"); break;
		case 0xA5: printf("ANA L"); break;
		case 0xA6: printf("ANA M"); break;
		case 0xA7: printf("ANA A"); break;
		case 0xA8: printf("XRA B"); break;
		case 0xA9: printf("XRA C"); break;
		case 0xAA: printf("XRA D"); break;
		case 0xAB: printf("XRA E"); break;
		case 0xAC: printf("XRA H"); break;
		case 0xAD: printf("XRA L"); break;
		case 0xAE: printf("XRA M"); break;
		case 0xAF: printf("XRA A"); break;

        //0xB0..0xBF
        case 0xB0: printf("ORA B"); break;
		case 0xB1: printf("ORA C"); break;
		case 0xB2: printf("ORA D"); break;
		case 0xB3: printf("ORA E"); break;
		case 0xB4: printf("ORA H"); break;
		case 0xB5: printf("ORA L"); break;
		case 0xB6: printf("ORA M"); break;
		case 0xB7: printf("ORA A"); break;
		case 0xB8: printf("CMP B"); break;
		case 0xB9: printf("CMP C"); break;
		case 0xBA: printf("CMP D"); break;
		case 0xBB: printf("CMP E"); break;
		case 0xBC: printf("CMP H"); break;
		case 0xBD: printf("CMP L"); break;
		case 0xBE: printf("CMP M"); break;
		case 0xBF: printf("CMP A"); break;

        //0XC0..0XCF
        case 0xC0: printf("RNZ"); break;
		case 0xC1: printf("POP B"); break;
		case 0xC2: printf("JNZ $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xC3: printf("JMP $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xC4: printf("CNZ $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xC5: printf("PUSH B"); break;
		case 0xC6: printf("ADI #$%02x",code[1]); opbytes = 2; break;
		case 0xC7: printf("RST 0"); break;
		case 0xC8: printf("RZ"); break;
		case 0xC9: printf("RET"); break;
		case 0xCA: printf("JZ $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xCB: printf("JMP $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xCC: printf("CZ $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xCD: printf("CALL $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xCE: printf("ACI #$%02x",code[1]); opbytes = 2; break;
		case 0xCF: printf("RST 1"); break;

        //0xD0..0xDF
        case 0xD0: printf("RNC"); break;
		case 0xD1: printf("POP D"); break;
		case 0xD2: printf("JNC $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xD3: printf("OUT #$%02x",code[1]); opbytes = 2; break;
		case 0xD4: printf("CNC $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xD5: printf("PUSH D"); break;
		case 0xD6: printf("SUI #$%02x",code[1]); opbytes = 2; break;
		case 0xD7: printf("RST 2"); break;
		case 0xD8: printf("RC"); break;
		case 0xD9: printf("RET"); break;
		case 0xDA: printf("JC $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xDB: printf("IN #$%02x",code[1]); opbytes = 2; break;
		case 0xDC: printf("CC $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xDD: printf("CALL $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xDE: printf("SBI #$%02x",code[1]); opbytes = 2; break;
		case 0xDF: printf("RST 3"); break;

        //0XE0..0XEF
        case 0xE0: printf("RPO"); break;
		case 0xE1: printf("POP H"); break;
		case 0xE2: printf("JPO $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xE3: printf("XTHL"); break;
		case 0xE4: printf("CPO $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xE5: printf("PUSH H"); break;
		case 0xE6: printf("ANI #$%02x",code[1]); opbytes = 2; break;
		case 0xE7: printf("RST 4"); break;
		case 0xE8: printf("RPE"); break;
		case 0xE9: printf("PCHL"); break;
		case 0xEA: printf("JPE $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xEB: printf("XCHG"); break;
		case 0xEC: printf("CPE $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xED: printf("CALL $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xEE: printf("XRI #$%02x",code[1]); opbytes = 2; break;
		case 0xEF: printf("RST 5"); break;

        //0XF0..0XFF
        case 0xF0: printf("RP");  break;
		case 0xF1: printf("POP PSW"); break;
		case 0xF2: printf("JP $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xF3: printf("DI"); break;
		case 0xF4: printf("CP $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xF5: printf("PUSH PSW"); break;
		case 0xF6: printf("ORI #$%02x",code[1]); opbytes = 2; break;
		case 0xF7: printf("RST 6"); break;
		case 0xF8: printf("RM"); break;
		case 0xF9: printf("SPHL"); break;
		case 0xFA: printf("JM $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xFB: printf("EI"); break;
		case 0xFC: printf("CM $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xFD: printf("CALL $%02x%02x",code[2],code[1]); opbytes = 3; break;
		case 0xFE: printf("CPI #$%02x",code[1]); opbytes = 2; break;
		case 0xFF: printf("RST 7"); break;
    }
}

void genInterrupt(State8080 *state, int interrupt_num){
    //PUSH PC
    PUSH(state, ((state->PC & 0xFF00) >> 8), (state->PC &0xFF));

    //Set PC to low memory vector
    //RST interrupt_num
    state->PC = 8 * interrupt_num;
    state->interrupt_enable = 0;
}

void read_file_into_memory(State8080 *state, char *filename, uint32_t offset){
    FILE *f = fopen(filename, "rb");

    if(f == NULL){
        printf("error opening files: %s\n", filename);
        exit(1);
    }

    fseek(f, 0L, SEEK_END);
    int fsize = ftell(f);
    fseek(f, 0L, SEEK_SET);

    //fread reads data from the given stream into the array pointed to, by ptr(buffer)
    uint8_t *buffer = &state->memory[offset];
    fread(buffer, fsize, 1,f);
    fclose(f);
}

State8080 *init8080(void){
    State8080 *state = calloc(1, sizeof(State8080));
    state->memory = malloc(0x10000); //allocating 16K
    return state;
}