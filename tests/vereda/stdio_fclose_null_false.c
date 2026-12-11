// fclose of a stream fopen failed to open is fclose(NULL), undefined (C17
// 7.21.5.1; glibc dereferences it), even where the program declares fclose
// itself without <stdio.h>'s nonnull (#1505).
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 11  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^VERIFICATION FAILED$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int fclose(FILE *);
int main(void) {
  FILE *f = fopen("file.txt", "w+");
  fclose(f);
  return 0;
}
