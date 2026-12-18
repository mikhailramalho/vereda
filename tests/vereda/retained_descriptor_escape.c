// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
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
