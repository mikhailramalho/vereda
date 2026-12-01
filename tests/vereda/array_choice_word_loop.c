// Repeated word choices must not accumulate unresolved byte-array reads.
// RUN: --ub-pointer-check=false --no-incremental-bmc --no-summarize-array-loops
// RUN: --ub-pointer-check=false --no-incremental-bmc --no-summarize-array-loops -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define main one_word_choice
#include "array_choice_word.c"
#undef main
int main(void) {
  for (unsigned i = 0; i < 64; ++i) one_word_choice();
}
