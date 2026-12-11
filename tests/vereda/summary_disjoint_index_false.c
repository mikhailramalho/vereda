// The failing twin of summary_disjoint_index: the summary gives the value stored.
// The index i * COLS + j has two uses, so InstCombine keeps it as one value
// and, j being below 8, makes the sum an or disjoint. SCEV reads that or as
// the add it was only while the flag is kept, and the store's address is a
// recurrence again.
// RUN: --unwind 4
// RUN: -m32 --unwind 4
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
extern void __VERIFIER_assert(int);
#define COLS 8
static unsigned c[2 * COLS];
unsigned g;
int main(void) {
  for (size_t i = 0; i < 2; ++i)
    for (size_t j = 0; j < COLS; ++j) {
      size_t k = i * COLS + j;
      g += k;
      c[k] = 7;
    }
  __VERIFIER_assert(c[9] == 8);
}
