// A null fprintf format to a valid stream (#1596).
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 11  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
typedef struct _IO_FILE FILE;
extern FILE *stdout;
int fprintf(FILE *, const char *, ...);
int main(void) {
  const char *fmt = 0;
  fprintf(stdout, fmt);
  return 0;
}
