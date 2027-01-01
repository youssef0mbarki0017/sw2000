#!/usr/bin/env python3
"""Offline parser for legacy SW20 BOOT images. Never touches a device."""
import argparse
import gzip
import hashlib
import json
import struct
from pathlib import Path

def check(ok, message):
    if not ok:
        raise ValueError(message)

def parse(data):
    check(len(data) >= 2048 and data[:8] == b"ANDROID!", "not a legacy Android boot image")
    ks, ka, rs, ra, ss, sa, ta, page, dt, unused = struct.unpack_from("<10I", data, 8)
    check(page == 2048 and ks > 0 and rs > 0, "unexpected geometry")
    check(ss == dt == unused == 0, "unhandled second stage or separate DTB")
    align = lambda x: (x + page - 1) // page * page
    ko, ro = page, page + align(ks)
    end = ro + align(rs)
    check(end <= len(data) <= 16*1024*1024, "truncated or oversized image")
    check(not any(data[end:]), "unrecognized trailing data")
    kernel, ram = data[ko:ko+ks], data[ro:ro+rs]
    h = hashlib.sha1()
    for blob in (kernel, ram, b""):
        h.update(blob)
        h.update(struct.pack("<I",len(blob)))
    check(data[576:608] == h.digest() + bytes(12), "legacy ID mismatch")
    check(ram[:2] == b"\x1f\x8b", "not a gzip initramfs")
    # Bounded decompression; unlike a raw gzip.decompress(), reject excessive data.
    import io
    with gzip.GzipFile(fileobj=io.BytesIO(ram)) as gz:
        raw = gz.read(32*1024*1024+1)
    check(len(raw) <= 32*1024*1024, "ramdisk exceeds review limit")
    entries=cpio(raw)
    offsets=[]
    at=0
    while True:
        at=kernel.find(b"\xd0\x0d\xfe\xed",at)
        if at<0: break
        if at+40<=len(kernel):
            f=struct.unpack_from(">10I",kernel,at)
            if 40<=f[1]<=len(kernel)-at and f[2]<f[1] and f[3]<f[1] and 1<=f[5]<=17:
                offsets.append({"offset":at,"size":f[1],"version":f[5]})
        at+=4
    return {"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest(),
            "kernel_sha256":hashlib.sha256(kernel).hexdigest(),"kernel_bytes":ks,
            "kernel_address":hex(ka),"ramdisk_address":hex(ra),"tags_address":hex(ta),
            "ramdisk_bytes":rs,"ramdisk_sha256":hashlib.sha256(ram).hexdigest(),
            "dtb_candidates":offsets,"entries":sorted(entries),"entry_modes":entries}

def cpio(raw):
    p=0; entries={}
    while p+110<=len(raw):
        check(raw[p:p+6]==b"070701","unsupported CPIO format")
        f=[int(raw[p+6+8*i:p+14+8*i],16) for i in range(13)]
        sz,n=f[6],f[11]; p+=110
        check(1<=n<=4096 and p+n<=len(raw) and raw[p+n-1]==0,"invalid CPIO name")
        name=raw[p:p+n-1].decode("utf8");p=(p+n+3)&~3
        if name=="TRAILER!!!":
            check(sz==0 and not any(raw[p:]),"unexpected data after CPIO trailer")
            return entries
        check(name and "\x00" not in name,"invalid CPIO filename")
        check(not name.startswith("/") and ".." not in name.split("/"),"unsafe CPIO path")
        key=name.removeprefix("./").rstrip("/")
        check(key=="." or all(x not in ("",".","..") for x in key.split("/")),"ambiguous CPIO path")
        check(key not in entries,"duplicate entry")
        check(p+sz<=len(raw),"truncated CPIO data")
        entries[key]={"mode":f[1],"size":sz,"head":raw[p:p+min(sz,256)].hex(),"major":f[9],"minor":f[10]}
        p=(p+sz+3)&~3
    raise ValueError("missing CPIO trailer")

def summary(stock,candidate):
    names=set(candidate["entries"])
    import stat
    needed={"init","dev/console","dev/null","bin/busybox","bin/sh","sbin/init","usr/bin/nexus","etc/init.d/S98nexus","lib/ld-linux-armhf.so.3","lib/libc.so.6"}
    missing=sorted(needed-names)
    modes=candidate["entry_modes"]
    def regular_exec(name):
        item=modes.get(name,{})
        return stat.S_ISREG(item.get("mode",0)) and bool(item.get("mode",0)&0o111) and item.get("size",0)>0
    init_executable=regular_exec("init") and bytes.fromhex(modes["init"]["head"]).startswith(b"#!")
    con=modes.get("dev/console",{})
    console_chr=stat.S_ISCHR(con.get("mode",0)) and (con.get("major"),con.get("minor"))==(5,1)
    def arm_elf(name):
        x=bytes.fromhex(modes.get(name,{}).get("head",""))
        return regular_exec(name) and x[:6]==b"\x7fELF\x01\x01" and len(x)>=20 and struct.unpack_from("<H",x,18)[0]==40
    programs_valid=all(arm_elf(n) for n in ("bin/busybox","usr/bin/nexus"))
    matched=all(stock[k]==candidate[k] for k in ("kernel_sha256","kernel_address","ramdisk_address","tags_address"))
    null=modes.get("dev/null",{})
    null_ok=stat.S_ISCHR(null.get("mode",0)) and (null.get("major"),null.get("minor"))==(1,3)
    def linked_program(key):
        import posixpath
        seen=set()
        while key not in seen and len(seen)<16:
            seen.add(key)
            item=modes.get(key,{})
            if not stat.S_ISLNK(item.get("mode",0)):
                return arm_elf(key)
            target=bytes.fromhex(item["head"])
            if not target or len(target)!=item["size"] or b"\x00" in target:
                return False
            key=posixpath.normpath(posixpath.join(posixpath.dirname(key),target.decode())).lstrip("/")
        return False
    unresolved=[key for key in ("bin/sh","sbin/init","lib/ld-linux-armhf.so.3","lib/libc.so.6") if not linked_program(key)]
    service="etc/init.d/S98nexus"
    startup=regular_exec(service) and bytes.fromhex(modes[service]["head"]).startswith(b"#!/bin/sh\n")
    valid=null_ok and startup and not unresolved and not missing and matched and init_executable and console_chr and programs_valid
    return {"structural":"PASS" if valid else "REVIEW","kernel_and_addresses_match":matched,
            "null_device":null_ok,"service_script":startup,"unresolved":unresolved,"missing":missing,"arm_binary_headers":programs_valid,"init_executable":init_executable,"console_character_device":console_chr,
            "hardware_boot":"UNVERIFIED","android_restore":"UNVERIFIED","flash":"NO-GO"}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("stock",type=Path);p.add_argument("candidate",type=Path)
    p.add_argument("--out",type=Path)
    a=p.parse_args()
    def read_image(path):
        check(path.is_file() and path.stat().st_size<=16*1024*1024,"bad image file")
        return parse(path.read_bytes())
    try:
        r=summary(read_image(a.stock),read_image(a.candidate))
    except (OSError,EOFError,ValueError,struct.error) as e:
        r={"structural":"FAIL","error":str(e),"hardware_boot":"UNVERIFIED","android_restore":"UNVERIFIED","flash":"NO-GO"}
    s=json.dumps(r,indent=2);print(s)
    if a.out:
        with a.out.open("x") as f:f.write(s+"\n")
    return 0 if r["structural"]=="PASS" else 1
if __name__=="__main__":raise SystemExit(main())
