# Covering older heap generations in reachability induction (#1734)

## The induction state

A tag for an allocation site represents arbitrarily many older objects,
including dangling pointers. The offset of an old pointer is relative to
the tag's symbolic base. For a concrete address a and tag base b, choosing
a - b modulo the pointer width reproduces the address. GEP arithmetic,
ordered comparisons and casts to integers only need this address. Null
has its own tag. Equality between two non-null pointers may distinguish
generations even at a reused address and keeps the coverage check.

Address decoding still includes older generations for an unresolved
nonzero address and for an earlier heap match that history could have
reused. A matching allocation newer than the cut wins by allocation
order, including at one past. A match before the first heap object
cannot overlap a heap allocation. Null is always address zero.

For sequential unreach-call induction each simple integer load through
an old tag can return an independent value. Each pointer load through
one can return any header pointer. This includes every historical tag,
concrete objects including private ones, null and arbitrary offsets.
The same rule applies recursively at each link, so a chain can leave
its originating site. Every concrete history has choices reproducing
all its reads, including repeated reads through aliases. The step also
admits inconsistent reads, which can cost a proof.

Stores update ordinary memory with their address and provenance. No
later covered load relies on the bytes stored in a summary row. A
concrete destination can retain an old pointer and its tag. Ordinary
source calls forward those terms to the body. By-value copies and
uncovered operations retain the obligation to rule out the historical
arm, including in a hypothesis iteration.

No uniform field predicate or same-site link is assumed. A proof may
rely on fields written in the concrete part of the step once all older
alternatives are discharged. In particular a newly allocated tail starts
with ordinary allocation contents. Treating the summary as a single
node would let a write through one alias silently change a different
generation. Restricting only integer address decoding still left the
historical allocation diagnostic on all 90 drivers at the first bound.

## Controls

Both 32-bit and 64-bit runs now prove the push and unspecified-prototype
regressions. The two-link traversal is inconclusive at one and proves
at two, when both nodes have been allocated in the step. The new
read-through-a-link test also proves. Its delayed failure variant
updates the head at iteration six and observes that the predecessor
still holds a different value. The base walk reaches the error at both
widths. The selected old pointer regression likewise still fails.
The ILP32 list-properties/simple-2 task remains UNKNOWN at bound eight
with both f4d4589e0 and this change. The abstraction cannot supply a
uniform initialized field value for the completed list.

## DeviceDriversLinux64

The group comprises every rerun with a historical allocation diagnostic
in the ESBMC-only sample at 49d1f9767. All 88 expected TRUE and two
expected FALSE tasks timed out. The replay used the preprocessed inputs,
LP64, unreach-call, incremental BMC with k-induction, an 8 GiB address
space limit and a 60 second wall limit per task.

The earlier competition summary recorded 89 timeouts and one memory
limit, the latter on 43_1a wm8400-regulator. The 60 second rerun timed
out on that task too. All 32 gains were independently checked against
f4d4589e0 at bound one. Each control reported an inconclusive step due
to historical allocation, and the changed build proved each at one.

| Family | Tasks | TRUE | Timed out |
| --- | ---: | ---: | ---: |
| 32_1 | 28 | 1 | 27 |
| 43_1a | 60 | 31 | 29 |
| s3c-hwmon, expected FALSE | 2 | 0 | 2 |

Of the 58 remaining timeouts, 39 still report a historical allocation.
For input--keyboard--xtkbd, 43_1a proves and 32_1 times out. The latter
and both input--joystick--magellan tasks reach a historical pointer at
snprintf. Counting only verdict changes avoids credit for moving a
diagnostic to a different instruction.

The 32_1 gain is misc--apds9802als. The 43_1a gains by driver are

- acpi--fan
- auxdisplay--cfag12864bfb
- input--joystick--spaceball
- input--joystick--stinger
- input--keyboard--xtkbd
- input--misc--ad714x-i2c
- input--misc--ad714x-spi
- input--misc--cma3000_d0x_i2c
- leds--leds-pca9633
- media--video--gspca--gspca_sq905c
- message--i2o--i2o_bus
- mfd--tps65217
- net--wireless--orinoco--orinoco_nortel
- net--wireless--orinoco--orinoco_pci
- net--wireless--orinoco--orinoco_tmd
- regulator--wm8400-regulator
- rtc--rtc-da9052
- rtc--rtc-ds3234
- rtc--rtc-max6902
- rtc--rtc-pcap
- rtc--rtc-test
- staging--iio--dds--ad5930
- staging--iio--dds--ad9850
- staging--iio--meter--ade7854-i2c
- staging--speakup--speakup_acntsa
- staging--vme--boards--vme_vmivme7805
- usb--dwc3--dwc3-pci
- w1--slaves--w1_ds2760
- w1--slaves--w1_ds2780
- w1--slaves--w1_ds2781
- xen--xenfs--xenfs

Follow-up issues: #2060
