// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// A real escape still publishes a retained object's address.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);

static unsigned char state[33] __attribute__((used));
static unsigned char *volatile published;

int main(void) {
  published = state;
  unsigned char *p = __VERIFIER_nondet_pointer();
  *p = 42;
  if (state[0] == 42) reach_error();
}
