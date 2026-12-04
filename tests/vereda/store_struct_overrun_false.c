// A byte stored one past a local struct of scalars, and a short stored
// across its end: SROA drops the first and clamps the second to the struct,
// and with them their bounds checks (#860).
// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^  FAILED       \[main\.object-out-of-bounds\.1\]  line 16  
// EXPECT: ^  FAILED       \[main\.object-out-of-bounds\.2\]  line 17  
// EXPECT: ^VERIFICATION FAILED$
struct S { char c; int i; };

int main(void) {
  struct S s;
  s.c = 1;
  char *p = (char *)&s;
  int r = s.c;
  p[sizeof s] = 0;
  *(short *)(p + sizeof s - 1) = 0;
  return r;
}
