# Grouping equal entries of a pointer table read

A read at an unknown offset of a bounded pointer table became a chain with one
test for each entry but the last, also where many entries hold the same
pointer. Adjacent equal entries were merged by the term builder; others were
not. The read now tests the offsets of each distinct pointer once, and the most
common pointer is the value left when no other offset holds. The offsets cover
the whole range of the index on the path, as before, so the value is the same.
Entries group only when object and address are both equal.

Size of the `--dump-smt-only` formula, and user instructions of a whole run
(front end included), before and after:

| program | bytes before | bytes after | instructions before | after |
|---|---|---|---|---|
| 24 entries, 2 pointers, one write | 9,647 | 2,148 | 0.27 G | 0.25 G |
| 64 entries, 4 pointers, 4 writes | 56,875 | 16,889 | 1.15 G | 0.81 G |
| the same, 6 writes | 82,903 | 22,945 | 2.86 G | 2.59 G |
| the same, 8 writes | 108,931 | 29,001 | 15.5 G | 10.6 G |

Tables read through an index that may leave the table, tables with an unset
entry, and tables written at an unknown index do not reach this code; their
formulas are unchanged.

Follow-up issues: none
