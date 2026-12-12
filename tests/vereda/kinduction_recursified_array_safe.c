// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: Summarised 2 array loop\(s\)
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Tail-recursive helpers taking pointers to main's local array and counter
// are inlined for k-induction so mem2reg and array summaries recover the
// scalar recurrences and local array base.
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
    if ((*index) % 2 == 0)
      __VERIFIER_assert((*array)[*index] == 0);
    else
      __VERIFIER_assert((*array)[*index] != 0);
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
