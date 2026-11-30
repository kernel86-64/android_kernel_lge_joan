# LG V30 (joan) mainline Linux 7.3 kernel

This repository's `port-7.3-android` branch is the mainline-based kernel for
[LineageOS 24.0 / Android 17 on H930DS](https://github.com/kernel86-64/android_device_lge_joan).
Project status updated 2026-11-30. The observed test phone runs `7.3.0+ #43`
with the corrected Spectra color driver loaded as a temporary test module;
its build number/date identify the installed kernel more reliably than cached
ZIP filenames or Android build timestamps. Other V30 variants are unvalidated.

Subsequent builds use `CONFIG_LOCALVERSION="-k64"` as the custom kernel
name. Build/install all in-tree and out-of-tree modules against that same
release. The already-built and installed Spectra test image predates this
branding change and retains `7.3.0+` for the installed vendor modules.

## Bring-up state

- Spectra180 / VFE48 PIX captures color NV12 with full-size IMX351 input.
  Short native captures passed at 4K30/QHD60/1080p120/720p240. Matching
  libcamera supports Aperture preview/JPEGs; a native MediaCodec harness
  records real camera MP4s through Venus, with lower measured throughput.
  Exact-width 2328x1744/60, app high-speed recording and stock tuning remain
  unfinished. See [ISP bring-up](docs/joan-spectra180-bringup.md).

- DRM/MSM DPU scanout and LG SW43402 OLED, touch, brightness and AOD work.
  KGSL/ION provide the current Adreno 540 GLES/Vulkan stack outside this tree;
  `msm.separate_gpu_kms=1` keeps DRM display ownership separate from KGSL.
- Wi-Fi/BT, modem/QRTR, audio, libcamera/CAMSS cameras, torch, SLPI/IIO sensors,
  haptics, charging and ADB have been brought up with the matching device/vendor
  trees. Firmware/HAL support is a system integration result, not supplied by
  this kernel alone.
- QSEE raw SCM calls are exported for the device tree's `qseecom_joan.ko`;
  `fpc1020_tee.ko` provides fingerprint reset/power/IRQ control while the secure
  app owns the sensor transactions. PIN verification uses hardware Gatekeeper.
- `CONFIG_CHR_DEV_SG=m` and the legacy read-only CAF `UFS_IOCTL_QUERY` descriptor
  operation (`0x5388`) support the RPMB listener. It uses
  `ufshcd_query_descriptor_retry` with SCSI runtime-PM get/put around the query.
- The current test phone reaches Android with ext4/FBE userdata retained and
  no scratch logical partition. A temporary RAM overlay on /vendor/lib64
  restores three GPS/Widevine libraries until the matching vendor image is
  installed. Removing scratch preserved other partition sizes/extents.

## Open work

Intermittent reboots, historically every 30 minutes to two hours, remain open.
KGSL/GPU hangs are a working hypothesis; no cause has been established.
`CONFIG_PSTORE`, console/pmsg and ramoops are enabled in `joan_defconfig`;
capture host logcat and kernel streams as well as post-reboot pstore before
changing the suspected subsystem. Do not treat a USB disconnect as a confirmed
reboot without comparing boot IDs. Long suspend/battery-life validation is open.

GNSS userspace, IMS/VoLTE and USB-C role/alt-mode support are incomplete.
SELinux remains permissive in the Android product. The Android KeyMint service
is still the AOSP reference implementation, separate from legacy TZ Gatekeeper.

The test handset's fingerprint sometimes reports unavailable on contact despite
IRQ activity and healthy QSEE listeners. A known intermittent flex connection
is suspected; software/TEE faults are not excluded. Driver registration and IRQ
counts alone cannot validate image capture or biometric authentication.

## Local resolution work versus the published revision

The published baseline selects 1440x2880 at about 60 Hz. Pending local changes
add a second physical 1080x2160 mode using LG's SW43402 DRS timings, `0x3d=1`
and 540x16 DSC slices (QHD keeps 720x16). MSM DSI validates immutable per-mode
DSC templates and copies the selected template only at mode commit.

The later local test build #42 advertises both modes and was observed running
FHD/420 dpi in Android, including DOZE. The corresponding kernel source changes
are not included in this documentation-only commit. Matching vendor density
configuration is required. Repeated switching, touch alignment and long sleep
validation are still pending; 720p has not been implemented.

## Build integration

The device manifest pins this kernel and external KGSL/ION sources. Use
`joan_defconfig`; Lineage builds the external modules through the device tree,
with outputs under `KERNEL_OBJ/external`. QSEECom/FPC sources live under
`device/lge/joan/qseecom/kmod`, and ION supplies the QSEECOM CMA heap.
Kernel and module ABI/config/toolchain must match the installed userspace stack.
See the device README for the complete manifest, patches and OTA build flow.

Incremental work must retain out, ccache and the normal dependency graph. Inspect
narrow dry runs before compiling; do not clean out or hand-pack a mix of cached
artifacts. Do not modify the historical Linux 6.18 reference tree/artifacts.

The rest of this file is the inherited Android Common Kernel contribution guide.

---

# How do I submit patches to Android Common Kernels

1. BEST: Make all of your changes to upstream Linux. If appropriate, backport to the stable releases.
   These patches will be merged automatically in the corresponding common kernels. If the patch is already
   in upstream Linux, post a backport of the patch that conforms to the patch requirements below.
   - Do not send patches upstream that contain only symbol exports. To be considered for upstream Linux,
additions of `EXPORT_SYMBOL_GPL()` require an in-tree modular driver that uses the symbol -- so include
the new driver or changes to an existing driver in the same patchset as the export.
   - When sending patches upstream, the commit message must contain a clear case for why the patch
is needed and beneficial to the community. Enabling out-of-tree drivers or functionality is not
a persuasive case.

2. LESS GOOD: Develop your patches out-of-tree (from an upstream Linux point-of-view). Unless these are
   fixing an Android-specific bug, these are very unlikely to be accepted unless they have been
   coordinated with kernel-team@android.com. If you want to proceed, post a patch that conforms to the
   patch requirements below.

# Common Kernel patch requirements

- All patches must conform to the Linux kernel coding standards and pass `scripts/checkpatch.pl`
- Patches shall not break gki_defconfig or allmodconfig builds for arm, arm64, x86, x86_64 architectures
(see  https://source.android.com/setup/build/building-kernels)
- If the patch is not merged from an upstream branch, the subject must be tagged with the type of patch:
`UPSTREAM:`, `BACKPORT:`, `FROMGIT:`, `FROMLIST:`, or `ANDROID:`.
- All patches must have a `Change-Id:` tag (see https://gerrit-review.googlesource.com/Documentation/user-changeid.html)
- If an Android bug has been assigned, there must be a `Bug:` tag.
- All patches must have a `Signed-off-by:` tag by the author and the submitter

Additional requirements are listed below based on patch type

## Requirements for backports from mainline Linux: `UPSTREAM:`, `BACKPORT:`

- If the patch is a cherry-pick from Linux mainline with no changes at all
    - tag the patch subject with `UPSTREAM:`.
    - add upstream commit information with a `(cherry picked from commit ...)` line
    - if applicable, prefer to cherry-pick the commit from the corresponding LTS branch.
    - append new signature tags (e.g. `Bug:`, `Change-Id:`, etc.) at the end to keep the
      chronological order.
    - Example:
        - if the upstream commit message is
```
        important patch from upstream

        This is the detailed description of the important patch

        Signed-off-by: Fred Jones <fred.jones@foo.org>
```
>- then Joe Smith would upload the patch for the common kernel as
```
        UPSTREAM: important patch from upstream

        This is the detailed description of the important patch

        Signed-off-by: Fred Jones <fred.jones@foo.org>

        Bug: 135791357
        Change-Id: I4caaaa566ea080fa148c5e768bb1a0b6f7201c01
        (cherry picked from commit c31e73121f4c1ec41143423ac6ce3ce6dafdcec1)
        Signed-off-by: Joe Smith <joe.smith@foo.org>
```

- If the patch requires any changes from the upstream version, tag the patch with `BACKPORT:`
instead of `UPSTREAM:`.
    - use the same tags as `UPSTREAM:`
    - add comments about the changes under the `(cherry picked from commit ...)` line
    - Example:
```
        BACKPORT: important patch from upstream

        This is the detailed description of the important patch

        Signed-off-by: Fred Jones <fred.jones@foo.org>

        Bug: 135791357
        Change-Id: I4caaaa566ea080fa148c5e768bb1a0b6f7201c01
        (cherry picked from commit c31e73121f4c1ec41143423ac6ce3ce6dafdcec1)
        [joe: Resolved minor conflict in drivers/foo/bar.c ]
        Signed-off-by: Joe Smith <joe.smith@foo.org>
```

## Requirements for other backports: `FROMGIT:`, `FROMLIST:`,

- If the patch has been merged into an upstream maintainer tree, but has not yet
been merged into Linux mainline
    - tag the patch subject with `FROMGIT:`
    - add info on where the patch came from as `(cherry picked from commit <sha1> <repo> <branch>)`.
This must be a branch on a tree which is normally merged into Linus's tree and is not rebased. For
example, don't use `linux-next` which is rebased and never directly merged into Linus's tree, but
you *can* use SHAs from `net` *or* `net-next`, which are merged into Linus's tree at various points
in the release.
    - if changes were required, use `BACKPORT: FROMGIT:`
    - Example:
        - if the commit message in the maintainer tree is
```
        important patch from upstream

        This is the detailed description of the important patch

        Signed-off-by: Fred Jones <fred.jones@foo.org>
```
>- then Joe Smith would upload the patch for the common kernel as
```
        FROMGIT: important patch from upstream

        This is the detailed description of the important patch

        Signed-off-by: Fred Jones <fred.jones@foo.org>

        Bug: 135791357
        (cherry picked from commit 878a2fd9de10b03d11d2f622250285c7e63deace
         https://git.kernel.org/pub/scm/linux/kernel/git/foo/bar.git test-branch)
        Change-Id: I4caaaa566ea080fa148c5e768bb1a0b6f7201c01
        Signed-off-by: Joe Smith <joe.smith@foo.org>
```


- If the patch has been submitted to LKML, but not accepted into any maintainer tree
    - tag the patch subject with `FROMLIST:`
    - add a `Link:` tag with a link to the submittal on lore.kernel.org
    - add a `Bug:` tag with the Android bug (required for patches not accepted into
a maintainer tree)
    - if changes were required, use `BACKPORT: FROMLIST:`
    - Example:
```
        FROMLIST: important patch from upstream

        This is the detailed description of the important patch

        Signed-off-by: Fred Jones <fred.jones@foo.org>

        Bug: 135791357
        Link: https://lore.kernel.org/lkml/20190619171517.GA17557@someone.com/
        Change-Id: I4caaaa566ea080fa148c5e768bb1a0b6f7201c01
        Signed-off-by: Joe Smith <joe.smith@foo.org>
```

- If a patch has been submitted to the community, but rejected, do NOT use the
  `FROMLIST:` tag to try to hide this fact.  Use the `ANDROID:` tag as
  described below as this must be considered as an Android-specific submission,
  not an upstream submission as the community will not accept these changes
  as-is.

## Requirements for Android-specific patches: `ANDROID:`

- If the patch is fixing a bug to Android-specific code
    - tag the patch subject with `ANDROID:`
    - add a `Fixes:` tag that cites the patch with the bug
    - Example:
```
        ANDROID: fix android-specific bug in foobar.c

        This is the detailed description of the important fix

        Fixes: 1234abcd2468 ("foobar: add cool feature")
        Change-Id: I4caaaa566ea080fa148c5e768bb1a0b6f7201c01
        Signed-off-by: Joe Smith <joe.smith@foo.org>
```

- If the patch is a new feature
    - tag the patch subject with `ANDROID:`
    - add a `Bug:` tag with the Android bug (required for android-specific features)

## Requirements for revert patches:

- Add a reason for the revert
- Do not delete or modify the revert information that is generated when using
`git revert`
- If modifications have been made after creating the revert, include a list of
these in the commit message
- Example:
```
        Revert "ANDROID: fix android-specific bug in foobar.c"

        This reverts commit a57a7913f53e34c8a8d905444b126b3316146e69.

        Reason for revert: Breaks a lot of internal tests

        Additional modifications: Resolved merge conflicts

        Bug: 135791357
        Change-Id: I4caaaa566ea080fa148c5e768bb1a0b6f7201c01
        Signed-off-by: Joe Smith <joe.smith@foo.org>
```
