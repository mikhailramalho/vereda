// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED\s+\[main\.assertion\.1\]
// EXPECT: FAILED\s+\[main\.assertion\.2\]
// EXPECT: FAILED\s+\[main\.assertion\.3\]
// EXPECT: FAILED\s+\[main\.assertion\.4\]
// EXPECT: FAILED\s+\[main\.assertion\.5\]
// EXPECT: SUCCESS\s+\[main\.assertion\.6\]
// EXPECT: SUCCESS\s+\[main\.assertion\.7\]
// Earlier objects (retained via llvm.compiler.used or live) must not push
// later objects or functions past 0x1000 or fix pairwise address order (#2216),
// while signal sentinels, >= 4096 bounds and pairwise disjointness still hold.
#include <assert.h>
#include <stdint.h>

__attribute__((used)) static int dead(void) { return 1; }
__attribute__((used)) static unsigned char meta[33] = {1};

int a, b;
int *pa = &a;

void f1(int sig) { (void)sig; }
void f2(int sig) { (void)sig; }
void (*fp)(int) = f1;

int main(void) {
  int *pb = &b;
  char *s = "";
  if (pa == pb || fp == f2)
    return 0;
  assert(pb != (int *)0x1000);
  assert(f2 != (void (*)(int))4096);
  assert(s != (char *)0x1000);
  assert((uintptr_t)pa < (uintptr_t)pb);
  assert((uintptr_t)pa > (uintptr_t)pb);
  assert(f2 != (void (*)(int))1 && f2 != (void (*)(int))-1);
  assert((uintptr_t)pa >= 4096 && (uintptr_t)pb >= 4096 &&
         ((uintptr_t)pa + sizeof(int) <= (uintptr_t)pb ||
          (uintptr_t)pb + sizeof(int) <= (uintptr_t)pa));
  return 0;
}
