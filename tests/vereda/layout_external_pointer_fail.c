// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// A pointer an unknown external returns is a made-up address: the
// compares with a and b make both observed, so b may start one past a.
void reach_error(void) { __builtin_abort(); }
extern char *ext(void);
char a[4], b[4];
int main(void) {
  char *p = ext(), *q = ext();
  if (p == a && q == b && p + 4 == q)
    reach_error();
  return 0;
}
