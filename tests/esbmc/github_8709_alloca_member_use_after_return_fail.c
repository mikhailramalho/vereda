#include <stddef.h>
void *alloca(size_t size);
struct s
{
  void *m;
};
void *f(void)
{
  struct s v;
  v.m = alloca(sizeof(int));
  *(int *)v.m = 1;
  return v.m;
}
int main(void)
{
  int *p = f();
  return *p;
}
// Imported from ESBMC regression/esbmc/github_8709_alloca_member_use_after_return_fail
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\s*FAILED\s+\[main\.expired-pointer-dereference\.1\]\s+line +17\s+dereference failure: accessed expired variable pointer$
