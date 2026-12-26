// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// Every return advances the same cell by one. LLVM can merge the stores.
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned cell;
__attribute__((noinline)) void update(unsigned *p, unsigned step, unsigned branch) {
  if (branch)
    *p += step;
  else {
    *p += 2;
    *p -= 1;
  }
}
int main(void) {
  cell = __VERIFIER_nondet_uint();
  while (cell != 0)
    update(&cell, 1, __VERIFIER_nondet_uint());
}
