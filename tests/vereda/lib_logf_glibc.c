// Exact glibc 2.42 results at each reduction-table boundary and its
// neighbours, the subnormal/normal boundary, one and the largest float.
// The last inputs differ by one ulp in the old fdlibm model.
// RUN: -m32 --unwind 64
// RUN: -m64 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern float logf(float);
extern void __VERIFIER_assert(int);
static const unsigned cases[][2] = {
    {0x3f32ffff, 0xbeb7307a},
    {0x3f330000, 0xbeb73077},
    {0x3f330001, 0xbeb73074},
    {0x3f3affff, 0xbea0cda4},
    {0x3f3b0000, 0xbea0cda1},
    {0x3f3b0001, 0xbea0cd9e},
    {0x3f42ffff, 0xbe8b5ae9},
    {0x3f430000, 0xbe8b5ae6},
    {0x3f430001, 0xbe8b5ae4},
    {0x3f4affff, 0xbe6d89f3},
    {0x3f4b0000, 0xbe6d89ee},
    {0x3f4b0001, 0xbe6d89e9},
    {0x3f52ffff, 0xbe45f584},
    {0x3f530000, 0xbe45f57f},
    {0x3f530001, 0xbe45f57b},
    {0x3f5affff, 0xbe1fda32},
    {0x3f5b0000, 0xbe1fda2d},
    {0x3f5b0001, 0xbe1fda29},
    {0x3f62ffff, 0xbdf639d5},
    {0x3f630000, 0xbdf639cc},
    {0x3f630001, 0xbdf639c3},
    {0x3f6affff, 0xbdaf4adb},
    {0x3f6b0000, 0xbdaf4ad2},
    {0x3f6b0001, 0xbdaf4aca},
    {0x3f72ffff, 0xbd5577a7},
    {0x3f730000, 0xbd557797},
    {0x3f730001, 0xbd557786},
    {0x3f7affff, 0xbca1956a},
    {0x3f7b0000, 0xbca19549},
    {0x3f7b0001, 0xbca19529},
    {0x3f82ffff, 0x3cbdc89a},
    {0x3f830000, 0x3cbdc8d9},
    {0x3f830001, 0x3cbdc917},
    {0x3f8affff, 0x3da8d82b},
    {0x3f8b0000, 0x3da8d83a},
    {0x3f8b0001, 0x3da8d849},
    {0x3f92ffff, 0x3e0db950},
    {0x3f930000, 0x3e0db957},
    {0x3f930001, 0x3e0db95e},
    {0x3f9affff, 0x3e43fcfd},
    {0x3f9b0000, 0x3e43fd03},
    {0x3f9b0001, 0x3e43fd0a},
    {0x3fa2ffff, 0x3e778568},
    {0x3fa30000, 0x3e77856e},
    {0x3fa30001, 0x3e778575},
    {0x3faaffff, 0x3e944ace},
    {0x3fab0000, 0x3e944ad1},
    {0x3fab0001, 0x3e944ad4},
    {0x00000001, 0xc2ce8ed0},
    {0x007fffff, 0xc2aeac50},
    {0x00800000, 0xc2aeac50},
    {0x3f7fffff, 0xb3800000},
    {0x3f800000, 0x00000000},
    {0x3f800001, 0x33ffffff},
    {0x7f7fffff, 0x42b17218},
    {0x0548e226, 0xc2a14b88},
    {0x080a6dc3, 0xc299b8d7},
    {0x0d19faab, 0xc28ba56a},
};
int main(void) {
  for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
    volatile union { unsigned u; float f; } x = {.u = cases[i][0]};
    union { unsigned u; float f; } r = {.f = logf(x.f)};
    __VERIFIER_assert(r.u == cases[i][1]);
  }
  return 0;
}
