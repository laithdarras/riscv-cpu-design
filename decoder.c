#include <stdio.h>
#include <stdint.h>
#include <string.h>

unsigned int fetch(FILE* file);
void decode(unsigned int inst);
void decode_R(unsigned int inst);
void decode_I(unsigned int inst);
void decode_S(unsigned int inst);
void decode_SB(unsigned int inst);
void decode_UJ(unsigned int inst);
void controlUnit(unsigned int opcode);
void Execute(int alu_ctrl, int alu_src, int rd, int rs1, int rs2, int imm, int memrd, int memwr, int opcode);
void Mem(int alu_result, int rd, int rs2, int memrd, int memwr);
void Writeback(int rd, int value);
const char* regName(int reg);

const uint32_t opcode_mask = 0b00000000000000000000000001111111;
const uint32_t rd_mask =     0b0000000000000000000011111;
const uint32_t funct3_mask = 0b00000000000000000111;
const uint32_t rs1_mask =    0b00000000000011111;
const uint32_t rs2_mask =    0b000000011111;
const uint32_t funct7_mask = 0b11111110000000000000000000000000;
const uint32_t imm11_0_mask =0b11111111111100000000000000000000;
const uint32_t imm_uj_mask = 0b11111111111111111111000000000000;

uint32_t pc = 0;
uint32_t next_pc = 0;
uint32_t branch_target = 0;
uint32_t alu_zero = 0;
uint32_t total_clock_cycles = 0;
uint32_t rf[32] = { 0 };
uint32_t d_mem[32] = { 0 };
char currentFile[100];
int numInst = 0;

uint8_t sigRegWrite = 0;
uint8_t sigBranch = 0;
uint8_t sigMemWrite = 0;
uint8_t sigMemToReg = 0;
uint8_t sigMemRead = 0;
uint8_t sigALUCtrl = 0;
uint8_t sigALUSrc = 0;
uint8_t sigJump = 0;

typedef struct id_ex {
uint32_t pc;
uint32_t reg1;
uint32_t reg2;
uint32_t rd;
uint32_t rs1;
uint32_t rs2;
uint32_t imm;

uint8_t sigRegWrite;
uint8_t sigBranch;
uint8_t sigMemWrite;
uint8_t sigMemToReg;
uint8_t sigMemRead;
uint8_t sigALUCtrl;
uint8_t sigALUSrc;
uint8_t sigJump;
} id_ex;

typedef struct if_id {
	uint32_t inst;
	uint32_t pc;
} if_id;

typedef struct ex_mem {
	uint32_t alu_result;
	uint32_t write_data;
	uint32_t rd;

	uint8_t sigRegWrite;
	uint8_t sigBranch;
	uint8_t sigMemWrite;
	uint8_t sigMemToReg;
	uint8_t sigMemRead;
	uint8_t sigJump;
} ex_mem;

typedef struct mem_wb {
	uint32_t mem_data;
	uint32_t alu_result;
	uint32_t rd;

	uint8_t sigRegWrite;
	uint8_t sigMemToReg;
} mem_wb;

unsigned int fetch(FILE* file) {
	char line[35];// extra char to adapt to EOL markers for Windows (so done with windows lol)
	uint32_t inst = 0;
	size_t len = sizeof(line);

	// hard check for last inst to prevent double fetch
	if ((uint32_t)(pc / 4) >= (uint32_t)numInst) {
    	return 0xFFFFFFFF;
	}
	
	if(branch_target != 0) {
		//printf("target1: %d\n", branch_target);
		pc = branch_target;
	} else {
		//printf("target2: %d\n", next_pc);
		pc = next_pc;
	}

	fseek(file, 0, SEEK_SET);
	int curLine = 0;
	while (fgets(line, len, file) != NULL) {
		//printf("curLine: %d,pc: %d\n", curLine, pc);
		if (curLine == pc/4) {
			break;
		}
		curLine++;
	}
	line[strcspn(line, "\r\n")] = 0; 	// strip \r\n line endings

	printf("%s\n", line);
	printf("\n");

	for (int i = 0; i < 32; i++) {
		// Shift inst left to make room
		inst = inst << 1;

		// Check the character and update inst
		if (line[i] == '1') {
			inst = inst | 1;
		}
	}

	next_pc = pc + 4;
	pc += 4;//yes, they're the saem
	branch_target = 0;
	return inst;
}

void decode_S(unsigned int inst) {

	// Shift right and mask to extract individual register and function fields
	unsigned int rs2 = (inst >> 20) & 0x1f;
	unsigned int rs1 = (inst >> 15) & 0x1f;
	unsigned int funct3 = (inst >> 12) & 0x7;

	// Extract the non-adjacent immediate fields (bits 31-25 and 11-7) to then combine them
    unsigned int imm11_5 = (inst >> 25) & 0x7f;
	unsigned int imm4_0 = (inst >> 7) & 0x1f; 	

	// Shift the upper immediate bits and OR them with the lower bits to combine into a single 12-bit value as the full offset
	unsigned int final_imm = imm11_5 << 5 | imm4_0;

    // To avoid negative number issues, shift bit 11 to the position of bit 31 so that the right shift automatically fills the upper bits with the sign bit (MSB)
	int32_t signed_imm = (int)final_imm;
	signed_imm = signed_imm << (32 - 12);
	signed_imm = signed_imm >> (32 - 12);
	// Output
	printf("Instruction Type: S\n");
	switch(funct3) {
		case 0x0: 
			printf("Operation: sb\n");
			break;

		case 0x1: 
			printf("Operation: sh\n");
			break;
		
		case 0x2:
			printf("Operation: sw\n");
			Execute(sigALUCtrl, sigALUSrc, 0, rf[rs1], rf[rs2], signed_imm, sigMemRead, sigMemWrite, 0);
			//Execute(2, 1, 0, rf[rs1], rf[rs2], signed_imm, 0, 1);
			break;
	}

	printf("Rs1: x%u\n", rs1);
	printf("Rs2: x%u\n", rs2);
	printf("Immediate: %d (or 0x%03x)\n", signed_imm, (signed_imm & 0xfff));
}

void decode_SB(unsigned int inst) {

	// Same logic
	unsigned int rs2 = (inst >> 20) & 0x1f;  // (24-20)
	unsigned int rs1 = (inst >> 15) & 0x1f; // (19-15)
	unsigned int funct3 = (inst >> 12) & 0x7;	// (14-12)


	// Extract the four separate immediate pieces from the instruction
    // SB-Type offsets are split across bits 31, 7, 30:25, and 11:8
	unsigned int imm12 = (inst >> 31) & 0x1; 	
	unsigned int imm11 = (inst >> 7) & 0x1; 	
	unsigned int imm10_5 = (inst >> 25) & 0x3f; 	
	unsigned int imm4_1 = (inst >> 8) & 0xf; 		

	// Combine  the bits into their final positions by shifting each one to where it belongs in the 13-bit immediate field
	// For SB instructions, bit 0 is always 0 because SB instructions must point to an even address.
	unsigned int final_imm = (imm12 << 12) | ( imm11 << 11) | (imm10_5 << 5) | (imm4_1 << 1) | 0;

	// Propagate the sign bit (bit 12) to all 32 bits by shifting left 19 bits to put the sign bit at MSB, then shift right to fill the empty space with the sign
	int32_t signed_imm = (int)final_imm;
	signed_imm = signed_imm << (32 - 13);
	signed_imm = signed_imm >> (32 - 13);

	// Output
	printf("Instruction Type: SB\n");
	switch(funct3) {
		case 0x0: 
			printf("Operation: beq\n");
			//Execute(6, 0, 0, rf[rs1], rf[rs2], signed_imm, 0, 0);
			Execute(sigALUCtrl, sigALUSrc, 0, rf[rs1], rf[rs2], signed_imm, sigMemRead, sigMemWrite, 0);
			break;

		case 0x1: 
			printf("Operation: bne\n");
			break;
		
		case 0x4:
			printf("Operation: blt\n");
			break;

		case 0x5:
			printf("Operation: bge\n");
			break;
	}

	printf("Rs1: x%u\n", rs1);
	printf("Rs2: x%u\n", rs2);
	printf("Immediate: %d\n", signed_imm);
}

void decode_R(unsigned int inst) {
	const char* instName;
	uint16_t rd = (inst >> 7) & rd_mask;
	uint16_t funct3 = (inst >> 12) & funct3_mask;
	uint16_t rs1 = (inst >> 15) & rs1_mask;
	uint16_t rs2 = (inst >> 20) & rs2_mask;
	uint16_t funct7 = inst >> 25;
	switch(funct3) {
		case 0:
			if(funct7 == 0x20) { instName = "sub"; 
				//Execute(6, 0, rd, rf[rs1], rf[rs2], 0, 0, 0);
				Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], rf[rs2], 0, sigMemRead, sigMemWrite, 0);
			}
			else { instName = "add"; 
				//Execute(2, 0, rd, rf[rs1], rf[rs2], 0, 0, 0);
				Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], rf[rs2], 0, sigMemRead, sigMemWrite, 0);
			}
			break;
		case 1:
			instName = "sll";
			break;
		case 2:
			instName = "slt";
			break;
		case 3:
			instName = "sltu";
			break;
		case 4:
			instName = "xor";
			break;
		case 5:
			if(funct7 == 0x20) { instName = "sra"; }
			else { instName = "srl"; }
			break;
		case 6:
			instName = "or";
			//Execute(1, 0, rd, rf[rs1], rf[rs2], 0, 0, 0);
			Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], rf[rs2], 0, sigMemRead, sigMemWrite, 0);
			break;
		case 7:
			instName = "and";
			//Execute(0, 0, rd, rf[rs1], rf[rs2], 0, 0, 0);
			Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], rf[rs2], 0, sigMemRead, sigMemWrite, 0);
			break;
	}
	printf("Instruction Type: R\n");
	printf("Operation: %s\n", instName);
	printf("Rs1: x%d\n", rs1);
	printf("Rs2: x%d\n", rs2);
	printf("Rd: x%d\n", rd);
	printf("Funct3: %d\n", funct3);
	printf("Funct7: %d\n", funct7);
}

void decode_I(unsigned int inst) {
	unsigned int opcode = inst & 0x7f;
	const char* instName;
	uint16_t rd = (inst >> 7) & rd_mask;
	uint16_t funct3 = (inst >> 12) & funct3_mask;
	uint16_t rs1 = (inst >> 15) & rs1_mask;
	uint16_t funct7 = inst >> 25;
	uint16_t imm11_0 = inst >> 20;

	int32_t signed_imm = (int)imm11_0;
	signed_imm = signed_imm << (32 - 13);
	signed_imm = signed_imm >> (32 - 13);
	switch(opcode) {
		case 0x03:
			switch(funct3){
				case 0:
					instName = "lb";
					break;
				case 1:
					instName = "lh";
					break;
				case 2:
					instName = "lw";
					//Execute(2, 1, rd, rf[rs1], 0, signed_imm, 1, 0);
					Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], 0, signed_imm, sigMemRead, sigMemWrite, 0);
					break;
			}
			break;
		case 0x13:
			switch(funct3) {
				case 0:
					if(funct7 == 0x20) { instName = "subi";
						//Execute(6, 1, rd, rf[rs1], 0, signed_imm, 0, 0);
						Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], 0, signed_imm, sigMemRead, sigMemWrite, 0);
					}
					else { instName = "addi";
						//Execute(2, 1, rd, rf[rs1], 0, signed_imm, 0, 0);
						Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], 0, signed_imm, sigMemRead, sigMemWrite, 0);
					}
					break;
				case 1:
					instName = "slli";
					break;
				case 2:
					instName = "slti";
					break;
				case 3:
					instName = "sltiu";
					break;
				case 4:
					instName = "xori";
					break;
				case 5:
					if(funct7 == 0x20) { instName = "srai"; }
					else { instName = "srli"; }
					break;
				case 6:
					instName = "ori";
					//Execute(1, 1, rd, rf[rs1], 0, signed_imm, 0, 0);
					Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], 0, signed_imm, sigMemRead, sigMemWrite, 0);
					break;
				case 7:
					instName = "andi";
					//Execute(0, 1, rd, rf[rs1], 0, signed_imm, 0, 0);
					Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], 0, signed_imm, sigMemRead, sigMemWrite, 0);
					break;
			}
			break;
		case 0x67:
			instName = "jalr";
			//printf("dbg JALR: rd=%d, rs1=0x%x, pc=0x%x, next_pc=0x%x, imm=0x%x\n", rd, rf[rs1], pc, next_pc, signed_imm);
			Execute(sigALUCtrl, sigALUSrc, rd, rf[rs1], 0, signed_imm, sigMemRead, sigMemWrite, 0x67);
			break;
	}
	printf("Instruction Type: I\n");
	printf("Operation: %s\n", instName);
	printf("Rs1: x%d\n", rs1);
	printf("Rd: x%d\n", rd);
	printf("Immediate: %d (or 0x%X)\n", imm11_0, imm11_0);
}

void decode_UJ(unsigned int inst) {
	uint32_t imm = 0;
	// uint32_t imm_uj = inst >> 12;
	uint16_t rd = (inst >> 7) & rd_mask;

	// get the four non-adjacent immediate fields for UJ format: imm[20|10:1|11|19:12]
	uint32_t imm20 = (inst >> 31) & 0x1; 		// bit 31: imm[20]
	uint32_t imm10_1 = (inst >> 21) & 0x3ff;		// bits 30:21 imm[10:1]
	uint32_t imm11 = (inst >> 20) & 0x1;			// bit 20: imm[11]
	uint32_t imm19_12 = (inst >> 12) & 0xff;		// bit 19:12 imm[19:12]

	// reassemble into final immediate value (imm[0] is always 0)
	imm = (imm20 << 20) | (imm19_12 << 12) | (imm11 << 11) | imm10_1;
	//lol
	imm = imm << 1;
	
	//printf("dbg JAL: rd=%d, pc=0x%x, next_pc=0x%x, imm=0x%x\n", rd, pc, next_pc, imm);
	Execute(sigALUCtrl, sigALUSrc, rd, pc, 0, imm, sigMemRead, sigMemWrite, 0x6f);
	printf("Instruction Type: UJ\n");
	printf("Operation: jal\n");
	printf("Rd: x%d\n", rd);
	printf("Immediate: %d (or 0x%X)\n", imm, imm);
	//printf("Immediate: %b (or 0x%X)\n", imm, imm);
}

void decode(uint32_t inst) {
	uint32_t opcode = inst & 0x7f;
	
	controlUnit(inst);
	if (opcode == 0x33) {
		decode_R(inst);
	}
	else if (opcode == 0x13 || opcode == 0x03 || opcode == 0x67) {
		decode_I(inst);
	}
	else if (opcode == 0x23) {
		decode_S(inst);
	}
	else if(opcode == 0x63) {
		decode_SB(inst);
	}
	else if (opcode == 0x6f) {
		decode_UJ(inst);
	}
	return;
}

void controlUnit(uint32_t inst) {
	uint8_t opcode = inst & 0x7f;
	uint8_t funct3 = (inst >> 12) & 0x7;
	uint8_t funct7 = inst >> 25;
	sigRegWrite = 0;
	sigBranch = 0;
	sigJump = 0;
	sigMemWrite = 0;
	sigMemToReg = 0;
	sigMemRead = 0;
	sigALUCtrl = 0;
	sigALUSrc = 0;

	switch(opcode) {
	case 0x33:
		//decode_R(inst);
		sigRegWrite = 1;
		switch(funct3){
			case 0:
				if (funct7 == 0x20) {
					sigALUCtrl = 6;
				} else {
					sigALUCtrl = 2;
				}
				break;
			case 6:
				sigALUCtrl = 1;
				break;
			case 7:
				sigALUCtrl = 0;
				break;
		}
		break;
	case 0x13:
		//decode_I(inst);
		sigRegWrite = 1;
		sigALUSrc = 1;
		switch(funct3){
			case 0:
				if (funct7 == 0x20) {
					sigALUCtrl = 6;
				} else {
					sigALUCtrl = 2;
				}
				break;
			case 6:
				sigALUCtrl = 1;
				break;
			case 7:
				sigALUCtrl = 0;
				break;
		}
		break;
	case 0x03:
		//decode_I(inst);
		sigALUCtrl = 2;//addition
		sigRegWrite = 1;
		sigMemRead = 1;
		sigMemToReg = 1;
		sigALUSrc = 1;
		break;
	case 0x67:
		//this is jalr
		sigRegWrite = 1;
		sigALUCtrl = 2; //addition
		sigALUSrc = 1;
		sigJump = 1;
		break;
	case 0x23:
		//decode_S(inst);
		sigMemWrite = 1;
		sigALUSrc = 1;
		sigALUCtrl = 2;
		break;
	case 0x63:
		//decode_SB(inst);
		sigBranch = 1;
		sigALUCtrl = 6;
		break;
	case 0x6f:
		//decode_UJ(inst);
		sigRegWrite = 1;
		sigALUCtrl = 2; //addition
		sigJump = 1;
		break;
	}
	return;
}
// Execute(sigALUCtrl, sigALUSrc, rf[rd], rf[rs1], rf[rs2], imm, sigMemRead, sigMemWrite)
void Execute(int alu_ctrl, int alu_src, int rd, int rs1, int rs2, int imm, int memrd, int memwr, int opcode) {
	
	// mux logic to determine if second operand should be a 2nd reg or an imm
	int second_operand;
	if (alu_src == 0) {
		second_operand = rs2;
	} else {
		second_operand = imm;
	}


	// alu computation of two operands based on the alu_ctrl signal
	int alu_result;
	switch(alu_ctrl) {
		case 0x0:	// ctrl code AND
			alu_result = rs1 & second_operand;
			break;

		case 0x1:	// ctrl code OR
			alu_result = rs1 | second_operand;
			break;

		case 0x2:	// ctrl code add for lw/sw
			alu_result = rs1 + second_operand;
			break;

		case 0x6:	// ctrl code subtract for beq
			alu_result = rs1 - second_operand;
			break;
	}

	// alu_zero update
	if (alu_result == 0) {
		alu_zero = 1;
	} else {
		alu_zero = 0;
	}

	if (sigBranch == 1 && alu_result == 0) {
		//printf("branch imm: %d\n", imm);
		branch_target = (imm << 1) + next_pc;	// branch target calculation
	} else if (sigJump == 1 && sigALUSrc == 1) {
		branch_target = alu_result;
	} else if (sigJump == 1) {
		branch_target = imm + (pc - 4);//minus cause pc has already been
	}


	if (memrd || memwr) {
		Mem(alu_result, rd, rs2, memrd, memwr);	// lw/sw calls Mem stage
	} else if (sigJump == 1) {
		int returnAddress = pc; 		// save original pc before updating
		pc = branch_target;
		Writeback(rd, returnAddress); 		// write original pc to rd
	}
	else {
		Writeback(rd, alu_result);	// R-type and others call Writeback stage
	}

}

void Mem(int alu_result, int rd, int rs2, int memrd, int memwr) {
    // sw
    if (memwr) {
        d_mem[alu_result / 4] = rs2;
		total_clock_cycles++;
		printf("total_clock_cycles %d :\n", total_clock_cycles);
		printf("memory 0x%x is modified to 0x%x\n", alu_result, rs2);
		printf("pc is modified to 0x%x\n", pc);
    }

    // lw
    if (memrd) {
        Writeback(rd, d_mem[alu_result / 4]);
    }
}

// Writeback stage
void Writeback(int rd, int value) {
	rf[rd] = value;
	total_clock_cycles++;

	printf("total_clock_cycles %d :\n", total_clock_cycles);

	// if pt1 file use reg numbers, if p2 file use reg names
	if (strcmp(currentFile, "sample_part2.txt") == 0) {
		printf("%s is modifed to 0x%x\n", regName(rd), value);
	}
	else {
		printf("x%d is modified to 0x%x\n", rd, value);
	}
	printf("pc is modified to 0x%x\n", pc);
}

// helper function to map register numbers to respective register names
const char* regName(int reg) {
	switch(reg) {
		case 0:
			return "zero";
			break;
		case 1:
			return "ra";
			break;
		case 2:
			return "sp";
			break;
		case 3:
			return "gp";
			break;
		case 4:
			return "tp";
			break;
		case 8:
			return "s0";
			break;
		case 9:
			return "s1";
			break;			
	}

	// ranges
	static char name[4];		// max reg size is 3 chars +1 for null terminator
	if (reg >= 5 && reg <= 7) {
		sprintf(name, "t%d", reg - 5);		// -5 to get offset
		return name;
	}

	if (reg >= 10 && reg <= 17) {
		sprintf(name, "a%d", reg - 10);		// -10 to get offset
		return name;
	}

	if (reg >= 18 && reg <= 27) {
		sprintf(name, "s%d", reg - 16);		// -16 to get offset
		return name;
	}

	if (reg >= 28 && reg <= 31) {
		sprintf(name, "t%d", reg - 25);		// -25 to get offset
		return name;
	}

	return "unknown register name";
}

int main() {

	//open instructions
	unsigned int inst;
	char filename[100];

	printf("\nEnter the program file name to run: ");
	scanf("%s", filename);
	strcpy(currentFile, filename);		// copy the file to the global for WB check
	FILE* file = fopen(filename, "r");

	char cbuf[35];

	while (fgets(cbuf, sizeof(cbuf), file) != NULL) {
		numInst++;
	}

	rewind(file);


	// initializations depending on which file is being run
	if (strcmp(filename, "sample_part2.txt") == 0) {
		rf[8] = 0x20;
		rf[10] = 0x5;
		rf[11] = 0x2;
		rf[12] = 0xa;
		rf[13] = 0xf;
	} 
	else {
		// part 1 values
		rf[1] = 0x20;
		rf[2] = 0x5;
		rf[10] = 0x70;
		rf[11] = 0x4;
		d_mem[28] = 0x5;	// 0x70 = 112 / 4 = 28
		d_mem[29] = 0x10; // 0x74 = 116 / 4 = 29
	}

	// continue fetching instructions until eof
	while (1) {
		inst = fetch(file);
		if (inst == 0xFFFFFFFF) {	// hard check for eof
			break;
		}

		decode(inst);
	}

	printf("\nprogram terminated:\ntotal execution time is %d cycles\n", total_clock_cycles);

	fclose(file);
	return 0;
}
