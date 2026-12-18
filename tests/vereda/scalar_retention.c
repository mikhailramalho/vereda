// RUN: -m32 --property unreach-call --dump-smt-too --max-k-step 1
// RUN: -m64 --property unreach-call --dump-smt-too --max-k-step 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \(store
// EXPECT-NOT: #b10101101
// The metadata byte must stay out of a symbolic write to published storage.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
static unsigned char metadata[33] __attribute__((used)) = { [0 ... 32] = 173 };
static unsigned char state[33];
static unsigned char *volatile published;
int main(void) {
  published = state;
  unsigned char *p = __VERIFIER_nondet_pointer();
  *p = 42;
  if (state[0] == 42) reach_error();
}
