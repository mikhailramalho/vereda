// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The twin of termination_lasso_moved_phi_false that always ends: turns
// counts every pass through put up to 5.
extern int __VERIFIER_nondet_int(void);
int pc;
unsigned turns;
unsigned step(void) {
  unsigned a, d;
  if (pc == 1)
    goto put;
  if (pc == 2)
    goto get;
  a = 0;
  while (1) {
    a = (a + 1u) & 3u;
    d = a;
  put:
    d = __VERIFIER_nondet_int() ? d ^ 1u : 4u;
    turns = turns + 1u;
    if (turns == 5u)
      break;
  get:
    a = __VERIFIER_nondet_int() ? 2u : d & 2u;
  }
  return a;
}
int main(void) {
  pc = __VERIFIER_nondet_int();
  if (pc < 0 || pc > 2)
    return 0;
  return (int)step();
}
