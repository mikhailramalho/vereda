// The program's own memchr takes one argument, not the library's three.
// RUN: --property=valid-memsafety --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
long memchr(long a) { return a; }
int main(void) {
  char to[2];
  to[memchr(1)] = 0;
  return 0;
}
