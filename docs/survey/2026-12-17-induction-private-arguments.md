# Callee stack objects in the inductive step

The heap part of #1108 landed in #1798. Header havoc records allocation
sites and gives old generations symbolic sizes, invalidates heap liveness
on allocation or release and keeps an independent historical leak claim.
The walker must discharge a coverage check before relying on an old
generation's identity. A local created in a callee and destroyed before
return needs no such header object if neither its address nor its
provenance is observable after the call.

For static locals the capture proof now follows exact base arguments into
direct callees. It checks integer field offsets against the original
allocation, even in nested helpers. A local may contain its own address
or hold a pointer from another frame only when no load can export even a
byte of the stored pointer. The proof combines readers across aliases.
Passing an argument beyond the fixed parameters is harmless in a defined
variadic body with no variadic access or tail forwarding. A declaration
alone cannot establish that fact.

On both data models the new positive regression changes from UNKNOWN
through bound three to an induction proof at one. Reading a byte of a
self-link through another argument or exporting a variadic pointer still
blocks induction. The release control kinduction_check_lifetime_false
remains UNKNOWN through bound three on both builds and both data models.

## DeviceDriversLinux64

The earlier run at 49d1f9767 and its repeat differ on gpio-mc33880.
The first stopped at spi_write's local t. Invariant global loads already
prove the repeat and both comparison builds, so it is a separate control.
The group below consists of the 38 repeat logs with the stack allocation
diagnostic. Of those, 31 expect TRUE and seven expect FALSE. The original
run recorded 32 timeouts, four memory limits and two UNKNOWNs. The repeat
recorded 36 timeouts and two UNKNOWNs.

The comparison used f4d4589e0 and the change on SV-Benchmarks eb5dbd4c217,
unreach-call, 64-bit incremental BMC with k-induction, a 60 second wall
limit and an 8 GiB address space limit per task.

| Group | Base | Change |
| --- | --- | --- |
| 31 expected TRUE | 29 timeouts, 2 UNKNOWN | 4 TRUE, 25 timeouts, 2 UNKNOWN |
| 7 expected FALSE | 7 timeouts | 7 timeouts |

The four new proofs at bound one are pata_netcell, phison, rtc-ds1672
and rtc-em3027. A stack allocation refusal appears in 36 base logs and
14 changed logs. This diagnostic count includes tasks with multiple
attempts. A timeout may precede the diagnostic. Thirteen changed logs
reach a historical allocation check, including adxl34x-spi and the three
DDS drivers ad9852, ad9910 and ad9951. All four still time out. The two
speakup_soft tasks retain UNKNOWN for buffered formatting.

paride--pt also times out. Its first blocker was mf in pt_identify.
The variadic callee ignores this argument. The new proof also follows
the mtop local in pt_ioctl through a helper that queries its size.
A separate 60 second repeat reached the historical allocation diagnostic
at bound one after a 33 second step walk.

## Interaction with historical heap coverage

A separate experiment combined this change with the concurrent #1734
patch on 15 tasks selected for historical allocation diagnostics or
SPI calls. Nine proved at bound one, and six timed out. The nine were
adxl34x-spi, ad9852, ad9910, ad9951, ide-pnp, orinoco_plx, rtc-m41t93,
rtc-m41t94 and rtc-r9701. Each timed out with either patch alone under
the same limits. These nine joint results are excluded from the four
standalone gains.

Follow-up issues: #1734
