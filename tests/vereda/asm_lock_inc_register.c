// RUN: --unwind 3
// RUN: -m32 --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: invalid or unsupported inline asm LOCK prefix at .*
int main(void){unsigned word=4;__asm__ volatile("lock incl %0":"+r"(word)::"cc");}
