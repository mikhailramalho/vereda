// memset from the second member, 40 bytes into an 80-byte local, of 41
// bytes, through a pointer kept in another local, ends one byte past the
// struct (#752).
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
  void *point = &cstats.d;
  memset(point, 10, 41);
  return 0;
}
