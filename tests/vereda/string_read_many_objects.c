// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// The last arm lies beyond the former 64-choice string-read cutoff.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) { return -1; }
#endif

int main(void) {
  int n = __VERIFIER_nondet_int();
  char last[] = {'x', 0};
  const char *p = last;
  p = n == 0 ? "object 0" : p;
  p = n == 1 ? "object 1" : p;
  p = n == 2 ? "object 2" : p;
  p = n == 3 ? "object 3" : p;
  p = n == 4 ? "object 4" : p;
  p = n == 5 ? "object 5" : p;
  p = n == 6 ? "object 6" : p;
  p = n == 7 ? "object 7" : p;
  p = n == 8 ? "object 8" : p;
  p = n == 9 ? "object 9" : p;
  p = n == 10 ? "object 10" : p;
  p = n == 11 ? "object 11" : p;
  p = n == 12 ? "object 12" : p;
  p = n == 13 ? "object 13" : p;
  p = n == 14 ? "object 14" : p;
  p = n == 15 ? "object 15" : p;
  p = n == 16 ? "object 16" : p;
  p = n == 17 ? "object 17" : p;
  p = n == 18 ? "object 18" : p;
  p = n == 19 ? "object 19" : p;
  p = n == 20 ? "object 20" : p;
  p = n == 21 ? "object 21" : p;
  p = n == 22 ? "object 22" : p;
  p = n == 23 ? "object 23" : p;
  p = n == 24 ? "object 24" : p;
  p = n == 25 ? "object 25" : p;
  p = n == 26 ? "object 26" : p;
  p = n == 27 ? "object 27" : p;
  p = n == 28 ? "object 28" : p;
  p = n == 29 ? "object 29" : p;
  p = n == 30 ? "object 30" : p;
  p = n == 31 ? "object 31" : p;
  p = n == 32 ? "object 32" : p;
  p = n == 33 ? "object 33" : p;
  p = n == 34 ? "object 34" : p;
  p = n == 35 ? "object 35" : p;
  p = n == 36 ? "object 36" : p;
  p = n == 37 ? "object 37" : p;
  p = n == 38 ? "object 38" : p;
  p = n == 39 ? "object 39" : p;
  p = n == 40 ? "object 40" : p;
  p = n == 41 ? "object 41" : p;
  p = n == 42 ? "object 42" : p;
  p = n == 43 ? "object 43" : p;
  p = n == 44 ? "object 44" : p;
  p = n == 45 ? "object 45" : p;
  p = n == 46 ? "object 46" : p;
  p = n == 47 ? "object 47" : p;
  p = n == 48 ? "object 48" : p;
  p = n == 49 ? "object 49" : p;
  p = n == 50 ? "object 50" : p;
  p = n == 51 ? "object 51" : p;
  p = n == 52 ? "object 52" : p;
  p = n == 53 ? "object 53" : p;
  p = n == 54 ? "object 54" : p;
  p = n == 55 ? "object 55" : p;
  p = n == 56 ? "object 56" : p;
  p = n == 57 ? "object 57" : p;
  p = n == 58 ? "object 58" : p;
  p = n == 59 ? "object 59" : p;
  p = n == 60 ? "object 60" : p;
  p = n == 61 ? "object 61" : p;
  p = n == 62 ? "object 62" : p;
  p = n == 63 ? "object 63" : p;
  p = n == 64 ? "object 64" : p;
  p = n == 65 ? "object 65" : p;
  p = n == 66 ? "object 66" : p;
  p = n == 67 ? "object 67" : p;
  p = n == 68 ? "object 68" : p;
  p = n == 69 ? "object 69" : p;
  p = n == 70 ? "object 70" : p;
  p = n == 71 ? "object 71" : p;
  p = n == 72 ? "object 72" : p;
  p = n == 73 ? "object 73" : p;
  p = n == 74 ? "object 74" : p;
  p = n == 75 ? "object 75" : p;
  p = n == 76 ? "object 76" : p;
  p = n == 77 ? "object 77" : p;
  p = n == 78 ? "object 78" : p;
  p = n == 79 ? "object 79" : p;
  puts(p);
  return 0;
}
