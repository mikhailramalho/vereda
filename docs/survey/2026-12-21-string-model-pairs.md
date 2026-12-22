# Paired string models

Local C macros keep narrow and wide models in step without introducing
new calls. Reverse search converts the needle before checking for zero.
Bounded copies count characters and retain wmemcpy's byte extent check.
Duplicates use the same size_t byte count for allocation and copying.

Against 4b0b214ee, the normal model pipeline at -m32 and -m64 produced
the same 83 signatures and 82 identical function bodies. Only strdup
changed, reusing the allocation's length plus one. An extra early-cse
pass for comparison made all 83 bodies identical. The build stays
unchanged. Eight positive fixtures at both widths passed on both builds.

Follow-up issues: none
