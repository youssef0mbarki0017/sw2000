# SW20 NEXUS Linux — Codex development branch

Standalone Linux userspace prototype for the SmartWatcher ESSENCE SW20 (MT6580M, ARMv7 Cortex-A7, 463 MiB usable RAM, stock Linux 3.10.72, 240×240). Not an Android launcher. This is a new, separately maintained implementation because the earlier WSL workspace is not mounted here. It does not claim to include the previous assembled V3 image.

## Quick development loop

On Linux, from this directory:

    make test
    make preview

Build requires GCC, make and Linux framebuffer/input headers. Tests additionally need Python 3. Preview PPMs use the same renderer as the target. Seven screens: clock, launcher, stopwatch, calendar, system, offline pet, style. Six simple color backgrounds and three accents. Gestures: swipe horizontally to change page; swipe up for apps, down for clock. No LVGL dependency in this prototype. Calendar is a date display. Battery and RAM values are only shown when readable; preview leaves them unavailable. Hermes uses a separate PC-side local adapter, not live watch integration.

## Cross-build using the existing SW20 Buildroot workspace

    ./tools/build_overlay.sh /path/to/buildroot-2024.02-sw20-k310 /path/to/new-nexus-overlay

The script checks the ARM/Cortex-A7/3.10 headers config, compiles into a NEW output directory and optionally tests with qemu-arm. It produces a rootfs overlay only. Merge the overlay with the previous Buildroot/rootfs configuration after reviewing conflicts; do not install native x86 binaries on ARM. In stock-kernel initramfs, preserve the existing early init, BusyBox, libc and original DTB/kernel. Device discovery uses sysfs to locate mtkfb and mtk-tpd. S98nexus retries startup with bounded backoff. It is not tested on hardware. It will not intentionally run over Android. Direct framebuffer visibility requires testing the independent Linux display path.

## Offline boot audit

    python3 tools/inspect_boot.py /path/to/original/boot.img /path/to/NEXUS-boot-EXPERIMENTAL.img

This checks legacy header, image ID, kernel equality, addresses, CPIO structure and minimum startup files. It does NOT prove bootability, verify signatures or perform a restore. A static PASS always returns flash NO-GO. Only local files are read.

## Hermes

    python3 tools/hermes_client.py --endpoint http://127.0.0.1:PORT/v1/chat/completions --model YOUR_MODEL "Give me a short tip"

Supply the real local endpoint and model name; HERMES_API_KEY is optional and supplied as an environment variable. This adapter is tested against a local mock server, not the user's actual Hermes installation. USB/Wi-Fi transport to the watch is still missing. It doesn't run remote computer commands or send watch data automatically.

## Project history and next gates

See docs/STATUS.md. No flashing, unlocking, erasing or recovery-write commands are included. Preserve Android, device calibration and personal data. A generic ARM QEMU boot does not emulate the MT6580M board. Do not flash before supported temporary hardware boot, reliable recovery and explicit approval.

## ARM test workflow

The GitHub Actions job cross-compiles a static armhf lab executable, compares seven rendered frames against the host build and boots a generic Debian ARM guest in QEMU. The lab uses a dedicated PID 1 and a test adapter that exits once to check retry behavior. A pipe supplies synthetic touchscreen events while a temporary file backs the display. The harness checks the launcher image and untouched padding at three offsets. The adapter deliberately sleeps after rendering to exercise supervisor shutdown. Its process lifetime provides no evidence about continuous operation on the watch.

The nexus-arm-lab-only artifact contains an overlay tarball and checksum. Only the ordinary app and startup scripts are packaged. The guest kernel, mock devices and adapter stay out of the overlay. This build uses the CI toolchain. Retest with the existing Buildroot toolchain before any board evaluation.

### Recovery evidence still required

Keep original backups immutable and private. The prior system image had an allocation bitmap inconsistency. The clean result on a disposable repaired copy does not qualify the original. Preserve personal files separately. Obtain the exact board revision's supported offline rescue procedure and a compatible recovery package from the manufacturer. Document the power-off connection method and confirm that it works independently of Android and ADB. A file hash, recovery menu or readable flash chip alone cannot establish rollback. A restore rehearsal on matching spare hardware requires separate authorization. Keep the device on stock Android until actual boot, rollback and owner approval are recorded.
