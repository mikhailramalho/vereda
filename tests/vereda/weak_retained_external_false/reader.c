extern const __UINTPTR_TYPE__ slot;
extern void reach_error(void);
void check(void) {
  if (!slot)
    reach_error();
}
