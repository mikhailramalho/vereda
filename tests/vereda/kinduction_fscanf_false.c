// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A scanned value violates the assertion in the next iteration.
// Use the standard prototype without the host header's nonnull attribute.
typedef struct _IO_FILE FILE;
extern FILE *stdin;
extern int fscanf(FILE *, const char *, ...);
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = 0;
  while (__VERIFIER_nondet_int()) {
    __VERIFIER_assert(x != 7);
    fscanf(stdin, "%d", &x);
  }
}
