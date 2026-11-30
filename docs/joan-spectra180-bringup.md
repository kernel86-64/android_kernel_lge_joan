# Spectra 180 / VFE 4.8 bring-up

Status 2026-11-30: real color NV12 captures and the Android camera path
work on IMX351. The installed #43 kernel was tested with a replacement
CAMSS module carrying the fixes below; matching userspace was loaded via
RAM-only overlays. Aperture preview, JPEGs and a playable 1080p H.264/AAC
video have been checked. The source device tree now includes the rebuilt
six-file libcamera bundle and selects color PIX for the next normal build.
Other sensors retain RDI/SoftISP. Full-size PIX input and short 4K/high-FPS
capture tests now work; stock image quality and recording throughput remain
unfinished. See the latest validation section below.

## Baseline and opt-in

Normal MSM8998 resources register three RDI lines on each VFE, without PIX.
`qcom_camss.vfe48_isp=0` (the default) keeps that topology. Values 1 and 2
clone VFE0's resource descriptor, adding PIX as its fourth logical line;
VFE1 and the RDI format tables are unchanged. This adds a video node, so
never identify channels by a fixed /dev/videoN or /dev/v4l-subdevN number.
The read-only parameter cannot change topology while the driver is bound.

Device builds default to `JOAN_SPECTRA180_TEST=color` (mode 2).
`mono` is the neutral-chroma diagnostic; `off` passes mode 0 for the old
RDI/SoftISP topology. The libcamera property `vendor.joan.camera.hw_isp=1`
selects the IMX351 PIX route when present. A missing PIX entity falls back
to RDI. The matching prebuilt userspace bundle is in the device tree.

## Implemented data path

- PIX accepts the four RAW10 Bayer orders at its sink, with bounds
  16..4656 by 4..3492, even dimensions. Full-size clocks use the CSI payload
  rate (link frequency, lane count, bits/sample), not the faster VT pixel
  clock including sensor blanking. NV12 allocation includes all Y+UV rows.
- CAMIF selects the Bayer order and counts one sample per pixel; the legacy
  packed-YUV path counts two. DEMUX uses the Bayer row patterns, period 1
  and unity Q10 channel gains.
- Demosaic uses non-directional startup settings, Q7 WB gains, zero offsets
  and zeroed interpolation/classifier words. Standard RED_BALANCE and
  BLUE_BALANCE controls (32..1024, unity 128) on the PIX subdevice update
  both stripes together and trigger PIX REG_UPDATE only while streaming.
  Stream serialization prevents register access while the clocks are off.
  Userspace applies IPA AWB gains here; this is not LG's complete tuning.
- Gamma bank 0 for G/B/R is filled through DMI with 512 identity entries
  each. A word packs a 14-bit base and its next-point delta. LUT clock
  override is saved/restored, DMI selection is cleared, and writes are
  ordered before module enables and CAMIF start.
- The RGB-to-YUV block uses full-range luma coefficients 77/150/29 in Q8.
  Mode 1 produces neutral Cb/Cr for a monochrome diagnostic. Mode 2 uses
  the fixed IMX351 preview chroma coefficients documented below.
- Only contiguous NV12 is advertised on the PIX video node. RAW sink
  formats have a separate table, so they cannot become PIX DMA formats.
  The existing encoder scaler/crop and two write masters are used. Output
  width was initially rounded to 16; the first capture was 2320x1744.
  The latest experimental Bayer change keeps even visible widths and uses
  aligned bytesperline for DMA; exact-width 2328 testing remains pending.
  NV12 crop positions and heights are kept even. Output metadata specifies full-range
  BT.601 and a linear transfer function, matching the identity gamma test.
- PIX and RDI streams cannot run together on the same experimental VFE0:
  shared processing state and UB partitioning have not been validated for
  that combination. Starting either returns EBUSY while the other runs.
  RDI remains usable when PIX is idle; VFE1 remains independent.

## DMA limit correction

The old gen1 code stored one global sizeimage, overwriting it for every
write master. Contiguous NV12 has one vb2 plane but two write masters:
reading plane_fmt[1].sizeimage yielded zero for UV. Subsequent IRQ buffer
updates could also use another master's extent. Extents are now stored per
WM and initialized from Y=stride*height and UV=plane_size-Y. Requeued ping
and pong addresses use that WM's own limit. Packed RAW behavior retains
its negotiated plane size. No buffer address outside the allocated plane
is intentionally permitted by this change.

## Fixed color coefficients

Source: LG US998 30b `/vendor/lib/libchromatix_imx351_preview.so`.
SHA-256: `bc3d251409e10b0bf7e1d36d9d5c94fa1ba1638014200ca648e52cb8a79f24f2`.
One self-contained color-conversion block starts at file offset `0xa3c8`:

| Field | Values |
| --- | --- |
| am / ap | 0.47 / 0.47 |
| bm / bp | -0.378 / -0.358 |
| cm / cp | 0.5 / 0.5 |
| dm / dp | -0.232 / -0.202 |
| Cb / Cr offset | 128 / 128 |
| luma v0 / v1 / v2 / offset | 0.299 / 0.587 / 0.114 / 0 |

The SDK 0309 color-conversion layout is eight floats in the order above,
two int16 chroma offsets, three float luma coefficients and an int16 luma
offset, padded to 52 bytes. Four consecutive blocks were checked against
that layout. Q8 rounding and signed 12-bit packing produce these nine
words at 0x7f4: `4d 96 1d 0 00780078 0f9f0fa4 00800080 0fc50fcc 00800080`.
Only numeric calibration/register facts were transferred, not reference
implementation code. This fixed block does not implement illuminant
selection, AWB, color correction, tone mapping or LG stock image quality.

## Reference material

Downstream driver:
https://github.com/LineageOS/android_kernel_lge_msm8998/tree/c022ed57679b432bff277eaca0a2366a72218925/drivers/media/platform/msm/camera_v2/isp

VFE48 reuses much of VFE47's platform/CAMIF machinery. Its downstream driver
accepts register commands prepared by userspace; it does not provide the
whole image-processing configuration by itself.

A separately pinned ISP48 reference is available at:
https://github.com/David112x/android-firmware-qti-sdm660/tree/b5e5bb9ed6c92442fd502b3e726d7c8024dc0763/LINUX/android/vendor/qcom/proprietary/mm-camera/mm-camera2/media-controller/modules/isp2

This is a reference for register facts, not code copied into the GPL driver.
Check the selected include variant: shared module names can have different
register addresses on different ISP generations. For example chroma_enhan40
uses 0x7f4 in include47, not the older include40 address 0x640.

LG US998 30b vendor contains demux48, demosaic48, black_level48,
color_correct46, gamma44, chroma_enhan40, color_xform_encoder46 and IMX351
chromatix variants including hfr_60/hfr_120/hfr_240. Analysis copies remain
outside the source tree. No proprietary reference source was added here.

## Register map under investigation

| Block | Address | Notes |
| --- | --- | --- |
| Lens/stats/color/zoom module enables | 0x40/0x44/0x48/0x4c | separate enable words |
| CORE_CFG | 0x50 | Bayer orders 0=RGGB, 1=GRBG, 2=BGGR, 3=GBRG |
| CAMIF frame/window | 0x484/0x488/0x48c | Bayer width in pixels, not YUV sample count |
| DEMUX | 0x560 | gains at 0x564/0x568; row patterns at 0x574/0x578 |
| DEMOSAIC config/WB | 0x6f8/0x6fc | WB and directional interpolation need valid parameters |
| DEMOSAIC coefficients/classifier | 0x71c/0x720 | tuning required |
| Color correction | 0x760 | matrix/offsets and fixed-point format |
| Gamma control | 0x798 | LUTs need DMI programming; not just a register write |
| RGB-to-YUV (chroma enhancement) | 0x7f4 | nine words, generation-specific |

Lens enable bits include DEMUX=2 and DEMOSAIC=10. Color enable bits include
color correction=1, gamma=3 and chroma enhancement=5. These facts alone are
not a safe startup configuration. Constants 0x560, 0x6f8/0x6fc/0x71c/0x720,
0x760 and 0x7f4 were also found as literals in the corresponding LG module
binaries; that is supporting evidence, not a register trace of a live ISP.

## Critical PIX register update fix

The inherited `CORE_CFG.COMPOSITE_REG_UPDATE_EN` (bit 4 at 0x50) prevented
individual PIX shadow-register updates. SOF/EOF continued at 30 FPS, but
there was no PIX REG_UPDATE acknowledgement and no DMA frame completion.
Disable this bit only for the experimental Bayer PIX path; leave legacy
behavior unchanged. This fix, together with per-WM extents, is necessary
for captures; exposing a PIX node and a successful STREAMON are insufficient.

The initial fault was isolated by bounded register reads/writes while VFE0
was powered. Subsequent four-frame color captures used the corrected test
module with no runtime MMIO workaround.

## Device checks

`device/lge/joan/camera/spectra180/test_capture.py` defaults to read-only
inspection. `--capture` checks the active driver's parameter and tools,
stops both camera services, discovers IMX351-to-PIX links and captures four
NV12 frames with a 20-second timeout. It saves/restores formats, selections,
links and sensor controls, and restores both services. Capture size must
match four negotiated sizeimage values; zero-byte/select-timeout results
are failures. Restore errors are also failures. `--test-pattern 2` tests
the sensor's color bars before returning to normal live capture.

Verified: four 2320x1744 contiguous NV12 frames (24,276,480 bytes), sensor
bars and real objects. Matching libcamera: 60 successful 1280x720 RGB
frames with metadata and approximately 30 sensor FPS. Android Aperture:
live preview, JPEGs and H.264/AAC 1920x1080 video. One 7.69-second clip had
198 video frames (25.8 average FPS) and decoded without errors. Video
encoding remains software; this does not validate sustained 1080p30.

Userspace uses a hardware-NV12 postprocessor instead of CPU Bayer demosaic.
It handles libcamera's split logical Y/UV views of one contiguous DMA buffer,
then uses libyuv for crop/scale and RGB output. Sparse YUV statistics feed
the existing AE/AWB IPA. Applied WB gains are removed from the sampled RGB
sums to avoid gain feedback. Driver gain reads during Aperture preview
confirmed non-unity R/B values. The full matching libcamera/IPA/proxy
bundle and source patches are preserved in the device tree.

## Full-size/high-FPS validation on 2026-11-30

Native matching test modules were compiled and loaded against installed #43.
Full-size PIX input 4656x3492 fits a 576-MHz VFE vote using CSI payload
528 Mpixels/s plus margin. The VT clock is 648 MHz and cannot be used as
an equivalent CSI/VFE pixel clock. `camss-video.c` bounds NV12 sizeimage
using its vertical Y+UV sampling factor, avoiding the old 4096-row cap.
Libcamera programs compose/crop in hardware and allocates CPU output on
the system heap, avoiding exhaustion of the 32-MB CMA heap.

60-frame native captures passed at 3840x2160 ~30.18 FPS, 2560x1440
~60.01 FPS, 1920x1080 ~120.63 FPS and 1280x720 ~240.11 FPS. Sensor
`video_fps=240 qhd60=1 hd240=1` enables the tested experimental set.
QHD60 uses an unbinned center crop; 720p240 uses a binned center crop and
660-MHz CSI link instead of the over-budget stock 846-MHz link.
Requested 1080p24/30/60 intervals were verified after adding VBLANK control.

The optional `full_fov60=1` replaces the normal 2328x1744 timing with a
full-field binned 60-FPS table derived from the stock 60-FPS PLL/HTS.
Exact-width 2328x1744 capture now passes; see the dated follow-up below.

Venus encoded synthetic frames through Android MediaCodec and real-camera
MP4s through a byte-buffer harness. Those real-camera averages were 20.6,
39.4, 76.2 and 102.7 FPS for 4K/QHD/1080p/720p; they do not establish
sustained 30/60/120/240 recording. See `docs/joan-venus-bringup.md`.

## Remaining work

Validate sustained requested FPS, the production Venus service and
Android high-speed sessions. Identity gamma,
black-level normalization, CCM/lens shading, image quality and AF need
further work. PIX/RDI concurrency and multi-camera operation are unvalidated.

The phone still runs the pre-branding 7.3.0+ #43 kernel; replacement test
modules match that release. Future full kernels use -k64 and require
rebuilding all corresponding modules. No userdata/FBE credentials changed.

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

## Independent NV12M memory planes

The experimental Bayer PIX node additionally exposes NV12M (fourcc NM12).
Two write masters use independent plane addresses, strides and DMA extents;
contiguous NV12 remains the preferred/default userspace format. This is
only exposed by the optional VFE48 Bayer ISP topology, not legacy YUV PIX.

Native module compilation passes. On installed #43, two-plane MMAP capture
returned four 2328x1744 frames: stride 2336, Y 4,073,984 bytes, UV 2,036,992
bytes per frame, total 24,443,904 bytes. Sensor color bars matched all
6,090,048 visible bytes of the first frame from contiguous NV12 (ignoring
row padding). Both captures completed and restored sensor/service state.
This validates separate zero-offset planes, not direct Surface capture: the
Android Surface's Y/UV gap and acquisition/completion still need integration.
No userspace capture data_offset input is assumed or added to videobuf2.
