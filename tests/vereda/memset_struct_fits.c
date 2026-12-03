// memset of exactly the 80 bytes of a local struct of scalars stays inside
// it (#752).
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>

struct compstat {
  unsigned unc_bytes, unc_packets, comp_bytes, comp_packets, inc_bytes, inc_packets, in_count,
      bytes_out;
  double ratio;
};
struct ppp_comp_stats { struct compstat c, d; };

int main(void) {
  struct ppp_comp_stats cstats;
  memset(&cstats, 0, 80);
  return cstats.d.in_count;
}
