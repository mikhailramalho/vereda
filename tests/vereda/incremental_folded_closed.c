// Statically untaken exits cannot make folding complete this loop. Stores
// and changing registers prevent a whole-state repetition argument.
// RUN: --max-k-step 8 --no-summarize-array-loops
// EXPECT: Checking bound k = 2$
// EXPECT: Checking bound k = 8$
// EXPECT: Walk time: .* \(1 check, 1 symbols,
// EXPECT: ^VERIFICATION UNKNOWN
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned slots[64];
int gate;
int main(void) {
  unsigned count = 0;
  while (!gate) {
    slots[count % 64] = __VERIFIER_nondet_uint();
    ++count;
  }
  __VERIFIER_error();
}
