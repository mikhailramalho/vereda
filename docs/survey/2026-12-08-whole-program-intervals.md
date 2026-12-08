# Whole-program interval candidates (#1129)

Intervals start at the driver's entry function with constant global initializers.
Calls pass integer arguments and cells; returns carry integer results and cells.
A module-wide map now holds one joined input and one last summary per function.
A call reuses the summary when its seed is contained in the joined input.
Otherwise the seed is joined and the function is analysed again.
Two input growths are joined exactly. Later growth uses the existing threshold
widening, so inputs converge without a work cap. Global cell eligibility is
computed once for the module. Each function's last analysis supplies its header
candidates. The per-call cache and the final per-header context join are gone.
This removes the multiplication of analyses down the call tree.

Recursion suppresses interval candidates. Unsupported calls forget cells when
they may write global memory. Escaping, aggregate, partial and atomic cells
remain outside the domain. Recurrences and the walker's checks are unchanged.

The imported ESBMC files are untouched apart from the existing CORE promotion.
The true case still proves at bound 1 and the false case still fails.
New safe/false C tests exercise function-input growth and widening, at -m32 and
-m64. Both ran natively with 64-bit ASan and UBSan: one normal return, one
intended assertion failure, no sanitizer reports. The installed clang has no
32-bit ASan libraries. Earlier context, cell-flow and candidate-drop tests remain.
The vereda suite had 3378 passed and 3 skipped, with no failures. The
k-induction subset had 110 passed and 28 skipped. All 21 targeted checks passed.

Measurements used CPUs 60-69 with no other owned verifier jobs running.
Base is /home/mgadelha/tools/vereda/build/vereda, commit 85e207ae.
For cx88, clang used -g -O0 -Xclang -disable-O0-optnone -w -m64.
Input: ldv-commit-tester/m0_drivers-media-video-cx88-cx88-dvb-ko--32_7a--d47b389-1.i.
Both binaries ran --k-induction --max-k-step 0, three times each.
Base wall times were 0.1818, 0.1765, 0.1742 s; new times were
0.1085, 0.1038, 0.1055 s. Medians were 0.1765 and 0.1055 s.

The supplied big/*.bc files also ran three times per binary, with the same flags.
Median base/new wall seconds: 4.bc 0.1772/0.1043; 5.bc 0.1578/0.1661;
7.bc 0.0427/0.0650; 8.bc 0.0422/0.0599; 11.bc 0.4918/0.3550;
13.bc 0.0483/0.1216; 14.bc 0.0491/0.1755.
9.bc and 10.bc hit the external 60 s limit on both builds in all three runs.
The model libraries have no main; both builds exit 6 on them.

The same 120 product-lines tasks, 60 s and two at a time, used --property
unreach-call --k-induction --max-k-step 3. Results remain 80 TRUE and 40 UNKNOWN,
with no verdict changes from the previous per-context producer and no wrong answers.

Problem09's 9.bc and 10.bc also time out on main without --k-induction, so the
interval analysis is not their cost.

Follow-up issues: #1133 (recursion), #1134 (loops entered from several call
sites), #1100 (aliased cells).
