// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A handler slot holds a real handler or SIG_IGN, and the test tells them apart.
#include <signal.h>
extern void abort(void);
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
typedef void (*handler_t)(int);
static int calls, *slot = &calls;
static handler_t table[2], current;
static void work(int n) { *slot = n; }
int main(void) {
  table[0] = work;
  table[1] = SIG_IGN;
  for (int k = 0; k < 2; ++k) {
    int i = __VERIFIER_nondet_int() & 1;
    current = table[i];
    calls = 0;
    if (current != SIG_IGN)
      current(1);
    if (calls == i)
      reach_error();
  }
  return 0;
}
