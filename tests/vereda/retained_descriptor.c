// RUN: -m32 --dump-smt-too --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --dump-smt-too --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \(store
// EXPECT-NOT: #b10101101
// Only the descriptor chain references the metadata. The symbolic write
// must still be able to reach the independently published array.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);

struct entry { unsigned char *bytes; unsigned size; };
static unsigned char metadata[33] = { [0 ... 32] = 173 };
static struct entry descriptor = { metadata, sizeof metadata };
static struct entry *table[] __attribute__((used)) = { &descriptor };
static unsigned char state[33];
static unsigned char *volatile published;

int main(void) {
  published = state;
  unsigned char *p = __VERIFIER_nondet_pointer();
  *p = 42;
  if (state[0] == 42) reach_error();
}
