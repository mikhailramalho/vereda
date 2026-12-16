# Source-bounded sscanf fields (#1531)

The exact scanner from #1929 at `cca6b3aed` already reports FALSE_DEREF
for the issue's literal example and a terminated 12-byte symbolic input.
With 48 symbolic bytes and a final zero it reports TRUE. The symbolic
cursor limit of 32 bytes selected the fallback, which checked one byte
and forgot the destination without checking the length of the field.

Scan each narrow field at successive fixed source offsets. Start at the
shared cursor and stop on whitespace for %s, a scanset mismatch for %[,
an exhausted field width or the source terminator. A successful assignment
checks the matched length plus a zero against the remaining destination,
copies the matching range and appends the zero. A %c conversion copies
only the matched bytes. Suppressed and failed assignments do not write.

Formats with narrow fields and %n can now use the 4096-byte string-read
domain even when bytes are symbolic. Integer parsing retains its smaller
symbolic limit. If the fallback cannot establish an unbounded field's
length, the access check is incomplete. Mixed floating-point fields
remain tracked in #1964.

The 48, 128 and 1024-byte symbolic inputs all give FALSE_DEREF locally.
The two imported FUTURE cases named in #1531 retain their safe verdicts.
The VLA case writes two characters and a zero into three remaining
bytes. The other writes one character and a zero at offset one of a
300-byte array. Both assertions check the untouched first byte.

Follow-up issues: #1964.
