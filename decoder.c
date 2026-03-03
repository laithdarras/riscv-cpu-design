#include <stdio.h>
#include <stdint.h>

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

int main() {

	char buffer[33];
	unsigned int inst = 0;
	unsigned int opcode;

	printf("Enter an instruction: ");
	scanf("%32s", buffer);
	// scanf("%b", &inst);

	for (int i = 0; i < 32; i++) {
        // Shift inst left to make room
        inst = inst << 1;

        // Check the character and update inst
        if (buffer[i] == '1') {
			inst = inst | 1;
        }
    }
	
	opcode = inst & 0x7f;
	

	if (opcode == 0x23) {
		decode_S(inst);
	}
	else if(opcode == 0x63) {
		decode_SB(inst);
	}

	return 0;
}