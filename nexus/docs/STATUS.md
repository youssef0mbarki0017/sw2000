# SW20 development checkpoint — 2027-01-01

## Observed from owner's pasted logs (previous codebase)
- ARM Buildroot userspace using 3.10-compatible headers executed on real SW20 under stock Android.
- Stock boot image has legacy ANDROID! header, page size 2048; kernel and embedded DTB preserved in experimental image.
- Experimental image was 7,424,000 bytes; structural tests passed.
- Generic QEMU ARM guest (Debian kernel, Cortex-A7) reached PID1/rcS and Buildroot login. Twenty simulated display/input checks passed. Not a real MT6580M boot.
- First standalone startup exited when display/input absent. No actual hardware standalone display success; Android preview APK was visible.
- Eight stock backup files matched their manifests; eight partition geometries matched after ADB duplicated CR newlines were normalized. No personal/userdata backup confirmed.
- e2fsck -n returned 4 on original system backup. Trial copy preen returned 1; subsequent read-only check returned 0. Four sampled files matched. Original backup unchanged; the trial copy was temporary and not a validated restoration image.
- Download-agent warning 0x0C0B unresolved. Readback does not prove write/restore.
- devtmpfs not listed under stock Android; mtk_wmt_detect and sec modules require investigation.

## New Codex work
This branch is separate from the WSL image. GitHub Actions built the static ARM app and ran it under Cortex-A7 user-mode emulation. Seven PPM previews matched the host byte for byte. The test-only live loop exercises a synthetic tap at framebuffer offsets 0, 240 and 480. The boot inspector now checks the startup service, null device, loader, libc and symlink targets. Local tests use synthetic images. The private candidate still needs inspection.

- Seven C-rendered 240x240 screens and shared interaction logic.
- Framebuffer bounds checks and named device discovery; bounded startup retries.
- Offline legacy boot parser (no device writes).
- Local-only Hermes HTTP client tested with a mock.
- Isolated overlay build helper to reuse the owner's existing toolchain.

## Release gates
1. Import the existing WSL source and actual candidate/backup metadata privately (not stock images in public Git).
2. Cross-build with the owner's legacy toolchain and verify the real initramfs with its own startup scripts and libraries.
3. Establish supported nonpersistent boot on actual SW20 and test display, touch, battery, charging, Wi-Fi, Bluetooth and power.
4. Verify manufacturer-supported recovery/write mechanism and backup personal data. No destructive test without approval.
5. Only after all gates and owner confirmation, plan replacement; never erase Android first. APK support not provided by bare Buildroot. If mandatory, evaluate minimal AOSP instead.

CURRENT FLASH / ERASE: NO-GO.

## Reproducible lab checkpoint

[Run 53147583835](https://github.com/youssef0mbarki0017/sw2000/actions/runs/53147583835) produced the test-only ARM overlay. Generic Debian ARM reached PID 1, retried the injected first failure, passed the simulated taps at all three offsets, rendered seven frames and stopped the supervisor. The previous guest had failed to execute init with error -13. Selecting the executable under bin/busybox and checking its size fixed the guest. No stock kernel, physical flash or Android restore was involved.

Lab ZIP SHA-256 `d5ad102c424db239954f32cc89210044718f04671f9f72eebfc021e4279ae84a`. The follow-up offline parser tests and host helper edits do not change the packaged app or overlay.
