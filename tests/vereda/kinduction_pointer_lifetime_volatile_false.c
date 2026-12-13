// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static unsigned data[100];
static unsigned *volatile seed = data;
int main(void) {
  unsigned *p = seed;
  for (unsigned i = 0; i < 100; ++i) {
    volatile unsigned tmp[1];
    tmp[0] = *p + (i == 2);
    if (tmp[0] != *p) reach_error();
    ++p;
  }
  return 0;
}
