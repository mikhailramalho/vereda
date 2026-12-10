// RUN: -m64 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The asm's output is unknown, so it may be non-zero.
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  for (;;) {
    unsigned char v;
    __asm__ __volatile__("inb %w1, %b0" : "=a"(v) : "Nd"((unsigned short)0x80));
    x = (x + v) & 15;
    if (v != 0)
      reach_error();
  }
}
