// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }

static void dispatch(int *row[], int tags[]) {
  for (int j = 0; j < 3; ++j)
    if (*row[j] != tags[j])
      reach_error();
}

int main(void) {
  int a = 1, b = 2;
  int *grid[2][3];
  int tag[2][3];
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 3; ++j) {
      tag[i][j] = __VERIFIER_nondet_int() ? 1 : 2;
      grid[i][j] = tag[i][j] == 1 ? &a : &b;
    }
  unsigned n = 0;
  while (__VERIFIER_nondet_int())
    ++n;
  dispatch(grid[0], tag[0]);
  dispatch(grid[1], tag[1]);
}
