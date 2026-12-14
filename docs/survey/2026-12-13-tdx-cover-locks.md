# Intel TDX cover tasks and the exclusive lock model

For #1801 the benchmark's own C lock helper makes success impossible.
The nightly discharged these tasks after the per-call change #1710.
The YAML disagreements alone give no reason to weaken the proof rule.

## Which results

BenchExec run 49053276111 used Vereda 596d31b9b with incremental BMC,
k-induction, LP64 and unreach-call. Report job 151020195700 records
sv-benchmarks eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26. This was also
GitLab main on review. I checked the local .i, .c, YAML and property
blobs against that commit. Each YAML names the .i and expects false.

Download the combined results from the Vereda repo in a scratch directory.
The following reads the two XML files directly.

```sh
gh api repos/mikhailramalho/vereda/actions/artifacts/16668660093/zip \
  >results.zip
python3 - <<'PY'
import bz2, zipfile, xml.etree.ElementTree as ET
with zipfile.ZipFile("results.zip") as z:
    for n in z.namelist():
        if "Intel-TDX-Module." not in n or not n.endswith(".xml.bz2"):
            continue
        for r in ET.fromstring(bz2.decompress(z.read(n))).findall("run"):
            d = {c.get("title"): c.get("value") for c in r}
            if d["category"] == "wrong" and d["status"] == "true":
                print(r.get("name").split("/")[-1])
PY
```

Shard artifacts 16662912006 and 16665043030 independently give 15 and
zero wrong rows, all TRUE. The combined archive also has 15 even counting
every wrong status across all sets with havoc_memory in the name. All 15
were TIMEOUT in the comparison run 48914314107 (artifact 16598422987).
I could not identify a sixteenth task. The issue example took 16.61 CPU
seconds in the nightly. Local c53ae6ea runs of that example and key_config
each hit a 180 s wall cap. They supply no verdict.

## Why the lock cannot succeed

Consider defined single-threaded execution of the supplied C. The following
functions have the same bodies across the 15 inputs, ignoring whitespace.
Line numbers refer to the invalid_input_hkid mr_finalize file below.

* At line 565, _lock_cmpxchg_16b(cmp, set, sem) stores and returns set on
  equality. Otherwise it returns the unchanged value at sem, different from
  cmp. With set equal to 1 and cmp different from 1, neither return can
  equal cmp.
* acquire_sharex_lock_hp_ex (723) tests exactly that equality for cmp 0
  and, on the host retry, 2. Promotion (798) tests it for 4 and 6.
  All use set 1. Promotion can also halt via tdx_report_error_and_halt,
  tdx_arch_fatal_error and ia32_ud2, which calls exit(0).
* check_lock_and_map_explicit_tdr forwards the exclusive request through
  check_lock_and_map_explicit_private_4k_hpa,
  check_and_lock_explicit_4k_private_hpa and
  check_and_lock_explicit_private_hpa. The latter checks alignment and
  address constraints, then calls non_shared_hpa_metadata_check_and_lock.
  This needs pamt_get_block and a zero return from pamt_walk (4386).
* In pamt_walk the 1 GB and 2 MB success exits require promotion when
  the requested lock is exclusive. The 4 KB case must acquire that lock
  directly. Earlier shared-lock failures also return errors. Cleanup keeps
  the failed status. The wrappers propagate it, adding operand ID 1 via
  api_error_with_operand_id. No returning error on this path is UINT64_MAX,
  so the addition cannot turn one into zero. The default invalid lock type
  branch cannot apply to these shared and exclusive constants.

## Why each cover requires success

The names below omit the tdh_ prefix and the common havoc_memory suffix.

* mng_addcx (4 entry tasks) needs state_pamt_metadata_is_valid. Its first
  TDR check requires zero, even before checking TDCX.
* mng_init (5 entry tasks) needs the same predicate with just the TDR
  check. mr_finalize (5 entry tasks) needs state_tdr_metadata_is_valid.
  Both require zero from the exclusive TDR check.
* In all 14, the expected case uses all_conditions_valid. Each invalid
  variant negates another conjunct and keeps the metadata requirement.
  assume_exit_if_not exits on false before main calls insert_cover_point.
* mng_key_config (one unconstrained exit_success task) has a different
  gate. The target itself calls check_lock_and_map_explicit_tdr with
  TDX_LOCK_EXCLUSIVE. Its nonzero result goes directly to EXIT and is
  returned. The wrapper writes that status into local_data->vmm_regs.rax.
  seam_call__exit_status_success requires zero in that same field before
  main calls insert_cover_point. get_local_data returns local_data_fv_ptr,
  assigned during setup. There is no reassignment in the target or
  intervening call between storing and testing the result.

I also checked direct calls in Clang 23 -O0 -fno-builtin LLVM IR for every
input. Only __VERIFIER_assert calls reach_error. Its only caller in
mr_finalize and key_config is insert_cover_point. In addcx the other
caller is movdir64b, and in init it is tdxfv_abst_msr_read. Neither occurs
in the transitive calls from setup or the precondition. The target and
teardown appear after the entry cover. There were no indirect calls.

## Apply the benchmark fix

The [patch generator](../../contrib/tdx-cmpxchg.py) changes the success
return to cmp_val, the value in memory before the exchange. Failure
still returns the unchanged memory value. The patch covers the 16-bit
C model in the generation header and all 776 preprocessed inputs that
embed it. The .c sources include the header. YAML verdicts stay intact.

Use a clean, disposable checkout of the revision above. Set repo to the
Vereda checkout and benchmarks to the SV-Benchmarks checkout, both as
absolute paths. Run these commands in a scratch directory.

```sh
python3 "$repo/contrib/tdx-cmpxchg.py" "$benchmarks" > tdx.diff
git -C "$benchmarks" apply --check "$PWD/tdx.diff"
git -C "$benchmarks" apply "$PWD/tdx.diff"
```

Clang 23.1.6 accepted all 776 patched inputs with -std=c11 -fsyntax-only.
The probe below gives FALSE_REACH on the patched input. Running the
generator again rejects the modified helper before emitting any patch.
Vereda never applies this change automatically.

## Reproduce without induction

Start with an unmodified checkout. Set sv to its c directory and repo
to a built Vereda checkout. The control below uses the patched input
from the previous section. Both runs use arbitrary lock words.

```sh
name=tdh_mr_finalize__invalid_input_hkid__cover_entry_havoc_memory
src=$sv/intel-tdx-module/$name.i
for f in lock.i control.i; do
  input=$src
  if [ "$f" = control.i ]; then
    input=$benchmarks/c/intel-tdx-module/$name.i
  fi
  sed 's/^int main()/int original_main()/' "$input" > "$f"
  cat >>"$f" <<'C'

extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  sharex_hp_lock_t x;
  x.raw = __VERIFIER_nondet_uint();
  if (!acquire_sharex_lock_hp_ex(&x, 0)) reach_error();
  x.raw = __VERIFIER_nondet_uint();
  if (!acquire_sharex_lock_hp_ex(&x, 1)) reach_error();
  x.raw = __VERIFIER_nondet_uint();
  if (!promote_sharex_lock_hp(&x)) reach_error();
  return 0;
}
C
  "$repo/vereda.py" --bin "$repo/build/vereda" -m64 --unwind 1 \
    --property-file "$sv/properties/unreach-call.prp" "$f" || echo "exit $?"
done
```

At c53ae6ea the lock probe passes and the control fails at host acquisition.
As an independent check I ran all 65,536 starting words natively at Clang
23.1.6 -O0 and -O2. I reset x.raw before each of the three calls, counted
zero results and redirected exit(0) to a longjmp to count halts and resume
at the next word. Both builds gave the following counts.

| Success return in helper | Host | Guest | Promotion | Halts |
| --- | ---: | ---: | ---: | ---: |
| set_val | 0 | 0 | 0 | 32771 |
| cmp_val | 2 | 1 | 2 | 32769 |

This isolates the contradiction. Changing the helper alone does not prove
that every other precondition is satisfiable. The benchmark model and
labels need review upstream. Vereda itself needs no change.

Follow-up issues: #1801.
