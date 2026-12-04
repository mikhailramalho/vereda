// A callback converted before malloc can later be equated with its data.
// RUN: -m32
// RUN: -m64
// EXPECT: Data object accessed with code type
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
typedef void (*callback)(void);
extern callback get_callback(void);
extern void __VERIFIER_assume(int);
int main(void) {
  callback f = get_callback();
  void *p = malloc(1);
  if (!p)
    return 0;
  __VERIFIER_assume(f == (callback)p);
  f();
}
