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
A separate implementation, not a recovered copy of the WSL V3. Native host compiler and Python tests pass. ARM compilation, QEMU boot and real hardware testing of this new branch are pending: this environment lacks the cross compiler and QEMU. The previous logs cannot qualify the new binary.
- Seven C-rendered 240x240 screens and shared interaction logic.
- Framebuffer bounds checks and named device discovery; bounded startup retries.
- Offline legacy boot parser (no device writes).
- Local-only Hermes HTTP client tested with a mock.
- Isolated overlay build helper to reuse the owner's existing toolchain.

## Release gates
1. Import the existing WSL source and actual candidate/backup metadata privately (not stock images in public Git).
2. Cross-build and verify ARM binary ABI, run app tests on ARM QEMU; verify full VM startup using the actual new overlay.
3. Establish supported nonpersistent boot on actual SW20 and test display, touch, battery, charging, Wi-Fi, Bluetooth and power.
4. Verify manufacturer-supported recovery/write mechanism and backup personal data. No destructive test without approval.
5. Only after all gates and owner confirmation, plan replacement; never erase Android first. APK support not provided by bare Buildroot. If mandatory, evaluate minimal AOSP instead.

CURRENT FLASH / ERASE: NO-GO.
