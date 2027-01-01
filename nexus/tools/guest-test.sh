#!/bin/sh
# CI-only guest. The ARM kernel and BusyBox come from signed Debian packages.
set -eu
dpkg --add-architecture armhf
apt-get update -qq
apt-get install --no-install-recommends -y -qq cpio qemu-system-arm gzip
mkdir /tmp/guest
cd /tmp/guest
kernel=$(apt-cache depends linux-image-armmp:armhf | awk '/Depends: linux-image-[0-9].*-armmp/ {print $2; exit}')
test -n "$kernel"
echo "Kernel package $kernel"
apt-get download "${kernel%:armhf}:armhf" busybox-static:armhf
for x in *.deb; do dpkg-deb -x "$x" pkg; done
mkdir -p root/bin root/dev root/sys root/proc root/tmp root/run root/usr/bin root/usr/sbin root/etc/init.d
install -m755 "$(find pkg -path "*/bin/busybox" -type f | head -1)" root/bin/busybox
test "$(stat -c %s root/bin/busybox)" -gt 500000
ln -s busybox root/bin/sh
cp /src/build-arm/nexus root/bin/nexus
cp /src/build-arm/live-test root/bin/live-test
cp /src/overlay/etc/init.d/S98nexus root/etc/init.d/
cp /src/overlay/usr/sbin/nexus-devices root/usr/sbin/
# Test-only adapter. Trigger one startup failure, then run the same ELF's render path.
cat > root/usr/bin/nexus <<'SH'
#!/bin/sh
set -e
test "$1" = standalone
if [ ! -e /run/first ]; then touch /run/first; exit 5; fi
echo "$$" > /run/renderer
/bin/nexus test
/bin/live-test
for p in 0 1 2 3 4 5 6; do
    /bin/nexus preview /tmp/frame "$p" 0 0
    test "$(wc -c </tmp/frame)" -eq 172815
done
touch /run/frames
exec sleep 60
SH
cat > root/init <<'SH'
#!/bin/sh
export PATH=/bin:/usr/bin:/usr/sbin:/sbin
for app in mount cat grep sleep touch seq wc mkdir rmdir rm tr poweroff stat mknod; do /bin/busybox ln -s busybox /bin/$app; done
mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev
exec >/dev/console 2>&1
echo "NEXUS_VM_PID=$$"
fail(){ echo NEXUS_VM_FAILED; cat /tmp/nexus.log; poweroff -f; sleep 120; }
test "$$" = 1 || fail
/etc/init.d/S98nexus start || fail
p=$(cat /run/nexus-supervisor.pid) || fail
/etc/init.d/S98nexus start || fail
test "$p" = "$(cat /run/nexus-supervisor.pid)" || fail
for i in $(seq 1 20); do test -f /run/frames && break; sleep 1; done
cat /tmp/nexus.log
test -f /run/frames || fail
grep -q 'exit=5 attempt=1' /tmp/nexus.log || fail
kill -0 "$p" || fail
kill -0 "$(cat /run/renderer)" || fail
echo NEXUS_VM_RETRY_AND_RENDER_OK
/etc/init.d/S98nexus stop || fail
sleep 2
test ! -e /run/nexus-supervisor.pid || fail
echo NEXUS_VM_STOP_OK
poweroff -f
sleep 120
SH
chmod 755 root/bin/nexus root/bin/live-test root/init root/usr/bin/nexus root/etc/init.d/S98nexus root/usr/sbin/nexus-devices
(cd root; find . -print0 | cpio -o -0 -H newc) | gzip > vm.gz
timeout 65 qemu-system-arm -machine virt -cpu cortex-a7 -m 463M -nic none -nographic -no-reboot -monitor none -kernel pkg/boot/vmlinuz-* -initrd vm.gz -append "console=ttyAMA0 rdinit=/init panic=1 quiet" >serial.log 2>&1 || { cat serial.log; exit 1; }
cat serial.log
grep -q NEXUS_VM_PID=1 serial.log
grep -q "SIM_LIVE_TAP_OK offset=480" serial.log
grep -q NEXUS_VM_RETRY_AND_RENDER_OK serial.log
grep -q NEXUS_VM_STOP_OK serial.log
! grep -Eq 'Kernel panic|NEXUS_VM_FAILED' serial.log
