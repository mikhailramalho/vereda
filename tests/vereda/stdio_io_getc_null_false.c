// Old glibc headers, kept in many .i files, expand getc and putc to _IO_getc
// and _IO_putc; their stream is checked for null like getc's (#1505).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 13  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.2\]  line 14  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^VERIFICATION FAILED$
typedef struct _IO_FILE FILE;
FILE *fopen(const char *, const char *);
int _IO_getc(FILE *);
int _IO_putc(int, FILE *);
int main(void) {
  FILE *f = fopen("file.txt", "r");
  int c = _IO_getc(f);
  _IO_putc(c, f);
  return 0;
}
