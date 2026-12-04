// The kernel's per-cpu writes (this_cpu_inc, this_cpu_dec, this_cpu_add,
// this_cpu_write; 3.x and 4.x) address the variable %gs: relative, this CPU's
// copy, which with one CPU is the variable itself; they change it exactly.
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assert(int);

int preempt_count;
long stats[2];

#define this_cpu_inc(var) __asm__("incl %%gs:%P0" : "+m"(var))
#define this_cpu_dec(var) __asm__("decl %%gs:%0" : "+m"(var))
#define this_cpu_add(var, val) __asm__("addl %1, %%gs:%P0" : "+m"(var) : "ri"(val))
#define this_cpu_addq(var, val) __asm__("addq %1, %%gs:%0" : "+m"(var) : "re"(val))
#define this_cpu_write(var, val) __asm__("movl %1,%%gs:%P0" : "+m"(var) : "ri"(val))

int main(void) {
  int n = __VERIFIER_nondet_int();
  preempt_count = n;
  this_cpu_inc(preempt_count);
  this_cpu_add(preempt_count, 3);
  this_cpu_dec(preempt_count);
  __VERIFIER_assert(preempt_count == n + 3);
  this_cpu_write(preempt_count, 7);
  __VERIFIER_assert(preempt_count == 7);
  long d = __VERIFIER_nondet_long();
  long *p = &stats[n & 1];
  this_cpu_addq(*p, d);
  __VERIFIER_assert(stats[n & 1] == d && stats[1 - (n & 1)] == 0);
  return 0;
}
