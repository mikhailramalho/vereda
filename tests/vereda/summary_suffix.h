#include <stddef.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_nondet_memory(void *, unsigned long);
extern void __VERIFIER_assert(int);
static unsigned input[8], output[8];
int main(void) {
  __VERIFIER_nondet_memory(input, sizeof input);
#ifdef REPLAY
  // Nondet m and r keep the exit tests of the inner and the replay loop from
  // folding (#1325); assuming each loop did not stop on them keeps their
  // trip counts.
  unsigned m = __VERIFIER_nondet_uint(), r = __VERIFIER_nondet_uint();
#endif
  for (size_t i = 0; i < 8; ++i) {
    unsigned sum = 0;
    for (size_t j = 0; j < 3; ++j) {
#ifdef REPLAY
      if (j >= m)
        break;
#endif
      sum += input[i];
    }
    unsigned fresh = __VERIFIER_nondet_uint() & 255u;
    __VERIFIER_assert(fresh < 256);
#ifdef PREFIX_CHECK
    __VERIFIER_assert(i != 0 || fresh != 0);
#endif
#ifdef SUFFIX_CHECK
    __VERIFIER_assert(i != 6);
#endif
    output[i] = sum + fresh + (unsigned)i;
  }
#ifdef REPLAY
  __VERIFIER_assume(m >= 3);
  // A later checkpoint must retain both the prefix and the suffix lambda.
  for (size_t j = 0; j < 9 && j < r; ++j)
    __VERIFIER_assert(output[j % 8] - 3u * input[j % 8] - (unsigned)(j % 8) < 256u);
  __VERIFIER_assume(r >= 9);
#endif
  __VERIFIER_assert(output[0] - 3u * input[0] < 256u);
  __VERIFIER_assert(output[1] - 3u * input[1] - 1u < 256u);
  __VERIFIER_assert(output[6] - 3u * input[6] - 6u < 256u);
#ifdef FALSE_OUTPUT
  __VERIFIER_assert(output[7] - 3u * input[7] - 7u >= 256u);
#else
  __VERIFIER_assert(output[7] - 3u * input[7] - 7u < 256u);
#endif
}
