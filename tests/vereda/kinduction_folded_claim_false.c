// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: in pointer set @first
// EXPECT-NOT: Solving inductive step
// A refuted pointer candidate must allow the exact base walk to continue.
// An assertion reached on a later iteration remains a program check.
extern void __VERIFIER_assert(int);
int first;
int values[6];

int main(void) {
  int *p = &first;
  for (unsigned i = 0; i < 5; ++i) {
    if (p == &first)
      p = values + 1;
    else
      ++p;
    __VERIFIER_assert(p != values + 4);
  }
}
