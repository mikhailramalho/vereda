// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern void insb(unsigned short, void *, unsigned long);
extern void outsl(unsigned short, const void *, unsigned long);

int main(void) {
  unsigned char data[10] = {7, 0, 0, 0, 0, 0, 0, 0, 0, 9};
  insb(0, data, 0);
  void *p = data + 1;
  unsigned long count = 2;
  __asm__ volatile ("rep; insl" : "+D"(p), "+c"(count) : "d"(0));
  if (p != data + 9 || count || data[0] != 7 || data[9] != 9)
    reach_error();
  unsigned char before = data[3];
  outsl(0, data + 1, 2);
  if (data[3] != before)
    reach_error();
  return 0;
}
