// A null format through a pointer to printf (#1596, #1536).
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 9  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
int printf(const char *, ...);
int main(void) {
  int (*fp)(const char *, ...) = printf;
  fp((const char *)0);
  return 0;
}
