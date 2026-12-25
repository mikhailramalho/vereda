// Sites that call through ops, which the program only declares, reach no
// program code. The answer for ops must not carry over to a site that calls
// through mine, where the program has stored its own function.
// RUN: -m64
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
struct ops {
  void (*a)(void), (*b)(void);
};
extern struct ops ops, mine;
extern void __VERIFIER_error(void);
static void bad(void) { __VERIFIER_error(); }

int main(void) {
  __asm__ volatile("call *%c0" : : "i"(&ops.a) : "memory");
  __asm__ volatile("call *%c0" : : "i"(&ops.b) : "memory");
  mine.b = bad;
  __asm__ volatile("call *%c0" : : "i"(&mine.b) : "memory");
  return 0;
}
