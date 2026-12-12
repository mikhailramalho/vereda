# First induction refusals on 100 expected-TRUE LDV tasks

For issue #1591, 1,001 task YAMLs in `ldv-linux-3.4-simple` name
`unreach-call.prp` with expected verdict true. Sort the paths, then take
`random.Random(1591).sample(paths, 100)` in Python. Keep distinct YAMLs for
the same driver. All 100 selected YAMLs specify LP64.

Each invocation uses the YAML input and property, the worktree front end,
Clang 23, `-m64 --incremental-bmc --k-induction`, and a 60-second SIGKILL
deadline including compilation. Two tasks run concurrently. Wall times are
from a loaded machine. The runs compare main at `bd20445e` with main at
`dc2732548`, which already includes #1592 and #1613. A verdict
difference between these revisions alone cannot establish a gain from a new
footprint change.

## What the allocation refusal protects

`Walk::inductionCalls` sees the bodyless allocator inside a loop or one of
its callees. That refusal precedes the write-footprint audit in
`anyIteration`. The latter can forget values in a finite set of objects at
the header. A successful `malloc` extends the object table. Its identity,
size, liveness and possible aliases can affect later iterations.
`Memory::allocate` numbers explicitly walked objects using the current
table size. Starting an arbitrary iteration with only the entry table can
therefore omit a pointer to an earlier allocation, even if the current
iteration allocates a fresh object with the correct size.

In the sampled rotary-encoder probe, `kzalloc(40, ...)` and
`input_allocate_device()` return distinct allocations on success. The
probe checks both pointers, stores the input-device pointer in the encoder
and returns on the success path without freeing either allocation. Its
`ldv_malloc` wrapper also observes the numeric pointer via `ldv_is_err`.
The supplied `dev_set_drvdata` stub ignores its data argument, so that
call alone supplies no evidence that the encoder escapes. Proving that an
allocation can be forgotten would require accounting for all of its uses,
its lifetime and observable address effects over the backedge. The fixed
slot and foreign-root checks provide none of those proofs.

An existing counterexample, `kinduction_heap_delayed_false`, retains the
first allocation and reaches the error on the eighth iteration through
that saved pointer. A bounded list of objects seen in the base execution
cannot justify restricting which allocations a later header can name.
An arbitrary-header heap model, or a separately proved admission for
allocations whose effects cannot survive the iteration, is a different
mechanism from extending the destinations of writes. The prior
[heap freshness survey](2026-12-11-kinduction-heap-freshness.md) gives the
corresponding allocation and address-reuse obligations.

The largest individual first refusal on main at `bd20445e` is `k-induction with
an external call in the loop: malloc`. There is no candidate code edit or new regression pair. The two
measured binaries therefore compare main at `bd20445e` with main at `dc2732548`,
and the existing heap controls exercise the boundary at both pointer widths.

## Baseline outcomes

| Outcome | Tasks |
|---|---:|
| TIMEOUT | 69 |
| SUCCESSFUL | 30 |
| UNKNOWN | 1 |

| First refusal or phase on unanswered tasks | Tasks |
|---|---:|
| `k-induction with an external call in the loop: malloc` | 29 |
| `k-induction with an external call in the loop: calloc` | 12 |
| `base case still running` | 10 |
| `a loop transition writing through a foreign callee pointer` | 6 |
| `k-induction with allocation in the loop or its calls` | 6 |
| `k-induction with an external call in the loop: free` | 3 |
| `base returned UNKNOWN: unsupported: inline asm that may write memory` | 1 |
| `k-induction with an external call in the loop: __vereda_unknown_target.2` | 1 |
| `a loop transition mapping a foreign instruction root` | 1 |
| `k-induction with an external call in the loop: __vereda_unknown_target.1` | 1 |

## Outcomes at dc2732548

| Outcome | Tasks |
|---|---:|
| TIMEOUT | 70 |
| SUCCESSFUL | 30 |

| First refusal or phase on unanswered tasks | Tasks |
|---|---:|
| `k-induction with an external call in the loop: malloc` | 29 |
| `k-induction with an external call in the loop: calloc` | 13 |
| `base case still running` | 7 |
| `k-induction with an external call in the loop: free` | 5 |
| `a loop transition writing through a foreign callee pointer in cypress_probe:   %4 = inttoptr i64 %add to ptr, !dbg !4804` | 1 |
| `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2586` | 1 |
| `a loop transition writing through a foreign callee pointer in jumpshot_probe:   %4 = inttoptr i64 %add to ptr, !dbg !4911` | 1 |
| `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2584` | 1 |
| `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2650` | 1 |
| `k-induction with allocation in the loop or its calls: m41t93_set_reg: buf` | 1 |
| `k-induction with allocation in the loop or its calls: ql_pcmd: __cil_tmp114` | 1 |
| `a loop write whose base may be null or outside the program` | 1 |
| `k-induction through recursion` | 1 |
| `k-induction with allocation in the loop or its calls: wl1251_spi_read: t` | 1 |
| `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2594` | 1 |
| `k-induction with allocation in the loop or its calls: phison_init_one: info` | 1 |
| `k-induction with allocation in the loop or its calls: altera_uart_startup: __cil_tmp29` | 1 |
| `k-induction with allocation in the loop or its calls: jl2005c_get_firmware_id: regs_to_read` | 1 |
| `k-induction with allocation in the loop or its calls: cyttsp_spi_xfer: msg` | 1 |
| `k-induction with allocation in the loop or its calls: pcf2123_rtc_set_time: txbuf` | 1 |

On the 30 common answers, summed wall time was 6.43 s on main at `bd20445e` and 5.34 s at `dc2732548`.

## Outcome changes

| YAML (omit the common suffix `.cil.out.yml`) | Supplied main | Checkout |
|---|---|---|
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--firmware--google--gsmi.ko-ldv_main0_sequence_infinite_withcheck_stateful` | UNKNOWN | TIMEOUT |

## Sample in draw order

Append `.cil.out.yml` to each task identifier. Diagnostics omit the shared prefix `[INFO] Inductive step unavailable: unsupported: `.

| YAML | bd20445e | dc2732548 |
|---|---|---|
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--input--joystick--spaceorb.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-proteus-2309.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--dvb--dvb-usb--dvb-usb-vp7045.ko-ldv_main1_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `base case still running` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--common--tuners--mc44s803.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: free` | TIMEOUT — `k-induction with an external call in the loop: free` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--usb--serial--ssu100.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `base case still running` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-terratec-slim.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--hwmon--pmbus--max16064.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--storage--ums-cypress.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition writing through a foreign callee pointer` | TIMEOUT — `a loop transition writing through a foreign callee pointer in cypress_probe:   %4 = inttoptr i64 %add to ptr, !dbg !4804` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--hid--hid-ezkey.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition writing through a foreign callee pointer` | TIMEOUT — `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2586` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--staging--zram--zram.ko-ldv_main1_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--misc--rotary_encoder.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--video--gspca--gspca_sq905c.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-proteus-2309.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--macintosh--mac_hid.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-lirc.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--mtd--maps--intel_vr_nor.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--touchscreen--egalax_ts.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--input--keyboard--gpio_keys_polled.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--cpufreq--pcc-cpufreq.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: free` | TIMEOUT — `k-induction with an external call in the loop: free` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--net--wireless--orinoco--orinoco_pci.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-pctv-sedna.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--net--wireless--ath--ath6kl--ath6kl_usb.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--serial--moto_modem.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--storage--ums-jumpshot.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition writing through a foreign callee pointer` | TIMEOUT — `a loop transition writing through a foreign callee pointer in jumpshot_probe:   %4 = inttoptr i64 %add to ptr, !dbg !4911` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--firmware--google--gsmi.ko-ldv_main0_sequence_infinite_withcheck_stateful` | UNKNOWN — `base returned UNKNOWN: unsupported: inline asm that may write memory` | TIMEOUT — `base case still running` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-pv951.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--rtc--rtc-mc13xxx.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-npgtech.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--misc--cytherm.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--hid--hid-chicony.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition writing through a foreign callee pointer` | TIMEOUT — `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2584` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-budget-ci-old.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-it913x-v1.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--scsi--iscsi_boot_sysfs.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: __vereda_unknown_target.2` | TIMEOUT — `k-induction with an external call in the loop: free` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--gpu--drm--i2c--sil164.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `k-induction with an external call in the loop: free` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--input--misc--mpu3050.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--hid--hid-gyration.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition writing through a foreign callee pointer` | TIMEOUT — `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2650` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--dvb--frontends--dib3000mc.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `base case still running` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-budget-ci-old.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--regulator--wm831x-isink.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--keyboard--newtonkbd.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--misc--tifm_core.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `base case still running` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--rtc--rtc-m41t93.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with allocation in the loop or its calls` | TIMEOUT — `k-induction with allocation in the loop or its calls: m41t93_set_reg: buf` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--net--wireless--airo_cs.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--rtc--rtc-ds3232.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--net--wireless--orinoco--orinoco_tmd.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-pinnacle-color.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--w1--masters--ds2490.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--scsi--qlogicfas408.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `k-induction with allocation in the loop or its calls: ql_pcmd: __cil_tmp114` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--input--keyboard--newtonkbd.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-kworld-plus-tv-analog.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--serial--iuu_phoenix.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `base case still running` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--misc--atlas_btns.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--watchdog--sc520_wdt.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition mapping a foreign instruction root` | TIMEOUT — `a loop write whose base may be null or outside the program` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--hid--hid-primax.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: __vereda_unknown_target.1` | TIMEOUT — `k-induction through recursion` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--net--wireless--airo_cs.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--power--wm831x_backup.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-gadmei-rm008z.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--misc--isl29020.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-avermedia-cardbus.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--usb--misc--cytherm.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--staging--iio--dds--ad5930.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--otg--nop-usb-xceiv.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--mtd--mtdblock_ro.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--regulator--gpio-regulator.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--input--mouse--gpio_mouse.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-lme2510.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--misc--pcspkr.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--net--wireless--wl1251--wl1251_spi.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with allocation in the loop or its calls` | TIMEOUT — `k-induction with allocation in the loop or its calls: wl1251_spi_read: t` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--serial--siemens_mpi.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-dntv-live-dvbt-pro.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--common--tuners--mt2266.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: free` | TIMEOUT — `k-induction with an external call in the loop: free` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--regulator--wm8400-regulator.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--video--vfb.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--staging--speakup--speakup_bns.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--hid--hid-tivo.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `a loop transition writing through a foreign callee pointer` | TIMEOUT — `a loop transition writing through a foreign callee pointer in hid_map_usage:   %4 = inttoptr i64 %add1 to ptr, !dbg !2594` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--joystick--zhenhua.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--usb--serial--cp210x.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--video--vfb.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-cinergy.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--hid--hid-waltop.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--input--touchscreen--dynapro.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: calloc` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--rc--keymaps--rc-hauppauge.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-snapstream-firefly.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--net--wireless--orinoco--orinoco_pci.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--uwb--i1480--i1480-est.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--staging--phison--phison.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with allocation in the loop or its calls` | TIMEOUT — `k-induction with allocation in the loop or its calls: phison_init_one: info` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--tty--serial--altera_uart.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with allocation in the loop or its calls` | TIMEOUT — `k-induction with allocation in the loop or its calls: altera_uart_startup: __cil_tmp29` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--mtd--tests--mtd_pagetest.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--rc--keymaps--rc-digittrade.ko-ldv_main0_sequence_infinite_withcheck_stateful` | SUCCESSFUL | SUCCESSFUL |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--leds--leds-pca9633.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--media--video--gspca--gspca_jl2005bcd.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with allocation in the loop or its calls` | TIMEOUT — `k-induction with allocation in the loop or its calls: jl2005c_get_firmware_id: regs_to_read` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--touchscreen--cyttsp_spi.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `k-induction with allocation in the loop or its calls: cyttsp_spi_xfer: msg` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--staging--comedi--drivers--comedi_parport.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `base case still running` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--w1--slaves--w1_ds2781.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--i2c--busses--i2c-tiny-usb.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `base case still running` | TIMEOUT — `k-induction with an external call in the loop: calloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--rtc--rtc-pcf2123.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with allocation in the loop or its calls` | TIMEOUT — `k-induction with allocation in the loop or its calls: pcf2123_rtc_set_time: txbuf` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--rtc--rtc-pcap.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--leds--leds-regulator.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--input--misc--pcap_keys.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |
| `43_1a_cilled_ok_nondet_linux-43_1a-drivers--usb--serial--cp210x.ko-ldv_main0_sequence_infinite_withcheck_stateful` | TIMEOUT — `k-induction with an external call in the loop: malloc` | TIMEOUT — `k-induction with an external call in the loop: malloc` |

Follow-up issues: #1440 and #1108 (allocation and release in the step, which block 50 of the 70 unanswered tasks), #1591 for the remaining foreign write footprints (6 tasks).
