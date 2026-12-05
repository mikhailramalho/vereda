// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: invalid or unsupported inline asm LOCK prefix at .*
int main(void) { __asm__ volatile("lock; mfence" ::: "memory"); }
