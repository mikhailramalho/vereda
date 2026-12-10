// A pure scalar summary skips walking its body; its suffix is still abstract.
// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT: \[ABSTRACT SUMMARY\]
// EXPECT: later variable states and assumptions are omitted
// EXPECT: ^  s = 0;
// EXPECT-NOT: ^  s = [1-9]
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), s = 0;
  for (unsigned i = 0; i < n; ++i)
    s += i;
  __VERIFIER_assert(s == 0);
}
