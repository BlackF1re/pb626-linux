#!/usr/bin/env python3
import importlib
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"scripts/installer"))
d=importlib.import_module("install-direct")
sys.path.insert(0,str(ROOT/"scripts/build"))
b=importlib.import_module("build-rootfs-bmap")

class Tests(unittest.TestCase):
    def test_sparse_map(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"image"
            with p.open("wb") as f: f.truncate(64*1024*1024)
            subprocess.check_call(["mke2fs","-q","-F","-t","ext4","-b","4096",
                                   "-E","lazy_itable_init=0,lazy_journal_init=0",str(p)])
            m=b.build_map(p)
            self.assertEqual(m["version"],2)
            self.assertEqual(set(m["sha256"]),{str(i) for i in m["mapped"]})
            self.assertIn(0,m["mapped"])
            self.assertLess(len(m["mapped"]),16)
            target=Path(tmp)/"dirty"
            with target.open("wb") as f:
                for _ in range(16): f.write(b"x"*d.CHUNK)
            with p.open("rb") as src,target.open("r+b") as dst:
                for i in m["mapped"]:
                    src.seek(i*d.CHUNK); dst.seek(i*d.CHUNK)
                    dst.write(src.read(d.CHUNK))
            subprocess.check_call(["e2fsck","-fn",str(target)])
    def test_map_validation(self):
        import json
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"map.json"
            m={"version":1,"image_bytes":d.CHUNK*3,"chunk_bytes":d.CHUNK,"mapped":[0,2]}
            p.write_text(json.dumps(m))
            self.assertEqual(d.mapped_chunks(p,d.CHUNK*3),{0,2})
            for bad in ([1,2],[0,0],[0,3],[0,True],[0,-1],[0,2,1]):
                m["mapped"]=bad
                p.write_text(json.dumps(m))
                with self.assertRaises(RuntimeError):
                    d.mapped_chunks(p,d.CHUNK*3)
    def test_indexed_archive(self):
        import gzip,json,hashlib
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"image"; archive=Path(tmp)/"image.gz"; index=Path(tmp)/"map.json"
            with p.open("wb") as f: f.truncate(64*1024*1024)
            subprocess.check_call(["mke2fs","-q","-F","-t","ext4","-b","4096",
                                   "-E","lazy_itable_init=0,lazy_journal_init=0",str(p)])
            m=b.build_map(p,archive)
            self.assertEqual(m["version"],3)
            index.write_text(json.dumps(m))
            mapped,hashes=d.rootfs_map(index,p.stat().st_size,require_hashes=True)
            members=d.indexed_members(index,archive,p.stat().st_size)
            with gzip.open(archive,"rb") as a,p.open("rb") as raw:
                while True:
                    expected=raw.read(d.CHUNK)
                    self.assertEqual(a.read(d.CHUNK),expected)
                    if not expected: break
            with archive.open("rb") as a,p.open("rb") as raw:
                for i in reversed(mapped):
                    data,packed=d.indexed_block(a,members[i],d.CHUNK,hashes[i])
                    raw.seek(i*d.CHUNK)
                    self.assertEqual(data,raw.read(d.CHUNK))
                    self.assertEqual(gzip.decompress(packed),data)
                with self.assertRaises(RuntimeError):
                    d.indexed_block(a,members[0],d.CHUNK,"0"*64)
            for entry in ([True,20],[-1,20],[0,17],[0,archive.stat().st_size+1]):
                bad=dict(m);bad["members"]=dict(m["members"]);bad["members"]["0"]=entry
                index.write_text(json.dumps(bad))
                with self.assertRaises(RuntimeError): d.indexed_members(index,archive,p.stat().st_size)
    def test_zero_member_reuse(self):
        import gzip, hashlib
        from unittest.mock import patch
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"image"; archive=Path(tmp)/"image.gz"
            chunk=8192
            data=bytearray(13*4096)
            data[3*chunk]=1
            p.write_bytes(data)
            # Zero first and allocated chunks must be mapped; nonzero free
            # data must not be omitted. Include a short final zero member.
            info="Block size: 4096\nBlock count: 13\nFree blocks: 11\n  Free blocks: 0-7, 10-12\n"
            expected=b"".join(gzip.compress(data[i:i+chunk],compresslevel=1,mtime=0)
                              for i in range(0,len(data),chunk))
            with patch.object(b,"CHUNK",chunk), patch.object(b.subprocess,"check_output",return_value=info):
                with patch.object(b.gzip,"compress",wraps=gzip.compress) as compress:
                    m=b.build_map(p,archive)
                    self.assertEqual(compress.call_count,5)
                self.assertEqual(m["mapped"],[0,3,4])
                self.assertEqual(archive.read_bytes(),expected)
                self.assertEqual(m["archive_bytes"],len(expected))
                self.assertEqual(m["sha256"],{str(i):hashlib.sha256(data[i*chunk:(i+1)*chunk]).hexdigest()
                                              for i in m["mapped"]})
                for i in m["mapped"]:
                    off,size=m["members"][str(i)]
                    self.assertEqual(gzip.decompress(expected[off:off+size]),data[i*chunk:(i+1)*chunk])
                plain=b.build_map(p)
                self.assertEqual(plain["mapped"],m["mapped"])
                self.assertEqual(plain["sha256"],m["sha256"])
    def test_batched_scan(self):
        mapped=[0,1,3,*range(10,46),1740]
        self.assertEqual(list(d.scan_ranges(mapped)),[(0,2),(3,1),(10,32),(42,4),(1740,1)])
        class Device:
            calls=[]
            def run(self,cmd,timeout):
                _,_,op,cid,start,count=cmd.split()
                assert op=="rootfs-scan" and cid=="a"*32
                self.calls.append((int(start),int(count)))
                return [f"BLOCK {i} "+f"{i:064x}" for i in range(int(start),int(start)+int(count))]
        dev=Device()
        self.assertEqual(list(d.scan_rootfs(dev,"a"*32,mapped)),mapped)
        self.assertEqual(dev.calls,list(d.scan_ranges(mapped)))
        for rows in ([],["BLOCK 2 "+"0"*64],["BLOCK 0 "+"z"*64],["BLOCK 0 "+"0"*64]*2):
            from unittest.mock import patch
            with patch.object(dev,"run",return_value=rows),self.assertRaises(RuntimeError):
                d.scan_rootfs(dev,"a"*32,[0])
    def test_timeout_names_command(self):
        from unittest.mock import patch
        r=d.EthernetRecovery(configure=False)
        with patch.object(d.socket,"socket",side_effect=TimeoutError("timed out")):
            with self.assertRaisesRegex(d.TransportInterrupted,"dump-info emmc: timed out"):
                r.lines("dump-info","emmc")
    def test_tcp(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp=Path(tmp)
            script=tmp/"fixture.sh"
            script.write_text("set -eu\ncase \"$1\" in\nhello) echo PB626-NCM-1;;\ntest) head -c 4194304 >\""+str(tmp/"payload")+"\"; test \"$(wc -c <'"+str(tmp/"payload")+"')\" = 4194304; echo TRANSFER_OK;;\n*) exit 9;;\nesac\n")
            with socket.socket() as s:
                s.bind(("127.0.0.1",0)); port=s.getsockname()[1]
            executable=tmp/"netd"
            subprocess.check_call(["gcc","-O2","-Wall","-Wextra","-Werror",
                '-DPB626_NET_ADDR="127.0.0.1"','-DPB626_NET_PEER="127.0.0.1"',
                '-DPB626_NET_DEV=""','-DPB626_NET_PORT='+str(port),
                '-DPB626_DISPATCH="'+str(script)+'"',
                str(ROOT/"scripts/restore/pb626-netd.c"),"-o",str(executable)])
            proc=subprocess.Popen([str(executable)])
            try:
                r=d.EthernetRecovery(configure=False,address="127.0.0.1",port=port)
                for _ in range(100):
                    try:
                        self.assertEqual(r.lines("hello"),["PB626-NCM-1"]); break
                    except OSError: time.sleep(.02)
                else: self.fail("TCP fixture not ready")
                data=os.urandom(d.CHUNK)
                self.assertEqual(r.lines("test",d.sha(data),payload=data),["TRANSFER_OK"])
                self.assertEqual((tmp/"payload").read_bytes(),data)
                with self.assertRaises(RuntimeError): r.lines("invalid")
            finally:
                proc.terminate(); proc.wait(timeout=5)
if __name__=="__main__": unittest.main()
