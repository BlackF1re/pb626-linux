#!/usr/bin/env python3
"""Real Xorg dummy resize and fresh private inetd VNC handshakes.
No real desktop, no TCP listeners, no production PINs.
"""
import ctypes as C
import os
from pathlib import Path
import secrets
import socket
import struct
import subprocess as S
import sys
import tempfile
import time

X=C.CDLL("libX11.so.6")
R=C.CDLL("libXrandr.so.2")
P,U,I=C.c_void_p,C.c_ulong,C.c_int
X.XOpenDisplay.argtypes=[C.c_char_p]; X.XOpenDisplay.restype=P
X.XDefaultRootWindow.argtypes=[P]; X.XDefaultRootWindow.restype=U
X.XSync.argtypes=[P,I]; X.XCloseDisplay.argtypes=[P]
R.XRRGetScreenInfo.argtypes=[P,U]; R.XRRGetScreenInfo.restype=P
class Size(C.Structure):
    _fields_=[("width",I),("height",I),("mwidth",I),("mheight",I)]
R.XRRConfigSizes.argtypes=[P,C.POINTER(I)]
R.XRRConfigSizes.restype=C.POINTER(Size)
R.XRRSetScreenConfig.argtypes=[P,P,U,I,C.c_ushort,U]
R.XRRSetScreenConfig.restype=I
R.XRRFreeScreenConfigInfo.argtypes=[P]

def resize(display,w,h):
    d=X.XOpenDisplay(display.encode()); assert d
    root=X.XDefaultRootWindow(d)
    conf=R.XRRGetScreenInfo(d,root); assert conf
    try:
        n=I(); sizes=R.XRRConfigSizes(conf,C.byref(n))
        k=next(i for i in range(n.value) if (sizes[i].width,sizes[i].height)==(w,h))
        assert R.XRRSetScreenConfig(d,conf,root,k,1,0)==0
        X.XSync(d,0)
    finally:
        R.XRRFreeScreenConfigInfo(conf); X.XCloseDisplay(d)

def read(s,n):
    b=b""
    while len(b)<n:
        part=s.recv(n-len(b))
        assert part,"connection closed"
        b+=part
    return b

def geometry(port):
    with socket.socket(socket.AF_UNIX) as s:
        s.settimeout(2)
        s.connect(str(port))
        assert read(s,12)==b"RFB 003.003\n"
        s.sendall(b"RFB 003.003\n")
        assert read(s,4)==b"\0\0\0\1"
        s.sendall(b"\1")
        data=read(s,24)
        read(s,struct.unpack("!I",data[20:24])[0])
        s.shutdown(socket.SHUT_RDWR)
        return struct.unpack("!HH",data[:4])

def await_geometry(port,want,process):
    last=None
    for _ in range(40):
        assert process.poll() is None
        try:
            last=geometry(port)
            if last==want:return
        except (OSError,AssertionError):pass
        time.sleep(.15)
    raise AssertionError(f"expected {want}, last handshake {last}")

def stop(process):
    if process is None:return
    if process.poll() is None:process.terminate()
    try:process.wait(timeout=5)
    except S.TimeoutExpired:
        process.kill();process.wait()

def main():
    binary=str(Path(sys.argv[1]).resolve())
    display=":87"
    assert not Path("/tmp/.X87-lock").exists()
    assert not Path("/tmp/.X11-unix/X87").exists()
    with tempfile.TemporaryDirectory() as path:
        p=Path(path); auth=p/"auth";auth.touch(mode=0o600)
        S.run(["xauth","-f",str(auth),"add",display,"MIT-MAGIC-COOKIE-1",secrets.token_hex(16)],check=True)
        (p/"xorg.conf").write_text('''Section "Device"
 Identifier "Dummy"
 Driver "dummy"
 VideoRam 16384
EndSection
Section "Monitor"
 Identifier "Monitor"
 HorizSync 5.0-1000.0
 VertRefresh 5.0-200.0
 Modeline "760x1024" 70 760 800 880 960 1024 1025 1028 1050
 Modeline "1024x760" 70 1024 1060 1140 1220 760 761 764 790
EndSection
Section "Screen"
 Identifier "Screen"
 Device "Dummy"
 Monitor "Monitor"
 DefaultDepth 16
 SubSection "Display"
  Depth 16
  Modes "760x1024" "1024x760"
  Virtual 1024 1024
 EndSubSection
EndSection
''')
        env=dict(os.environ,DISPLAY=display,XAUTHORITY=str(auth))
        os.environ.update(DISPLAY=display,XAUTHORITY=str(auth))
        v=None
        with (p/"xorg.log").open("w") as xlog,(p/"vnc.log").open("w") as vlog:
            x=S.Popen(["Xorg",display,"-config",str(p/"xorg.conf"),"-logfile",str(p/"server.log"),"-auth",str(auth),"-nolisten","tcp","-noreset","-novtswitch","-sharevts"],stdout=xlog,stderr=S.STDOUT,env=env)
            try:
                for _ in range(40):
                    assert x.poll() is None
                    d=X.XOpenDisplay(display.encode())
                    if d:X.XCloseDisplay(d);break
                    time.sleep(.1)
                else:raise RuntimeError("Xorg unavailable")
                p.chmod(0o755)
                private=p/"private";private.mkdir(mode=0o750)
                port=private/"desktop.sock"
                v=S.Popen([binary,str(port),"x11vnc","-norc","-display",display,"-auth",str(auth),
                    "-inetd","-once","-nopw","-safer","-rfbversion","3.3",
                    "-xrandr","newfbsize","-noshm","-noxrecord","-nosel","-noclipboard",
                    "-wait","100","-defer","100"],stdout=vlog,stderr=S.STDOUT,env=env)
                await_geometry(port,(760,1024),v)
                assert (port.stat().st_mode & 0o777)==0o660
                assert not S.check_output(["ss","-ltnH"],text=True).strip(),"unexpected TCP listener"
                S.run(["runuser","-u","nobody","--",sys.executable,"-c",
                    "import socket,sys; s=socket.socket(socket.AF_UNIX); "
                    "\ntry: s.connect(sys.argv[1])"
                    "\nexcept PermissionError: sys.exit(0)"
                    "\nelse: sys.exit(1)",str(port)],check=True)
                for want in [(1024,760),(760,1024)]:
                    time.sleep(.3)
                    resize(display,*want)
                    await_geometry(port,want,v)
                    print("VNC fresh handshake:",want,flush=True)
                stop(v)
                assert v.returncode==0
                assert not port.exists()
                assert not S.check_output(["ss","-ltnH"],text=True).strip()
                print("Private VNC socket removed; no TCP listeners")
                # Real RFB pointer messages reset input-idle, framebuffer
                # requests alone do not. Use a short test-only timeout.
                idle_env=dict(env,PB626_RDP_IDLE_SECONDS="4")
                v=S.Popen([binary,str(port),"x11vnc","-norc","-display",display,"-auth",str(auth),
                    "-inetd","-once","-nopw","-safer","-rfbversion","3.3",
                    "-xrandr","newfbsize","-noshm","-noxrecord","-nosel","-noclipboard",
                    "-allowedcmds","pipeinput","-pipeinput",f"tee:{binary} --input-activity",
                    "-wait","100","-defer","100"],stdout=vlog,stderr=S.STDOUT,env=idle_env)
                for _ in range(40):
                    if port.exists():break
                    time.sleep(.1)
                with socket.socket(socket.AF_UNIX) as client:
                    client.settimeout(5);client.connect(str(port))
                    assert read(client,12)==b"RFB 003.003\\n"
                    client.sendall(b"RFB 003.003\\n")
                    assert read(client,4)==b"\\0\\0\\0\\1"
                    client.sendall(b"\\1")
                    data=read(client,24);read(client,struct.unpack("!I",data[20:24])[0])
                    marker=Path(str(port)+".activity");session=Path(str(port)+".session")
                    assert session.exists()
                    for i in range(3):
                        time.sleep(2);client.sendall(struct.pack("!BBHH",5,0,20+i,20+i))
                        for _ in range(20):
                            if marker.exists():break
                            time.sleep(.05)
                        assert marker.exists() and session.exists()
                    # No user input. Frame polling is not input activity.
                    for _ in range(8):
                        if not session.exists():break
                        try:client.sendall(struct.pack("!BBHHHH",3,1,0,0,10,10))
                        except OSError:break
                        time.sleep(1)
                    assert not session.exists()
                stop(v)
                assert "input idle timeout" in (p/"vnc.log").read_text()
                print("Remote input-idle resets on pointer events and ignores framebuffer requests: OK")
            except BaseException:
                print((p/"vnc.log").read_text()[-6000:],file=sys.stderr)
                raise
            finally:
                stop(v);stop(x)

if __name__=="__main__":
    main()
