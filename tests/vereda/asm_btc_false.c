// change_bit flips the bit, so changing it twice gives the word back, but
// once does not.
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);

#define LOCK_PREFIX ".section .smp_locks,\"a\"\n.balign 4\n.long 671f - .\n.previous\n671:\n\tlock; "

static void change_bit(int nr, volatile unsigned long *addr) {
  __asm__ __volatile__(LOCK_PREFIX "btc %1,%0" : "+m"(*(volatile long *)addr) : "Ir"(nr));
}

int main(void) {
  unsigned long w = __VERIFIER_nondet_ulong(), w0 = w;
  int nr = __VERIFIER_nondet_int() & 63;
  change_bit(nr, &w);
  change_bit(nr, &w);
  __VERIFIER_assert(w == w0);
  change_bit(nr, &w);
  __VERIFIER_assert(w == w0);
  return 0;
}
