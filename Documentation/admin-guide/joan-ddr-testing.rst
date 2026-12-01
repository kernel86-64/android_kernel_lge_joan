MSM8998 / joan DDR transition diagnostics
========================================

Status
------

This is diagnostic instrumentation, not a verified fix for the 1804 MHz
transition failure. Normal operation retains the existing 1555000 kHz BIMC
request ceiling. No boot parameter or Android default enables the test.

The earlier donor report describes a hang when dropping from the 1804 MHz
step after sustained traffic. It does not establish that holding that step
is stable, or identify the failed firmware/voltage/timing operation.

On 2026-12-01, the running #43 kernel had unsynchronized BIMC providers and
INT_MAX initial votes because Venus had failed its early firmware load.
Retrying that already failed Venus probe hung the phone. The captured trace
contained no BIMC clock-change requests before that hang, so it must not be
reported as a reproduced 1804 MHz transition failure. Do not retry Venus as
part of this test. The Android tree now blocks early module autoload instead.

Observability without rebuilding
-------------------------------

The device tree provides tools/ddr/capture-rpm.py. It uses a private tracefs
instance and temporary AArch64 kprobes to capture interconnect clock requests,
all SMD RPM request headers, and their return values. Existing tracing
instances are preserved. It never writes frequency, voltage or ICC votes.
Host-side capture files survive a device reset.

An RPM request and a zero return code mean that firmware acknowledged the
request. They do not measure the physical DRAM clock or prove completion of
the hardware frequency transition. The resource 0x326b6c63 (MEM_CLK), ID 0,
is the BIMC clock request; state 0 is active and state 1 is sleep.

Controlled requests in a diagnostic kernel
------------------------------------------

The root-only parameter is::

    /sys/module/qnoc_msm8998/parameters/bimc_test_rates

It takes a single comma-separated active,sleep request pair in kHz. Supported
pairs are::

    0,0                  normal behavior, existing 1555 MHz ceiling
    1555000,1555000       fixed requests in both RPM states, baseline
    1804000,1804000       fixed high requests in both states
    1804000,1555000       high active request, lower sleep request

Other rates, mixed zero/nonzero values and sleep greater than active are
rejected. The pair is published with one 64-bit store on this AArch64 device.
The ICC provider samples it once during an ordinary ICC transaction; there
is no second writer to RPM and the provider's acknowledged-rate cache stays
in use. The parameter does not itself trigger a transaction. Record the
subsequent requests/returns before treating a configuration as applied.
Active/sleep messages still use the existing driver order, not an atomic
firmware transaction. A failure during entry must therefore be distinguished
from a later failure while requests are held constant.

Separate the experiments: baseline; entry into high/high; a sustained hold;
an explicit high/high to baseline transition; and active/sleep asymmetry.
Capture logs to the host before each change. Do not add high requests to the
boot command line. Do not automatically restore a lower request when a host
capture exits: that would silently perform the very transition under test.

Returning to 0,0 requires another ordinary ICC transaction before it affects
RPM. A reboot restores the default configuration, but reboot/shutdown itself
may involve clock transitions. A successful request trace alone must never
be labeled a successful DDR stability or memory-integrity test.

Validation on 2026-12-01
------------------------

Image.gz and the joan DTB compiled successfully with two build jobs, without
running Soong or building Android images. Diagnostic boot #44-k64 preserves
the installed modules' internal release 7.3.0+; k64 is in the build version.
The ordinary joan defconfig still uses -k64 for full builds with matching
rebuilt modules. The existing boot header, cmdline and ramdisk were preserved,
and full boot-partition readback was verified. Default 0,0 and rejection of
four invalid request pairs were verified on the phone.

Both a short paired-request cycle and a cycle with about 60 seconds of RAM
write traffic completed at 1804000/1804000 and returned to 1555000/1555000.
A separate test-only DTB disabled the already unbound Venus device; all seven
ICC providers then synchronized and initial INT_MAX votes disappeared. The
production DTS was not modified.

With graphics stopped to isolate GPU faults, a further 60-second high-request
hold returned to normal dynamic requests successfully. A 128-MiB known pattern
was then copied and checked with SHA-256 44 times at the high request, without
mismatches (256-MiB RAM working set, not a test of all physical RAM). All matched
BIMC requests in these captured cases returned zero. Dynamic requests reached
312500 kHz after returning to normal; these are requests, not measured clocks.

GPU hangs followed by a NULL-PC Oops occurred with graphics running, including
before any high request was enabled. A graphics-enabled dynamic test also
failed during its high hold, before its downshift. These failures must not
be labeled a demonstrated DDR downshift failure. Full-system stability at
1804 MHz, physical clock measurement and active/sleep asymmetry testing remain
open. The production 1555-MHz ceiling has not been removed and no DDR fix is
claimed. See the device tree's tools/ddr/kernel-results-20261201.json.
