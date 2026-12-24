// RUN: -m64 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m32 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Proved by k-induction
// Asm that clobbers memory may change x, so neither the walk nor the step may
// assume x stays below 16.
extern void abort(void);
void reach_error(void) { abort(); }
unsigned x;
int main(void) {
  for (;;) {
    unsigned char v;
    __asm__ __volatile__("inb %w1, %b0" : "=a"(v) : "Nd"((unsigned short)0x80) : "memory");
    if (x > 15)
      reach_error();
    x = (x + v) & 15;
  }
}
