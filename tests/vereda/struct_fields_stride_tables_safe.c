// RUN: -m32 --unwind 8193 --no-summarize-array-loops
// RUN: -m64 --unwind 8193 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The larger tables make loss of field partitioning a resource regression.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#define TABLE(N) struct entry##N { unsigned first, last; unsigned char pad[N - 8]; } a##N[8192]
#define INITIALIZE(N) \
  for (unsigned j = 0; j < 8192; ++j) { a##N[j].first = j % 7; a##N[j].last = 3 * j; }
#define CHECK(N, EXPECTED) \
  __VERIFIER_assert(a##N[i].first == i % 7); \
  __VERIFIER_assert(a##N[i].last == 3 * i); \
  a##N[i].last = 42; \
  __VERIFIER_assert(a##N[i].first == i % 7); \
  __VERIFIER_assert(a##N[i].last == EXPECTED)
int main(void) {
  TABLE(12); TABLE(20); TABLE(24); TABLE(72); TABLE(96);
  INITIALIZE(12); INITIALIZE(20); INITIALIZE(24); INITIALIZE(72); INITIALIZE(96);
  unsigned i = __VERIFIER_nondet_uint() & 8191;
  CHECK(12, 42); CHECK(20, 42); CHECK(24, 42); CHECK(72, 42); CHECK(96, 42);
}
