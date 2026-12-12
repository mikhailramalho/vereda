// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\].*null pointer passed as argument, which is declared to never be null$
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
typedef struct _IO_FILE FILE;
int fclose(FILE *);
static int accepts_null(FILE *f) { (void)f; return 0; }
int main(int argc, char **argv) {
  (void)argv;
  int (*fp)(FILE *) = argc > 1 ? fclose : accepts_null;
  fp((FILE *)0);
  return 0;
}
