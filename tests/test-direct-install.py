#!/usr/bin/env python3
"""Host-side direct-install contract tests (no hardware writes)."""
import gzip
import importlib.util
import io
import struct
import zlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("direct", ROOT/"scripts/installer/install-direct.py")
direct = importlib.util.module_from_spec(spec)
spec.loader.exec_module(direct)
serial_spec = importlib.util.spec_from_file_location('serial_recovery', ROOT/'scripts/installer/serial-recovery.py')
serial_recovery = importlib.util.module_from_spec(serial_spec)
serial_spec.loader.exec_module(serial_recovery)

class DirectInstallTests(unittest.TestCase):
    def test_shutdown_follows_final_identity_check(self):
        cid = 'a'*32
        recovery = Mock()
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp)/'install.journal'
            direct.journal(journal, 'writing', 'firmware')
            recovery.lines.return_value = ['CID='+'b'*32]
            with self.assertRaisesRegex(RuntimeError, 'Final identity check failed'):
                direct.finish_install(recovery, cid, journal, 'firmware')
            recovery.run.assert_not_called()
            self.assertEqual(journal.read_text(), 'writing\nfirmware\n')

            def poweroff(command):
                self.assertEqual(command, f'{direct.REMOTE} poweroff {cid}')
                self.assertEqual(journal.read_text(), 'verified\nfirmware\n')
                return ['PB626_POWEROFF_SCHEDULED']

            recovery.lines.return_value = ['CID='+cid]
            recovery.run.side_effect = poweroff
            direct.finish_install(recovery, cid, journal, 'firmware')
            recovery.run.assert_called_once()

            recovery.run.side_effect = direct.TransportInterrupted('offline')
            with self.assertRaisesRegex(RuntimeError, 'Firmware verified, but shutdown could not be confirmed'):
                direct.finish_install(recovery, cid, journal, 'firmware')
            self.assertEqual(journal.read_text(), 'verified\nfirmware\n')

    def test_raw_crc(self):
        payload = b'test'
        header = bytearray(64)
        struct.pack_into(">7I", header, 0, 0x27051956, 0, 0, len(payload),
                         0x40008000, 0x40008000, zlib.crc32(payload))
        struct.pack_into(">I", header, 4, zlib.crc32(header))
        raw = bytes(header) + payload + bytes(512-64-len(payload))
        direct.validate_raw(raw)
        for invalid in (raw[:64]+b'fail'+raw[68:], raw[:-1], raw[:-1]+b'1'):
            with self.assertRaises(RuntimeError):
                direct.validate_raw(invalid)

    def test_extent(self):
        self.assertEqual(direct.P1_BYTES, 7301234688)
        self.assertEqual(direct.EMMC_SECTORS, 15269888)
        self.assertEqual(direct.SECTOR, 512)
        self.assertEqual(direct.EMMC_BOOT_BYTES, 4194304)
        self.assertEqual(direct.ROOTFS_CHUNKS, 1741)
        self.assertEqual(direct.PARTITION_LAYOUT, [
            "1 1009664 14260224", "2 73728 65536", "8 275456 500736"])
        self.assertEqual(direct.PARTITIONS[0][1] + direct.PARTITIONS[0][2],
                         direct.EMMC_SECTORS)
        self.assertEqual(divmod(direct.P1_BYTES, direct.CHUNK), (1740,3145728))

    def test_stream_exact(self):
        data = b'a'*(direct.CHUNK+512)
        stream = gzip.GzipFile(fileobj=io.BytesIO(gzip.compress(data)))
        blocks = list(direct.image_blocks(stream, len(data)))
        self.assertEqual([i for i,b in blocks], [0,1])
        self.assertEqual(b''.join(b for i,b in blocks), data)
        for bad in (data[:-1], data+b'x'):
            with self.assertRaises(RuntimeError):
                list(direct.image_blocks(io.BytesIO(bad), len(data)))

    def test_block_encoding(self):
        data=b'abc'
        self.assertEqual(direct.chunk_payload(data), ('raw',data))
        data=b'x'*4096
        fmt,packed=direct.chunk_payload(data)
        self.assertEqual(fmt,'gzip')
        self.assertEqual(gzip.decompress(packed),data)
        self.assertEqual(direct.chunk_payload(data,packed),(fmt,packed))
        self.assertEqual(list(direct.image_blocks(io.BytesIO(b'abcde'),5,2)),
                         [(0,b'ab'),(1,b'cd'),(2,b'e')])

    def test_manifest(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)/'SHA256SUMS'
            h = '0'*64
            p.write_text(h+'  ./file\n')
            self.assertEqual(direct.manifest(p), {'file':h})
            for bad in ('../file','/file','./file\n'+h+'  file','././file',
                        'a//file','a/./file','file/','./'): 
                p.write_text(h+'  '+bad+'\n')
                with self.assertRaises(RuntimeError):
                    direct.manifest(p)

    def test_verified_bytes(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)/'raw-linux.img'
            p.write_bytes(b'original')
            sums = {p.name: direct.sha(b'original')}
            self.assertEqual(direct.verified_bytes(p, sums), b'original')
            p.write_bytes(b'changed')
            with self.assertRaisesRegex(RuntimeError, 'Invalid artifact: raw-linux.img'):
                direct.verified_bytes(p, sums)
            with self.assertRaises(RuntimeError):
                direct.verified_bytes(p, {})

    def test_write_frame(self):
        class Mock:
            def run(self, cmd, payload, timeout):
                self.cmd, self.payload = cmd, payload
                return ['PB626_WRITTEN']
        mock = Mock()
        data = b'\0'*4096
        direct.send_block(mock, 'a'*32, 'kernel', 0, data)
        self.assertEqual(gzip.decompress(mock.payload), data)
        self.assertIn(' write '+'a'*32+' kernel 0 gzip ', mock.cmd)
        self.assertTrue(mock.cmd.endswith(direct.sha(data)+' 4096'))

    def test_no_echo_marker(self):
        class Serial:
            def write(self, data):
                self.last = data
                return len(data)
            def flush(self): pass
        class Mock(serial_recovery.Recovery):
            def __init__(self):
                self.s = Serial()
                self.rows = None
            def line(self, deadline):
                if self.rows is None:
                    cmd = self.s.last.decode()
                    marker = cmd.split('PBEND_',1)[1].split('=',1)[0]
                    self.rows = iter(['echo PBEND_'+marker+'=%s','PBEND_'+marker+'=0'])
                return next(self.rows)
        self.assertEqual(len(Mock().run('true')),1)

if __name__ == '__main__':
    unittest.main()
