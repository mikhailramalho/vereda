// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int fclose(FILE *);
static int accepts_null(FILE *f) { (void)f; return 0; }
int main(int argc, char **argv) {
  (void)argv;
  int (*fp)(FILE *) = argc > 1 ? fclose : accepts_null;
  FILE *f = argc > 1 ? fopen("indirect-stream.txt", "w+") : (FILE *)0;
  if (argc <= 1 || f) fp(f);
  return 0;
}
