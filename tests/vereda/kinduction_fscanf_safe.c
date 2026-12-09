// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// Constant scalar conversions are covered by the induction havoc.
// Use the standard prototype without the host header's nonnull attribute.
typedef struct _IO_FILE FILE;
extern FILE *stdin;
extern int fscanf(FILE *, const char *, ...);
extern void __VERIFIER_assert(int);
int main(void) {
  int x, s = 0;
  while (fscanf(stdin, "%d", &x) == 1)
    if (s == 0) s = 1;
  __VERIFIER_assert(s != 2);
}
