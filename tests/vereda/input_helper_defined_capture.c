// A user-defined helper remains ordinary code, including pointer capture.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
extern void __VERIFIER_assert(int);
char *retained;
void __vereda_input_memory(void *p, size_t n) { retained = p; }
int main(void) {
  char bytes[8] = {42};
  __vereda_input_memory(bytes, sizeof bytes);
  __VERIFIER_assert(retained == bytes);
  __VERIFIER_assert(bytes[0] == 42);
}
