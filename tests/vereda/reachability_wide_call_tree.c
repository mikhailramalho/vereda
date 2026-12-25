// RUN: --property unreach-call --k-induction --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The walk of the call tree visits 512 leaves, which have no callees, while
// it reads the callees of their callers.
extern void reach_error(void);
static int g;
#define LEAF(n) static void leaf##n(void) { if (g == 1) g = 2; }
#define MID(n) \
  LEAF(n##0) LEAF(n##1) LEAF(n##2) LEAF(n##3) LEAF(n##4) LEAF(n##5) LEAF(n##6) LEAF(n##7) \
  static void mid##n(void) { \
    leaf##n##0(); leaf##n##1(); leaf##n##2(); leaf##n##3(); \
    leaf##n##4(); leaf##n##5(); leaf##n##6(); leaf##n##7(); \
  }
#define TOP(n) \
  MID(n##0) MID(n##1) MID(n##2) MID(n##3) MID(n##4) MID(n##5) MID(n##6) MID(n##7) \
  static void top##n(void) { \
    mid##n##0(); mid##n##1(); mid##n##2(); mid##n##3(); \
    mid##n##4(); mid##n##5(); mid##n##6(); mid##n##7(); \
  }
TOP(0) TOP(1) TOP(2) TOP(3) TOP(4) TOP(5) TOP(6) TOP(7)
int main(void) {
  g = 0;
  top0(); top1(); top2(); top3(); top4(); top5(); top6(); top7();
  if (g == 3)
    reach_error();
  return 0;
}
