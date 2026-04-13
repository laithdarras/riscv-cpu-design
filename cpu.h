#ifndef CPU_H
#define CPU_H

extern int pc;
extern int next_pc;
extern int branch_target;
extern int alu_zero;
extern int total_clock_cycles;
extern int rf[32];

void Fetch();
void Decode(unsigned int inst);
void Execute();
void Mem();
void WriteBack();

#endif