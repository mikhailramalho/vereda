// RUN: -m32 --unwind 2 --termination --prune-const-writes
// RUN: -m64 --unwind 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Taking the optional increment every time can miss the target forever.
extern unsigned __VERIFIER_nondet_uint();
int main(void) {
  unsigned x = 0;
  while (++x != 2)
    if (__VERIFIER_nondet_uint())
      ++x;
}
