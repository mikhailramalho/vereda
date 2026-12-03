// memset of 81 bytes into an 80-byte local struct of scalars writes one
// byte past its end (ldv-memsafety memset_-write, #752).
// RUN: -m32
// RUN: -m64
// EXPECT: ^  FAILED       \[main\.memset-out-of-bounds\.1\]  line 18  dereference failure: memset length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

struct compstat {
  unsigned unc_bytes, unc_packets, comp_bytes, comp_packets, inc_bytes, inc_packets, in_count,
      bytes_out;
  double ratio;
};
struct ppp_comp_stats { struct compstat c, d; };

int main(void) {
  struct ppp_comp_stats cstats;
  memset(&cstats, 0, 81);
  return 0;
}
