// RUN: -m32 --property unreach-call --unwind 1
// RUN: -m64 --property unreach-call --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An arbitrary integer constrained to a function address must dispatch to it.
typedef __UINTPTR_TYPE__ addr_t;
typedef int (*callback)(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
static int a(void) { return 1; }
static int b(void) { return 2; }
static int c(void) { return 3; }
callback callbacks[] = {a, b, c};
int main(void) {
  addr_t n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n == (addr_t)a || n == (addr_t)b || n == (addr_t)c);
  callback fn = (callback)n;
  if (fn() != (n == (addr_t)a ? 1 : n == (addr_t)b ? 2 : 3))
    reach_error();
}
