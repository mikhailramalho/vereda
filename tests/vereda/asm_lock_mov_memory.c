// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: invalid or unsupported inline asm LOCK prefix at .*
// EXPECT: inline asm LOCK prefix at file .*asm_lock_mov_memory.c line [0-9]+ column [0-9]+ function main
static unsigned char byte;static volatile unsigned char input=0x34;
int main(void){__asm__ volatile("lock movb %1,%0":"+m"(byte):"q"(input):"memory");}
