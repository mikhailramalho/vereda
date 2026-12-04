# Model wide string copies

On ebbd4b6d the safe wide-copy test reports FAILED: both wcscpy and wcsncpy
lack a body. The new models copy whole wide characters. The bounded copy
reads at most its count and pads only the remaining destination elements.

The positive test checks both return pointers, the full-width character
values, and the destination boundary for early termination, padding and
truncation. Running both branches against the native C library confirmed
the expected values. The negative test fails only when its second source
character is nonzero. The verifier now reports SUCCESSFUL and FAILED,
respectively, and the IR shows calls to both model definitions.

The imported esbmc/wchar_model fixture now reaches its mbsinit assertion.
That function still has no model.

Follow-up issues: #13.
