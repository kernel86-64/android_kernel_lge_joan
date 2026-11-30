# IMX351 stock video timing bring-up

Status: native matching modules and the rebuilt camera bundle were tested on
installed kernel #43 on 2026-11-30. High-FPS sensor modes remain opt-in.
See the dated validation section below for measured capture/recording rates.

## Timing correction

Update the PIXEL_RATE control's pinned range before assigning a mode's new
rate. Previously a full/binned transition could retain the old rate because
the new value was outside the old fixed range. SoftISP also needs a fresh
IPACameraSensorInfo on every configure; the matching userspace patches are in
`device/lge/joan/camera/libcamera-patches`.

## Stock tables

Source: LG US998 30b `/vendor/lib/libmmcamera_imx351.so`.
SHA-256: `f40e9e2364b2368f64302a6c121546af02b02a8e2a5f3cebc06905c1e62ec572`.
Offsets are file offsets of register arrays; each entry is address/value/delay,
encoded as little-endian uint16/uint16/uint32. All copied delays are zero.
The arrays in `drivers/media/i2c/imx351-video-modes.h` preserve the stock order
and values. The existing common/IQ initialization is retained.

| File offset | Sensor output | HTS | VTS | Pixel rate | CSI link | Timing FPS |
| --- | --- | --- | --- | --- | --- | --- |
| 0x671ac | 4656x2620 | 6032 | 2688 | 504 MHz | 510 MHz | 31.0842 |
| 0x78b1c | 2328x1312 | 3220 | 2600 | 504 MHz | 499.5 MHz | 60.2007 |
| 0x7e8ec | 2328x1312 | 3220 | 1384 | 537.6 MHz | 529.5 MHz | 120.6333 |
| 0x846bc | 2020x1136 | 2896 | 1208 | 840 MHz | 846 MHz | 240.1120 |

These rates are pixel_rate / (HTS * VTS), not measured delivery rates.
With the 24 MHz reference clock, the VT pixel rate is
24 MHz * 4 * PLL_VT_MPY / (PREPLL_VT_DIV * VT_SYS_DIV * VT_PIX_DIV).
CSI link frequency is 24 MHz * PLL_OP_MPY / (PREPLL_OP_DIV * OP_SYS_DIV * 2).
The 240 timing bins 2x2 and crops 154 binned pixels at the left, giving a
4040x2272 effective sensor window at (308,608). Other video windows use a
vertical crop of the native 4:3 sensor. Output video can be 16:9 without
changing the sensor's native aspect ratio.

## Opt-in

Built-in driver parameter `imx351.video_fps=0` is the default. It is read-only
while registered so enumeration and active state cannot change underneath
clients. Boot arguments 60, 120 or 240 enable the stock wide window and:

- 60: the 2328x1312 ~60 FPS timing.
- 120: the 2328x1312 ~120 FPS timing.
- 240: the ~120 FPS timing plus 2020x1136 ~240 FPS.

Only one 2328x1312 timing is exposed at once: active mode lookup currently
uses output size, so exposing identical dimensions with different PLLs would
be ambiguous. VBLANK permits reducing each selected timing's frame rate;
its mode minimum prevents a request from exceeding that timing.
The Android device build accepts the opt-in `JOAN_CAMERA_VIDEO_FPS=60`, 120
or 240, without enabling it by default. Invalid arguments fail probe.

## Additional experimental sensor windows

qhd60=1 adds a native unbinned 2560x1440 center crop (648-MHz VT,
660-MHz CSI); hd240=1 uses a 1280x720 binned center crop at 240-FPS timing
with a 660-MHz CSI link, replacing the stock 2020x1136/846-MHz mode.
full_fov60=1 selects full-field 2328x1744 binning with 60-FPS timing.
Default modes remain unchanged unless their explicit parameters are set.

Short native captures passed at 4K30, QHD60, 1080p120 and 720p240.
Exact-width 2328x1744 passed at about 51-53 delivered FPS with 60-FPS
sensor timing. The Bayer PIX path preserves even visible widths and uses
aligned bytesperline instead of rounding the visible crop to 16 pixels.
The matched prebuilt libcamera bundle and complete source patch series are
in the device repository. High-speed Camera2 sessions remain unfinished.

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

## QHD image-content validation

The original QHD ROI at (1048,1026) produced strong alternating-row artifacts
and a color cast in real scenes, despite complete captures and decodable
MP4s. The same defects appeared through RDI/Software ISP; sensor color bars
were clean. Moving the QHD ROI vertically by two rows to (1048,1024), with
its end coordinate adjusted to preserve 2560x1440, removed the regular stripes
on device. This is measured alignment sensitivity, not a sensor datasheet
claim. A four-second Camera2 Surface recording then completed at ~60.016
FPS capture with EOS, no camera/mux errors and full error-free decoding.
The native ROI still narrows field of view; color/black-level tuning and
wide-field QHD60 remain separate work. Captures without inspecting real
image content must not be presented as complete mode bring-up.
