"""Legacy Python serial shell transport for emergency compatibility testing.

The direct installer uses TCP; the independently packaged PowerShell serial
backup/restore tools remain the supported emergency path. This module retains
the former Python transport without importing it during normal installation.
"""
import base64
import re
import secrets
import time

def require(ok, message):
    if not ok:
        raise RuntimeError(message)


class Recovery:
    def __init__(self, port):
        import serial
        self.s = serial.Serial(port, 115200, timeout=0.5, write_timeout=30,
                               rtscts=False, dsrdtr=False)
        self.s.dtr = True
        self.s.rts = True
        self.buf = bytearray()
        self.s.reset_input_buffer()
        self.s.write(b'\n')
        self.s.flush()

    def close(self):
        self.s.close()

    def line(self, deadline):
        while time.monotonic() < deadline:
            i = self.buf.find(b'\n')
            if i >= 0:
                raw = bytes(self.buf[:i])
                del self.buf[:i+1]
                return raw.decode('ascii', errors='replace').strip()
            self.buf.extend(self.s.read(max(1, min(self.s.in_waiting, 65536))))
            require(len(self.buf) < 1024*1024, 'Missing recovery line delimiter')
        raise RuntimeError('Recovery response timeout; no automatic write retry')

    def run(self, cmd, payload=None, timeout=90):
        marker = 'PBEND_' + secrets.token_hex(8)
        line = "{}; printf '\\n{}=%s\\n' $?\n".format(cmd, marker)
        require(len(line) < 3500, 'Shell command too long')
        self.s.write(line.encode('ascii'))
        self.s.flush()
        deadline = time.monotonic()+timeout
        rows, sent = [], False
        while True:
            row = self.line(deadline)
            if row == 'PB626_READY':
                require(payload is not None and not sent, 'Unexpected binary request')
                for i in range(0, len(payload), 16384):
                    piece = payload[i:i+16384]
                    require(self.s.write(piece) == len(piece), 'Short serial write')
                self.s.flush()
                sent = True
            elif re.fullmatch(re.escape(marker)+r'=[0-9]+', row):
                require(row == marker+'=0' and (payload is None or sent),
                        'Recovery command failed: '+cmd+'\n'+'\n'.join(rows[-12:]))
                return rows
            elif row:
                rows.append(row)

    def read_range(self, path, offset, size):
        # Text-only reads avoid interleaving character buffers and binary CDC frames.
        require(offset % 512 == 0 and size > 0, 'Invalid read range')
        out = bytearray()
        while len(out) < size:
            n = min(32768, ((size-len(out)+511)//512)*512)
            begin, end = 'PBDATA_'+secrets.token_hex(6), 'PBSTOP_'+secrets.token_hex(6)
            rows = self.run(
                "(set -o pipefail; printf '\\n{}\\n' && dd if={} bs=512 skip={} count={} status=none | base64 && printf '\\n{}\\n')"
                .format(begin, path, (offset+len(out))//512, n//512, end))
            require(begin in rows and end in rows, 'Missing text data framing')
            part = base64.b64decode(''.join(rows[rows.index(begin)+1:rows.index(end)]),
                                    validate=True)
            require(min(n, size-len(out)) <= len(part) <= n, 'Short/oversized read')
            out.extend(part)
        return bytes(out[:size])
