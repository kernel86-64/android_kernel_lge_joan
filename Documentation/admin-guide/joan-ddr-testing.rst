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

Validation so far
-----------------

Only compiler syntax checks of msm8998.c and icc-rpm.c with the existing
AArch64 kernel command-line flags have passed. No object, module, kernel or
boot image was built for these changes. The test parameter has not yet been
run on the phone, and 1804 MHz has not been enabled by this work.
