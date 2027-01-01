import gzip, hashlib, importlib.util, pathlib, stat, struct, unittest
path=pathlib.Path(__file__).parents[1]/"tools"/"inspect_boot.py"
spec=importlib.util.spec_from_file_location("boot",path);boot=importlib.util.module_from_spec(spec);spec.loader.exec_module(boot)
def entry(name,mode,data=b""):
    n=name.encode()+b"\0"
    hdr=b"070701"+b"".join(f"{x:08x}".encode() for x in (1,mode,0,0,1,0,len(data),0,0,5 if name=="dev/console" else 1,1 if name=="dev/console" else 3,len(n),0))
    out=hdr+n;out+=b"\0"*(-len(out)%4);out+=data;return out+b"\0"*(-len(out)%4)
def image(kernel=b"TEST", omit=""):
    names=["init","dev/console","dev/null","bin/busybox","bin/sh","sbin/init","usr/bin/nexus","etc/init.d/S98nexus","lib/ld-linux-armhf.so.3","lib/libc.so.6"]
    elf=b"\x7fELF\x01\x01"+bytes(12)+struct.pack("<H",40)
    raw=b"".join(entry(n,(stat.S_IFCHR|0o600) if n.startswith("dev/") else stat.S_IFREG|0o755, b"#!/bin/sh\n" if n in ("init","etc/init.d/S98nexus") else b"" if n.startswith("dev/") else elf) for n in names if n!=omit)+entry("TRAILER!!!",0)
    ram=gzip.compress(raw)
    h=bytearray(2048);h[:8]=b"ANDROID!"
    struct.pack_into("<10I",h,8,len(kernel),0x80008000,len(ram),0x84000000,0,0x80f00000,0x8e000000,2048,0,0)
    digest=hashlib.sha1()
    for part in (kernel,ram,b""):
        digest.update(part);digest.update(struct.pack("<I",len(part)))
    h[576:608]=digest.digest()+bytes(12)
    return bytes(h)+kernel+b"\0"*(-len(kernel)%2048)+ram+b"\0"*(-len(ram)%2048)
class Test(unittest.TestCase):
    def test_cpio_tail(self):
        with self.assertRaises(ValueError):boot.cpio(entry("TRAILER!!!",0)+b"unexpected")
    def test_wrong_null(self):
        a=boot.parse(image())
        a["entry_modes"]["dev/null"]["minor"]=99
        self.assertEqual(boot.summary(a,a)["structural"],"REVIEW")
    def test_shell_link(self):
        a=boot.parse(image())
        x=a["entry_modes"]["bin/sh"]
        for target,status in [(b"busybox","PASS"),(b"sh","REVIEW"),(b"missing","REVIEW")]:
            x.update(mode=stat.S_IFLNK|0o777,head=target.hex(),size=len(target))
            self.assertEqual(boot.summary(a,a)["structural"],status)
    def test_service_mode(self):
        a=boot.parse(image())
        a["entry_modes"]["etc/init.d/S98nexus"]["mode"]=stat.S_IFREG|0o644
        self.assertEqual(boot.summary(a,a)["structural"],"REVIEW")
    def test_valid(self): self.assertEqual(boot.summary(boot.parse(image()),boot.parse(image()))["structural"],"PASS")
    def test_missing_init(self): self.assertEqual(boot.summary(boot.parse(image()),boot.parse(image(omit="init")))["structural"],"REVIEW")
    def test_changed_kernel(self): self.assertEqual(boot.summary(boot.parse(image()),boot.parse(image(b"OTHER")))["structural"],"REVIEW")
    def test_truncated(self):
        with self.assertRaises(ValueError):boot.parse(image()[:-100])
    def test_tampered(self):
        a=bytearray(image());a[2048]^=1
        with self.assertRaises(ValueError):boot.parse(a)
    def test_unsafe_path(self):
        with self.assertRaises(ValueError):boot.cpio(entry("../x",0)+entry("TRAILER!!!",0))
    def test_no_go_even_on_success(self):self.assertEqual(boot.summary(boot.parse(image()),boot.parse(image()))["flash"],"NO-GO")
if __name__=="__main__":unittest.main()
