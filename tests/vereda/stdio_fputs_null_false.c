// fputs to a stream fopen failed to open writes through a null stream, a
// bodyless call declared here without <stdio.h>'s nonnull (#1505).
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 11  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^VERIFICATION FAILED$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int fputs(const char *, FILE *);
int fclose(FILE *);
int main(void) {
  FILE *f = fopen("file.txt", "w");
  fputs("x", f);
  if (f)
    fclose(f);
  return 0;
}
