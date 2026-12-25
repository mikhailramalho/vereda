// RUN: -m32 --property termination --max-k-step 1
// EXPECT-NOT: ^TRUE$
// A mapping can be larger than half the address space. The two offsets this
// loop reads in turn both lie inside it.
#include <sys/mman.h>
int main(void) {
  char *p = mmap(0, 2200000000u, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (p == MAP_FAILED)
    return 0;
  p[0] = 1;
  p[0x80000000u] = 1;
  unsigned i = 0;
  while (p[i])
    i += 0x80000000u;
  return 0;
}
