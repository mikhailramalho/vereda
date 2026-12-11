// fflush(NULL) flushes every stream (C17 7.21.5.2), so a null stream is no
// error there, unlike for the other stream calls (#1505).
// EXPECT: ^VERIFICATION SUCCESSFUL$
typedef struct _IO_FILE FILE;
int fflush(FILE *);
int main(void) {
  fflush(0);
  return 0;
}
