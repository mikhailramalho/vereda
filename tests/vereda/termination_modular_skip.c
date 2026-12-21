// RUN: -m32 --property termination --unwind 2
// RUN: -m64 --property termination --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Taking the optional increment every time can miss the target forever.
extern unsigned __VERIFIER_nondet_uint();
int main(void) {
  unsigned x = 0;
  while (++x != 2)
    if (__VERIFIER_nondet_uint())
      ++x;
}
