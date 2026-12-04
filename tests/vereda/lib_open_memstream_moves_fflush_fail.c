// fflush of an open_memstream stream whose buffer is full grows it (glibc's
// _IO_mem_sync), which may move it: a pointer to the buffer kept from
// before the fflush may point to freed memory (#409).
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.\d+\]  line 19  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^  FAILED .*array bounds violated
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char *p = 0;
  size_t n = 0;
  FILE *o = open_memstream(&p, &n);
  if (!o)
    return 0;
  fputs("hello", o);
  fflush(o);
  char *old = p;
  fflush(o);
  char c = old[0];
  fclose(o);
  free(p);
  return c;
}
