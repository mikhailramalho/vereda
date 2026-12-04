#include <stddef.h>
void *alloca(size_t size);
void *f(void)
{
  void *p;
  p = alloca(sizeof(int));
  *(int *)p = 1;
  return p;
}
int main(void)
{
  int *p = f();
  return *p;
}
// Imported from ESBMC regression/esbmc/github_8709_alloca_assign_use_after_return_fail
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\s*FAILED\s+\[main\.expired-pointer-dereference\.1\]\s+line +13\s+dereference failure: accessed expired variable pointer$
