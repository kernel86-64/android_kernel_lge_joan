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

## Runtime validation on 2026-11-30

All three native Venus modules compiled and loaded against installed #43.
The ported driver bound successfully and exposed encoder/decoder nodes.
Native V4L2 AVC encoding passed at 4K and lower sizes; output crop selection
removed padded 2176/736-line visible sizes.

Android Codec2 DMABUF testing exposed two additional requirements:
- Allocate at least QUERYBUF's capture-plane size, which can exceed G_FMT.
- Register all imported capture buffers before HFI LOAD_RESOURCES. Firmware
  explicitly reports 0x1011 if the declared and registered counts differ.
  `venc_queue_setup` now sets capture min_queued_buffers to the DMABUF pool
  size, while preserving MMAP startup behavior.

The exact diagnostic was: "The number of output buffers set should be same
as the number of buffers actually allocated!" Waiting for the full pool
removed that error. Codec2 uses system DMA heaps rather than the legacy ION
all-heaps mask that routes into the small TrustZone CMA heap. Allocation
failure now returns safely instead of dereferencing a null block.

A native Android AIDL/MediaCodec test encoded 60/60 frames plus EOS for
3840x2160@30, 2560x1440@60, 1920x1080@120 and 1280x720@240. A separate
camera/MediaCodec/muxer byte-buffer harness produced decoded H.264 MP4s:
150 frames at 4K (~20.6 FPS), 180 at QHD (~39.4), 240 at 1080p (~76.2),
and 480 at 720p (~102.7). There were capture drops; these are throughput
measurements of the copy-based harness, not validated recording targets.

The test used a RAM-only composite service under an already-declared
framework AIDL instance. That analysis harness is not part of production
sources. The normal vendor service package, sustained camera Surface throughput,
decoder, secure playback, suspend and repeated error recovery still need
validation. Keep the device's `JOAN_ENABLE_VENUS_CODEC2` opt-in disabled.
The HFI 3XX port holds the core powered while bound; power cost remains.

Device integration and the external/v4l2_codec2 patch are documented in
`device/lge/joan/media/venus/README.md`. No full Android build, partition
rewrite, wipe or FBE credential modification was performed for these tests.

## Recording follow-up, 2026-11-30

Exact 2328x1744 full-field NV12 capture now passes on device, with about
51-53 delivered FPS in the native 60-frame test. The requested sensor timing
is 60 FPS; this is not a measured sustained 60-FPS recording result.

Camera2 Surface input to Venus works in a RAM-only diagnostic service.
QHD60 produced a fully decoded MP4 at about 59.2 FPS. A short 720p240 run
reached about 220.8 FPS with a fully decoded MP4; subsequent runs were
slower (about 154-202 FPS). Stable 240-FPS recording is not established.
An earlier 1080p120 attempt ended in a spontaneous reboot before the file
was safely saved. Later MMAP tests completed all four sizes with fully decoded MP4s:
4K capture ~31.08, 1080p ~114.65, 2328x1744 ~59.25, QHD ~59.27 FPS.
These are short capture-rate measurements; whole-track rates include startup/drain.
The HAL now applies requested AE FPS ranges: middle packet rates verified
at 1080p24/30/60 and 4K30 were 24/30/60/29.99 FPS.

Codec2 patches keep the client frame rate fixed when explicitly requested,
synchronize DMA bitstream reads and optionally use a permanent V4L2 MMAP
output ring with small CPU-owned compressed packets. Earlier fast clips
with incoherent DMA output were corrupt and are not validation evidence.
The MSM8998 kernel votes the existing 533-MHz OPP for high encoding loads.
An opt-in LIBCAMERA_JOAN_PROFILE=1 aggregate profile attributes about 4 ms
per 720p frame to NV12 mapping, synchronization, copying and statistics.
Direct ISP capture into Surface buffers is the next experiment, not yet
implemented. No constrained high-speed sessions/batching are advertised.

Spontaneous resets remain unresolved; the latest resets have no captured
panic/pstore identifying their cause. The production vendor Codec2 service
still needs validation; the debug composite service is not shipped.
