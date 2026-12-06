// Unproved protocol commands and invalid or different asm forms stay refused.
// RUN: -m64 -DCASE=0
// RUN: -m64 -DCASE=1
// RUN: -m64 -DCASE=2
// RUN: -m64 -DCASE=3
// RUN: -m64 -DCASE=4
// RUN: -m64 -DCASE=5
// RUN: -m64 -DCASE=6
// RUN: -m64 -DCASE=7
// RUN: -m64 -DCASE=8
// RUN: -m64 -DCASE=9
// RUN: -m64 -DCASE=10
// RUN: -m32 -DCASE=11
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: (inline asm that may write memory|invalid or unsupported inline asm LOCK prefix)
extern unsigned long __VERIFIER_nondet_ulong(void);
#ifndef CASE
#define CASE 0
#endif
int main(void) {
  unsigned long a, c, d, b;
  unsigned long command = CASE == 0 ? 0 : CASE == 1 ? 2 : CASE == 2 ? 3 :
                           CASE == 3 ? 5 : CASE == 4 ? __VERIFIER_nondet_ulong() : 1;
#if CASE == 7
#define CODE "lock; inl (%%dx)"
#elif CASE == 8
#define CODE "rep; inl (%%dx)"
#elif CASE == 9
#define CODE "inq (%%dx)"
#elif CASE == 10
#define CODE "inl (%%dx); nop"
#else
#define CODE "inl (%%dx)"
#endif
  __asm__ volatile(CODE : "=a"(a), "=c"(c), "=d"(d), "=b"(b)
                   : "0"(CASE == 5 ? 0x564d5868UL : 0x456c6d6fUL),
                     "1"(command), "2"(CASE == 6 ? 0x5658UL : 0x5670UL), "3"(8UL)
                   : "memory");
  return 0;
}
