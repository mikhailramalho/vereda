// The format is null only when argc > 1; the guarded call is never null.
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 12  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
int printf(const char *, ...);
int main(int argc, char **argv) {
  (void)argv;
  const char *fmt = argc > 1 ? 0 : "x\n";
  if (fmt)
    printf(fmt);
  printf(fmt);
  return 0;
}
