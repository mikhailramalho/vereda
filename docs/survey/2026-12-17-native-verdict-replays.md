# Native counterexample replays for #2029

On Vereda d0655071767b with sv-benchmarks eb5dbd4c2173, all three reported
FALSE answers recur at bound one. The two M4 reachability labels conflict
with native executions. The ATP overflow label remains inconclusive.

## Scheduler tasks

The table counts function returns from each YAML witness, in execution order.
The native programs consumed exactly those counts and called reach_error.
None took the abort path for a failed assumption or produced a sanitizer
diagnostic. The M1 tasks are controls whose YAML labels already say false.

| rekh_aso variant | Expected unreach-call | Inputs | Vereda |
| --- | --- | ---: | --- |
| 2.M4-2 | true | 793 | FALSE_REACH |
| 3.M4 | true | 461 | FALSE_REACH |
| 2.M1-1 | false | 456 | FALSE_REACH |
| 3.M1 | false | 419 | FALSE_REACH |

In 2.M4-2, the transaction flag permits the command reads. With an obstacle
present, the trace gives forward = -108 where line 284 requires -100.
In 3.M4 the version check permits the reads and the obstacle test succeeds,
but turn = 8 where line 292 requires zero. Both clear the task 2 assertion
flag, which the scheduler later checks. The generated C admits these
executions even if the original scheduling model intended to forbid them.

Run with a Release build of Vereda, LLVM, sv-benchmarks and a GCC installation with 32-bit sanitizer support.
The witness choice can vary with the solver. The replay supplies concrete
definitions for the missing controller globals and uses GNU inline linkage
to emit the task's scheduler bodies. Only reach_error calls __assert_fail.
The wrappers distinguish that call (exit 5) from a rejected schedule (exit 4)
and input exhaustion (exit 3).

```sh
d=../sv-benchmarks/c
run_vereda() { ./vereda.py --clang ../llvm-23/bin/clang --incremental-bmc --k-induction --property-file $d/properties/$1.prp "$2" "$3" --witness build/$4.yml >build/$4.log 2>&1; }

run_vereda no-overflow -m64 $d/ldv-consumption/32_7a*atp*.i atp
for f in 2.M4-2 3.M4 2.M1-1 3.M1; do run_vereda unreach-call -m32 $d/seq-mthreaded/rekh_aso.$f.c $f; done
cat >build/replay.c <<'EOF'
#include <stdio.h>
#include <stdlib.h>
unsigned A_D, A_R, K_F[4], K_I, K_PHIDOT, K_THETADOT;
const unsigned BATTERY_GAIN=1,BATTERY_OFFSET=1;
static int count;
static long long next(void) {
  long long n;
  if (scanf("%lld",&n)!=1) { fprintf(stderr,"out of input %d\n",count);exit(3); }
  count++;
  return n;
}
_Bool __VERIFIER_nondet_bool(void){return next();}
char __VERIFIER_nondet_char(void){return next();}
unsigned char __VERIFIER_nondet_uchar(void){return next();}
int __VERIFIER_nondet_int(void){return next();}
unsigned __VERIFIER_nondet_uint(void){return next();}
void __wrap_abort(void){fprintf(stderr,"abort after %d\n",count);exit(4);}
void __wrap___assert_fail(void){fprintf(stderr,"reach_error after %d\n",count);exit(5);}
EOF
(
cd build
for f in 2.M1-1 3.M1 2.M4-2 3.M4; do
  test -s $f.yml || continue
  grep 'result ==' "$f.yml" | sed -E 's/.*== *([-0-9]+).*/\1/' >$f.in
  wc -l $f.in
  gcc -m32 -fsanitize=undefined,float-cast-overflow,float-divide-by-zero -std=gnu99 -fgnu89-inline -O0 -g -Wl,--wrap=abort,--wrap=__assert_fail ../../sv-benchmarks/c/seq-mthreaded/rekh_aso.$f.c replay.c -o $f && ./$f <$f.in
done
)
```

## ATP

The LP64 no-overflow trace chooses port 888, successful registration, a
nonzero loop choice (-1), interrupt case 5 and status 8. The mask 32 test fails,
so the receive path never initializes the automatic int declared on line
5392. The mask 8 test takes the transmit path. Vereda chose INT_MAX for that local
and reports the increment on line 5488. The no-overflow property checks
arithmetic traps and does not require a successful memory safety proof.

There is an earlier problem even if the model's uninitialized pointers
are given usable storage. On this ABI the task's alloc_etherdev_mqs
allocates 2760 bytes, ignoring the private area it asks for. netdev_priv
adds 2816 bytes. Starting from main with the original allocation size,
ASan stops at the write to lp->addr_mode on line 5095, 278 bytes past
the allocation. This happens before the handler runs.

The diagnostic below replaces privileged port I/O with probe and EEPROM
results from the trace, provides a MAC buffer and an interrupt device,
and explicitly initializes the counter to the solver value. The second
run adds 512 bytes to the allocation. Only then does UBSan report
2147483647 + 1 on line 5488. This establishes arithmetic reachability
in the modified harness. The original C also reads indeterminate values,
including the interrupt argument. Neither the arithmetic replay nor the
earlier memory error settles the original no-overflow label. This limits
the conclusion drawn in the earlier #1661 survey. No verifier change
follows from these replays.

```sh
src=$(echo ../sv-benchmarks/c/ldv-consumption/32_7a*atp*.i)
for n in 0 512; do
sed \
  -e '4605c ;' \
  -e '4613c static int calls; value = calls++ ? 0 : 87;' \
  -e '4753c static int k; static unsigned words[]={0,34215,34215,24307}; ++k; int j=k/2-3; _v = k%2 ? 0 : k==2 || k==222 ? 8 : k==4 ? 16 : ((words[j/27]>>(26-j%27))&1)*8;' \
  -e '5392s/ ;/ = 2147483647;/' \
  -e 's/int var_atp_interrupt_10_p0 ;/int var_atp_interrupt_10_p0 = 0;/' \
  -e 's/void \*var_atp_interrupt_10_p1 ;/static unsigned char storage[4096] __attribute__((aligned(64))); static struct netdev_queue q; void *var_atp_interrupt_10_p1=storage; ((struct net_device*)storage)->_tx=\&q;/' \
  -e "s/return ldv_malloc(sizeof(struct net_device));/static unsigned short mac[3]; struct net_device *d=ldv_malloc(sizeof(struct net_device)+$n); __builtin_memset(d,0,sizeof *d); d->dev_addr=(unsigned char*)mac; __builtin_printf(\"size %lu\\\\n\",sizeof *d); return d;/" "$src" > build/full.c
cat >>build/full.c <<'END'
__typeof__(jiffies) jiffies;
int eth_mac_addr(struct net_device *d, void *p){return 0;}
int eth_change_mtu(struct net_device *d,int m){return 0;}
int eth_validate_addr(struct net_device *d){return 0;}
_Bool __VERIFIER_nondet_bool(void){return 0;}
int __VERIFIER_nondet_int(void){static int k; int choices[]={0,0,0,-1,5,0,0,0}; return choices[k++];}
unsigned long __VERIFIER_nondet_ulong(void){return 0;}
unsigned short __VERIFIER_nondet_ushort(void){return 0;}
END
gcc -no-pie -std=gnu99 -O0 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all build/full.c -o build/full &&
  timeout 3 build/full 2>&1 | head -16
done
```

Follow-up issues: #2029 stays open for the ATP overflow, which the replay does not explain.
