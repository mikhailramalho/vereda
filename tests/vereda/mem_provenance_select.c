// A store through a joined global pointer must not expose unrelated locals.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
// A nonzero field offset keeps the failed-open arm as an integer address.
struct Stream {
  char pad[64];
  char *buffer;
  char pad2[144];
};
static struct Stream *stream;
static char **output;
static char *buffer;
extern void writer(struct Stream *);
static char *alloc(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= 1);
  return malloc(n);
}
static struct Stream *open(char **p) {
  struct Stream *s = malloc(sizeof *s);
  if (!s)
    return 0;
  char *b = alloc();
  if (!b) {
    free(s);
    return 0;
  }
  *p = b;
  s->buffer = b;
  stream = s;
  output = p;
  buffer = b;
  return s;
}
static void sync(struct Stream *s) {
  if (__VERIFIER_nondet_int()) {
    char *b = alloc();
    if (b) {
      free(buffer);
      buffer = b;
      stream->buffer = b;
    }
  }
  *output = buffer;
  writer(s);
}
int main(void) {
  char *p = 0;
  struct Stream *s = open(&p);
  if (!s)
    return 0;
  __VERIFIER_assert(p != 0);
  sync(s);
#ifdef INVERT
  __VERIFIER_assert(p == 0);
#else
  __VERIFIER_assert(p != 0);
#endif
}
