// A callee and its bounded inner loop repeatedly update the caller's array.
// Each false twin changes just one access to a neighbour. The suffix cell
// checks that the lambda also preserves memory outside the iteration range.
extern void reach_error(void);
static unsigned cells[13];

__attribute__((noinline)) static unsigned read_cell(unsigned *p, unsigned i) {
#ifdef FRAME_CALLEE_NEIGHBOUR
  if (i) return p[-1];
#endif
  return *p;
}

__attribute__((noinline)) static void update_cell(unsigned *p, unsigned i) {
  for (unsigned j = 0; j < 2; ++j) {
    unsigned index = i;
#ifdef FRAME_INDEX_NEIGHBOUR
    if (i) index = i - 1;
#endif
    unsigned value = cells[index];
    unsigned *target = p + i;
#ifdef FRAME_POINTER_NEIGHBOUR
    ++target;
#endif
    unsigned next = value + read_cell(p + i, i) + 1;
    // Anchor the layout at the current cell before the pointer twin's
    // extra store, so that twin must fail the write obligation itself.
    p[i] = next;
    *target = next;
  }
}

int main(void) {
  cells[12] = 99;
  for (unsigned i = 0; i < 12; ++i)
    update_cell(cells, i);
  if (cells[11] != 3 || cells[12] != 99) reach_error();
  return 0;
}
