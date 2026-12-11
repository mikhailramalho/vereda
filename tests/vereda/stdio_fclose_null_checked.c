// The same as stdio_fclose_null_false.c with the failed open checked first.
// EXPECT: ^VERIFICATION SUCCESSFUL$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int main(void) {
  FILE *f = fopen("file.txt", "w+");
  if (f)
    fclose(f);
  return 0;
}
