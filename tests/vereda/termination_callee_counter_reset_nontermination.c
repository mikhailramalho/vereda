// RUN: -m64 --property termination --max-k-step 3 --k-step 2
// RUN: -m32 --property termination --max-k-step 3 --k-step 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$

extern unsigned __VERIFIER_nondet_uint(void);
__attribute__((noinline)) static void reset(unsigned *i) { *i = 0; }
__attribute__((noinline)) static void forward(unsigned *i) { reset(i); }
__attribute__((noinline)) static void fill(unsigned n) {
  for (unsigned i = 0; i < n; ++i)
    forward(&i);
}
int main(void) { fill(__VERIFIER_nondet_uint()); }
