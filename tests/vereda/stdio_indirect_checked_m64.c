// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int main(void) {
  int (*fp)(FILE *) = fclose;
  FILE *f = fopen("indirect-stream.txt", "w+");
  if (f) fp(f);
  return 0;
}
