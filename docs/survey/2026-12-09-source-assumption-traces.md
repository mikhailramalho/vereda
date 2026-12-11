# Source assumptions in text counterexamples

The printer handled assumptions before its library filter and printed their
locations on a second line. Locationless assumptions from C models therefore
appeared as blank blocks naming functions such as rand.

Source assumptions now use `Assumption file ... function ... thread 0`,
followed by their condition. Assumptions with no source file or line are
hidden, including locationless model assumptions under
`--show-library-states`. The existing Rust-library path filter also applies
to assumptions; that flag still restores sourced Rust-library assumptions.
A user-defined rand remains visible. Trace recording, checks, model code and
YAML witness generation are unchanged.

All 98 relevant trace, text and witness configurations pass. Five new
32/64-bit configurations fail only their text expectations on the exact
main baseline; both binaries report FAILED for all five. Controls cover the
library flag, a user-defined rand, and the library/libraryish path boundary.
