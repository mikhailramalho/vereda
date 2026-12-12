// A format that is not null passes the check (#1596).
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
typedef struct _IO_FILE FILE;
extern FILE *stdout;
int printf(const char *, ...);
int fprintf(FILE *, const char *, ...);
int main(void) {
  const char *fmt = "x\n";
  printf(fmt);
  fprintf(stdout, fmt);
  return 0;
}
