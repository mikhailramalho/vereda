// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION SUCCESSFUL$

// The first do header sees i == 0. Only the trailing test can see i == 12.
// The companion witness exercises both positions in the #1159 survey.
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned x = 0;
  int i = 0;
  do {
    if (i % 5 == 2 && x % 8u != 0)
      reach_error();
    x = x * 3u + 8u;
    ++i;
  } while (i < 12);
  return 0;
}
