# LG V30 Venus bring-up

The old kernel's manual probe on 2026-11-29 reset the H930DS. The previous
boot ID was `1222b824-6e53-4b7f-a11f-981f9f72c737`; ADB disappeared at
20:42:23 Europe/Minsk, about six seconds after the probe began. The phone
subsequently booted normally with ID `2f62e98a-64c1-41c3-9d77-1129cc427027`.
Host logs were saved; `/sys/fs/pstore` was empty. This was a deliberate Venus
experiment, not evidence identifying the unrelated intermittent reboots.

At normal boot the old Android init loaded Venus before vendor was mounted,
so firmware lookup failed with ENOENT. The module remained loaded without
a bound device. Merely moving that load later would expose the reset during
every boot; it is not a sufficient fix.

## Source changes

Ported from ShapeShifter499/linux-lg-v30-joan, `joan/latest-clean-test`, commit
`0f643b34c44af41f7d8e97de4c49061744b08c6b`:

- Six core clocks including mnoc_ahb/noc_axi, both subcore clocks, and three
  power domains for MSM8998, matching this board's existing DT resources.
- Clear Venus 3XX wrapper clock gating before accessing VBIF registers.
- Preserve the donor's wrapper 3.43 restore handshake using the current
  qcom_pas API. No additional protected-memory ranges are configured.
- Hold the 3XX core powered until unbind; repeated power-collapse/resume is
  not validated. This can increase power consumption while bound.
- Bandwidth votes, bounded firmware-error recovery, real DMA-backed EOS
  buffers, larger compressed-input buffers, decoder drain/seek correction,
  frame-rate query, and the HFI 3XX H.264 transform property.

The donor's experimental direct-reset override, early-presets and clock-rate
module parameters were not imported. This kernel's normal interconnect
handling remains in place. Existing MMCC HW_CTRL_TRIGGER support and board
clock/power-domain declarations already match the donor requirements.

## Validation and next step

Only a narrow make dry run was performed for seven Venus objects. No compiler
was invoked, no modules/images were produced, and this port has not booted.
Checkpatch and whitespace checks pass. Source review and a dry run do not
prove compilation or runtime behavior.

The device tree removes Venus from automatic module loading and exposes a
volatile `vendor.joan.venus.enable=1` trigger. After an explicitly authorized
normal build/install, capture logs and use that trigger once. Check for bound
`cc00000.video-codec`, Venus encoder/decoder V4L2 nodes, and a responsive phone
before codec tests. A reboot clears the trigger. Do not re-probe the old
unfixed kernel merely to reproduce the reset again.

The optional Android Codec2 integration is documented in
`device/lge/joan/media/venus/README.md`. Validate short AVC decode and encode,
EOS, repeated sessions, seek/drain and suspend before enabling it by default.
