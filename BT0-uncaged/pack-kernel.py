#!/usr/bin/env python3
"""Build the SPL's legacy uImage with native and optional charger boot paths."""
import argparse, hashlib, struct, subprocess, tempfile, zlib
from pathlib import Path
HERE=Path(__file__).resolve().parent
WBF_SLOT = b'PB626_FACTORY_WBF_SLOT_V1\0'.ljust(103662, b'\0')

def pack(kernel, dtb, initrd=b"", charge_dtb=b""):
    kernel=kernel+bytes(-len(kernel)%4)
    if len(kernel)<0x28 or struct.unpack_from('<I',kernel,0x24)[0]!=0x016f2818 or dtb[:4]!=bytes.fromhex('d00dfeed'):
        raise SystemExit('Expected ARM zImage and native DTB')
    if bool(initrd) != bool(charge_dtb) or (charge_dtb and charge_dtb[:4] != dtb[:4]):
        raise SystemExit('Expected both charger DTB and initramfs')
    if max(len(kernel),len(dtb),len(initrd),len(charge_dtb))>=0x1000000: raise SystemExit('Relocation window exceeded')
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'kernel.bin').write_bytes(kernel)
        charge_path = d/'charge.dtb'
        charge_path.write_bytes(charge_dtb)
        waveform_offset = 0
        if initrd:
            waveform_offset = initrd.find(WBF_SLOT)
            if waveform_offset < 0 or waveform_offset % 4 or initrd.count(WBF_SLOT) != 1:
                raise SystemExit('Missing, unaligned or ambiguous factory waveform slot')
            for prop, value in (('linux,initrd-start', 0x45000000),
                                ('linux,initrd-end', 0x45000000 + len(initrd))):
                subprocess.run(['fdtput','-t','x',str(charge_path),'/chosen',prop,f'{value:x}'],check=True)
        dtb+=bytes(-len(dtb)%4)
        initrd+=bytes(-len(initrd)%4)
        (d/'board.dtb').write_bytes(dtb)
        (d/'initrd.bin').write_bytes(initrd)
        (d/'waveform-slot.inc').write_text(f'.equ waveform_slot, initrd_start + {waveform_offset}\n')
        subprocess.run(['clang','--target=armv7a-none-eabi','-c',str(HERE/'kernel-entry.S'),'-o','entry.o'],cwd=d,check=True)
        subprocess.run(['ld.lld','-Ttext=0x40008000','--oformat=binary','entry.o','-o','payload.bin'],cwd=d,check=True)
        payload=(d/'payload.bin').read_bytes()
    if not payload.endswith(initrd+kernel+dtb) or len(payload)>0x800000: raise SystemExit('Invalid payload')
    head=bytearray(struct.pack('>7I4B32s',0x27051956,0,0,len(payload),0x40008000,0x40008000,zlib.crc32(payload),17,2,5,0,b'PB626 Linux native'))
    struct.pack_into('>I',head,4,zlib.crc32(head)); raw=bytes(head)+payload
    return raw+bytes(-len(raw)%512)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('kernel',type=Path);p.add_argument('dtb',type=Path);p.add_argument('output',type=Path)
    p.add_argument('--initrd',type=Path)
    p.add_argument('--charge-dtb',type=Path)
    a=p.parse_args()
    raw=pack(a.kernel.read_bytes(),a.dtb.read_bytes(),a.initrd.read_bytes() if a.initrd else b"",
             a.charge_dtb.read_bytes() if a.charge_dtb else b"")
    a.output.write_bytes(raw);print(hashlib.sha256(raw).hexdigest(),a.output,len(raw),'bytes')
