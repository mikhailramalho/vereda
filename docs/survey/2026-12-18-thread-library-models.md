# Argument-memory library models in threaded programs

The old debug-information gate refused `time` before walking its body. Main
returned UNKNOWN on trylock_rc/no-data-race and all three properties of
trylock_nr (no-data-race, no-overflow, valid-memsafety).

Admission now checks the linked body and its transitive direct callees. It
accepts locals, arguments and recursively immutable constant data, nondeterministic
register results, assumptions, LLVM intrinsics and the existing property-check
operations. Mutable globals, aliases, function-pointer calls, unlinked bodies
and other external operations fail closed. This is an admission check, not an
atomic summary: the existing walker still checks every entered instruction and
emits SC events for shared loads and stores. Intrinsics remain subject to the
walker's existing support checks. No library semantics or nondeterministic time
constraints were changed.

`time(NULL)` has no memory access; `time(&shared)` writes through its argument.
The new regressions cover both widths, racing writes and writes ordered by join.
The safe twin also checks memory safety and overflow instrumentation.

## Model inventory

The following inventory applies the admission check to the combined model
IR (the 32-bit and 64-bit inventories agree). Internal helpers are included so transitive refusal reasons are visible.
The existing synchronization, allocation, byte-transfer and special walker
handlers retain their prior admission rules; “refuse” below refers specifically
to the new ordinary-body route. Passing admission does not promise that every
possible argument avoids other unsupported instructions or resource bounds.

### Admit: argument/local/immutable memory only

`bytes`, `terminated`, `strerror_r`, `cabs`, `cabsf`, `cabsl`, `carg`, `cargf`, `cargl`, `tolower`, `toupper`, `isalnum`, `isalpha`, `isblank`, `iscntrl`, `isdigit`, `isgraph`, `islower`, `isprint`, `ispunct`, `isspace`, `isupper`, `isxdigit`, `time`, `timespec_get`, `asctime_r`, `days_from_civil`, `ntohl`, `ntohs`, `htonl`, `htons`, `isnan`, `isinf`, `isfinite`, `signbit`, `__isnan`, `__isnanf`, `__isinf`, `__isinff`, `__signbit`, `__signbitf`, `__fpclassify`, `__fpclassifyf`, `__fpclassifyl`, `atan`, `atanf`, `atanl`, `atan2`, `atan2f`, `atan2l`, `asin`, `asinf`, `asinl`, `acos`, `acosf`, `libm_float_result`, `acosl`, `frexp`, `frexpf`, `frexpl`, `ilogb`, `ilogbf`, `ilogbl`, `logb`, `logbf`, `logbl`, `scalbn`, `scalbnf`, `scalbnl`, `ldexp`, `ldexpf`, `ldexpl`, `scalbln`, `scalblnf`, `scalblnl`, `remquo`, `remquof`, `remquol`, `remainder`, `remainderf`, `remainderl`, `nextafter`, `stepd`, `nextafterf`, `stepf`, `nextafterl`, `stepl`, `nexttoward`, `nexttowardf`, `nexttowardl`, `cbrt`, `cbrtf`, `cbrtl`, `hypot`, `hypotf`, `hypotl`, `pow`, `between`, `powf`, `powl`, `betweenl`, `fdim`, `nan`, `lround`, `expf`, `expm1f`, `expm1_d`, `expm1_core`, `exp_d`, `logf`, `logfInvc`, `logfLogc`, `logf_result`, `log1pf`, `log1p_d`, `log_tail`, `tanhf`, `atanhf`, `erff`, `erf_d`, `sin`, `ksin`, `rem_pio2`, `quadrant`, `kcos`, `cos`, `sinf`, `reduce_pio2f`, `cosf`, `wide_length`, `wide_bytes`, `locale_text`, `__rust_no_alloc_shim_is_unstable_v2`, `freopen`, `freopen64`, `puts`, `fputs`, `perror`, `srand`, `rand`, `div`, `ldiv`, `lldiv`, `imaxdiv`, `imaxabs`, `atoi`, `atoi_helper`, `atol`, `atoll`, `digit`, `strtofp`, `fp_scale_f`, `fp_word`, `fp_scale_d`, `fp_scale_l`, `memcpy`, `memmove`, `memset`, `strlen`, `strnlen`, `strcmp`, `strncmp`, `strcpy`, `stpcpy`, `strncpy`, `stpncpy`, `strcat`, `strncat`, `strchr`, `strrchr`, `strspn`, `strcspn`, `strpbrk`, `memcmp`, `bcmp`, `memchr`, `strstr`, `wcslen`, `wcscpy`, `wmemchr`, `wmemset`, `wmemcmp`, `wcschr`, `wcsrchr`, `wcscmp`, `index`, `rindex`, `bzero`, `bcopy`, `memccpy`, `strcasecmp`, `strncasecmp`, `c_locale_name`, `strerror`, `strtok_r`, `strsep`, `strlcpy`, `strlcat`, `checked_wcsnlen`.

### Refuse: 

`bsearch`.

### Refuse: external call __VERIFIER_nondet_int

`glob`.

### Refuse: external call __vereda_c_locale

`wide_string`.

### Refuse: external call __vereda_check_memory_extent

`wcpncpy`, `wcsncpy`, `wmemcpy`, `wmemmove`, `wcslcpy`, `wcslcat`.

### Refuse: external call __vereda_havoc

`fmemopen`, `getenv`.

### Refuse: external call __vereda_input_memory

`input_bytes`.

### Refuse: external call __vereda_input_unsupported

`recv`, `recvfrom`.

### Refuse: external call __vereda_mutex_init

`pthread_mutex_init`.

### Refuse: external call __vereda_object_size

`string`, `pclose`.

### Refuse: external call __vereda_sync_cond_check

`pthread_cond_wait`.

### Refuse: external call __vereda_sync_cond_timeout

`pthread_cond_timedwait`.

### Refuse: external call __vereda_threaded

`pthread_once`, `pthread_barrier_init`, `pthread_barrier_wait`, `pthread_barrier_destroy`.

### Refuse: external call abort

`__vsnprintf_chk`, `__snprintf_chk`, `__chk_fail`, `__strlcpy_chk`, `__strlcat_chk`, `__wcslcpy_chk`, `__wcslcat_chk`, `__memset_chk`, `__memcpy_chk`, `__memmove_chk`, `__mempcpy_chk`, `__strcpy_chk`, `__stpcpy_chk`, `__strncpy_chk`, `__stpncpy_chk`, `__strncat_chk`, `__strcat_chk`, `__wmemcpy_chk`, `__wmemmove_chk`, `__wmempcpy_chk`, `__wmemset_chk`, `__wcpcpy_chk`, `__wcscpy_chk`, `__wcsncpy_chk`, `__wcpncpy_chk`, `__wcsncat_chk`, `__wcscat_chk`.

### Refuse: external call calloc

`__rust_alloc_zeroed`.

### Refuse: external call free

`__rust_dealloc`, `globfree`, `freeaddrinfo`.

### Refuse: external call ioctl

`__vereda_ioctl`.

### Refuse: external call llvm.stacksave.p0

`qsort`.

### Refuse: external call malloc

`vasprintf`, `allocation_fails`, `asprintf`, `__vasprintf_chk`, `__asprintf_chk`, `__rust_alloc`, `__rust_realloc`, `fopen`, `stream`, `fdopen`, `tmpfile`, `popen`, `fopen64`, `tmpfile64`, `memstream_alloc`, `memstream_sync`, `realloc`, `getaddrinfo`, `memalign`, `strdup`, `strndup`, `wcsdup`, `__strdup`.

### Refuse: mutable or externally initialized global __ctype_b_loc.table

`__ctype_b_loc`.

### Refuse: mutable or externally initialized global __ctype_tolower_loc.table

`__ctype_tolower_loc`.

### Refuse: mutable or externally initialized global __ctype_toupper_loc.table

`__ctype_toupper_loc`.

### Refuse: mutable or externally initialized global __vereda_errno

`inet_ntop`, `strftime`, `__xpg_strerror_r`, `gethostname`, `getlogin_r`, `ttyname_r`, `confstr`, `read`, `input`, `__errno_location`, `gettimeofday`, `clock_gettime`, `gmtime_r`, `breakdown`, `gmtime`, `timegm`, `ctime_r`, `ctime`, `vsnprintf`, `result`, `vsprintf`, `sprintf`, `snprintf`, `__vsprintf_chk`, `__sprintf_chk`, `getdelim`, `getline`, `fgets`, `readv`, `open`, `opened`, `open64`, `close`, `write`, `munmap`, `tempnam`, `reallocarray`, `realpath`, `getcwd`, `canonicalize_file_name`, `get_current_dir_name`, `scandir`, `aligned_alloc`, `posix_memalign`, `valloc`, `strtol`, `strto`, `strtoul`, `strtoll`, `strtoull`, `__strtoul_internal`, `mkstemp`, `tempname`, `mkostemp`, `mkstemps`, `mkostemps`, `mkdtemp`, `mktemp`, `tmpnam_r`, `tmpnam`.

### Refuse: mutable or externally initialized global __vereda_log_mask

`setlogmask`.

### Refuse: mutable or externally initialized global __vereda_rounding

`fegetround`, `fesetround`, `difftime`, `lrint`, `strtof`, `strtod`, `strtold`, `__strtof_internal`, `__strtod_internal`, `__strtold_internal`.

### Refuse: mutable or externally initialized global asctime_buf

`asctime`.

### Refuse: mutable or externally initialized global atexit_count

`atexit`, `__vereda_atexit_run`.

### Refuse: mutable or externally initialized global c_collation

`setlocale`, `strcoll`, `strxfrm`.

### Refuse: mutable or externally initialized global memstream

`open_memstream`, `open_wmemstream`, `fflush`, `fclose`.

### Refuse: mutable or externally initialized global memstream_buf

`memstream_finish`.

### Refuse: mutable or externally initialized global saved_argument

`getopt`, `options`, `__posix_getopt`, `getopt_long`, `getopt_long_only`.

### Refuse: mutable or externally initialized global strtok.save

`strtok`.

## Measurements

All runs use incremental BMC and k-induction with a 120-second bound, unless
noted otherwise. Main refuses all four issue task/property pairs at `time`.
The change finds the expected race in trylock_rc. All three trylock_nr properties
advance into bounded SC exploration, but exhaust the time allowance while
increasing loop bounds; no TRUE verdict is claimed for them.

The ten new regression runs pass. Main returns UNKNOWN for the six
no-data-race runs and the two valid-memsafety runs; its two no-overflow runs
already return SUCCESSFUL. Native ASan+UBSan builds of the two defined sources
exit zero without diagnostics. The racing source has undefined behaviour, so
its native exit status says nothing about the race. The thread, pthread, race
and model tests (378 runs) pass.

## Concurrency sample

A grep of the tasks in both *Concurrency*.set files gave a sample of 17 unique task/property pairs (34 baseline/head invocations),
below the 40-pair cap. Each pair uses the first YAML property, no-data-race,
and its declared width, with a 120-second limit. Grep also matches declarations
in preprocessed input; the refusal logs, rather than the grep label, identify
which model the walk actually reaches. Only the two time cases encountered the
specific library-model gate. The Main column of the other rows came from an older binary: on main
bf180b608 sigma and list_entry_rc already give their expected verdicts.
Only the two time tasks change because of this admission check. All conclusive head verdicts
agree with their YAML expectations.

| Task | Expected | Main | Changed |
|---|---|---|---|
| `goblint-regression/04-mutex_35-trylock_rc` | FALSE | UNKNOWN: time | FAILED |
| `goblint-regression/04-mutex_36-trylock_nr` | TRUE | UNKNOWN: time | No verdict (120s limit) |
| `goblint-regression/06-symbeq_14-list_entry_rc` | TRUE | UNKNOWN: other domain refusal | SUCCESSFUL |
| `goblint-regression/06-symbeq_15-list_entry_nr` | TRUE | UNKNOWN: other domain refusal | SUCCESSFUL |
| `goblint-regression/09-regions_05-ptra_rc` | FALSE | FAILED | FAILED |
| `pthread/bigshot_p` | FALSE | FAILED | FAILED |
| `pthread/bigshot_s` | TRUE | SUCCESSFUL | SUCCESSFUL |
| `pthread/bigshot_s2` | FALSE | FAILED | FAILED |
| `ldv-linux-3.14-races/linux-3.14--drivers--media--platform--marvell-ccic--cafe_ccic-v4l2-uninit.ko.cil-1` | FALSE | UNKNOWN: other domain refusal | UNKNOWN: other domain refusal |
| `ldv-linux-3.14-races/linux-3.14--drivers--media--platform--marvell-ccic--cafe_ccic-v4l2-uninit.ko.cil-2` | FALSE | UNKNOWN: other domain refusal | UNKNOWN: other domain refusal |
| `goblint-regression/09-regions_06-ptra_nr` | TRUE | SUCCESSFUL | SUCCESSFUL |
| `goblint-regression/09-regions_16-arrayloop_rc` | FALSE | No verdict (120s limit) | FAILED |
| `goblint-regression/02-base_24-malloc_races` | FALSE | FAILED | FAILED |
| `goblint-regression/13-privatized_04-priv_multi_true` | TRUE | No verdict (120s limit) | No verdict (120s limit) |
| `goblint-regression/09-regions_17-arrayloop_nr` | TRUE | No verdict (120s limit) | No verdict (120s limit) |
| `goblint-regression/28-race_reach_78-equ_racing` | FALSE | No verdict (120s limit) | No verdict (120s limit) |
| `pthread/sigma` | FALSE | UNKNOWN: other domain refusal | FAILED |

Follow-up issues: none
