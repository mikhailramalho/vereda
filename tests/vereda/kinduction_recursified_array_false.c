// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Counterpart to kinduction_recursified_array_safe: a real bug in the second
// tail-recursive helper must still be reported after inlining.
extern void abort(void);
void reach_error(void) { abort(); }

static void __VERIFIER_assert(int cond) {
  if (!cond) {
    reach_error();
    abort();
  }
}

static void fill(unsigned (*array)[1000], unsigned *index) {
  if (*index < 1000) {
    (*array)[*index] = (*index) % 2;
    (*index)++;
    fill(array, index);
  }
}

static void check(unsigned (*array)[1000], unsigned *index) {
  if (*index < 1000) {
    __VERIFIER_assert((*array)[*index] == 0);
    (*index)++;
    check(array, index);
  }
}

int main(void) {
  unsigned array[1000];
  unsigned index = 0;
  fill(&array, &index);
  index = 0;
  check(&array, &index);
  return 0;
}
