// RUN: -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// The runtime load from a retained descriptor exposes the bytes it names.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);

struct entry { unsigned char *bytes; unsigned size; };
static unsigned char data[33];
static struct entry descriptor = { data, sizeof data };
static struct entry *volatile table[] __attribute__((used)) = { &descriptor };

int main(void) {
  unsigned char *p = __VERIFIER_nondet_pointer();
  *p = 42;
  if (table[0]->bytes[0] == 42) reach_error();
}
