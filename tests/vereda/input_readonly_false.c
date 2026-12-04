// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: write access to const object
// The check-only primitive must still reject a counted readonly write.
#include <unistd.h>
__attribute__((used)) long __VERIFIER_nondet_long(void) { return 1; }
__attribute__((used)) unsigned long __VERIFIER_nondet_ulong(void) { return 1; }
static const char b[1] = {'x'};
int main(void) {
  read(0, (void *)b, 1);
}
