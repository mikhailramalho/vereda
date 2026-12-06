// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: invalid or unsupported inline asm LOCK prefix at .*
static unsigned word=4;static unsigned char flag;
int main(void){__asm__ volatile("incl %0; lock sete %1":"+m"(word),"=m"(flag)::"memory","cc");}
