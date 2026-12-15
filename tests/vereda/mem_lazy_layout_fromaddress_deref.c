// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.invalid-pointer-dereference\.1\]
// EXPECT-NOT: FAILED +\[main\.assertion
// As mem_lazy_layout_fromaddress, with the pointer check: the write through a
// nondet address names no object on some path (#1836), and secret stays intact.
// Globals passed only to non-capturing calls (like strcmp or assert) are not
// exposed, so an outside pointer cannot alias them; exposed globals are laid
// out on demand when fromAddress runs and remain aligned and above the first page.
#include <assert.h>
#include <stdint.h>
#include <string.h>

extern void __VERIFIER_assert(int);
extern uintptr_t __VERIFIER_nondet_ulong(void);

static char secret[4] = "abc";
static int exposed_var = 7;

int main(void) {
  assert(strcmp(secret, "abc") == 0);
  uintptr_t ae = (uintptr_t)&exposed_var;
  __VERIFIER_assert(ae >= 4096);
  __VERIFIER_assert((ae & (_Alignof(int) - 1)) == 0);

  uintptr_t a = __VERIFIER_nondet_ulong();
  char *p = (char *)a;
  if (a >= 4096)
    *p = 'z';
  __VERIFIER_assert(secret[0] == 'a');
  return 0;
}
