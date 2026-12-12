// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\].*null pointer passed as argument, which is declared to never be null$
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int main(void) {
  int (*fp)(FILE *) = fclose;
  fp(fopen("missing-indirect-stream/x", "r"));
  return 0;
}
