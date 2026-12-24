// RUN: -m64 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m32 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// Register-only asm gives a fresh value each time; the step admits it.
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  for (;;) {
    unsigned char v;
    __asm__ __volatile__("inb %w1, %b0" : "=a"(v) : "Nd"((unsigned short)0x80));
    x = (x + v) & 15;
    if (x > 15)
      reach_error();
  }
}
