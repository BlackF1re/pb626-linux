"""Compose V6 original turntable PNGs into a 1280x560 banner. No frame retiming.
Usage: python compose.py /path/to/original/frames [title]
"""
from pathlib import Path
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import binary_fill_holes, binary_dilation, gaussian_filter
OUT=Path(__file__).resolve().parent
src=Path(sys.argv[1]); title=sys.argv[2] if len(sys.argv)>2 else 'pb626-linux'
dst=OUT/'frames'; dst.mkdir(exist_ok=True)
W,H=1280,560
FONT='/usr/share/fonts/truetype/noto/NotoSansMono-Bold.ttf'
REG='/usr/share/fonts/truetype/noto/NotoSansMono-Medium.ttf'
base=Image.new('RGB',(W,H),'white'); d=ImageDraw.Draw(base)
d.rounded_rectangle((24,24,W-25,H-25),radius=28,outline='#cccccc',width=2)
d.text((88,188),'POCKETBOOK 626 PLUS / TOUCH LUX 3',font=ImageFont.truetype(REG,19),fill='#777777',anchor='ls')
d.text((84,277),title,font=ImageFont.truetype(FONT,82),fill='black',anchor='ls')
d.text((89,333),'Turn your e-reader into a Linux Pocket PC.',font=ImageFont.truetype(REG,25),fill='#444444',anchor='ls')
d.text((89,371),'Powered by Debian and Kaarne UI.',font=ImageFont.truetype(REG,25),fill='#555555',anchor='ls')
oldbg=np.array([239,239,235],dtype=np.float32)
for p in sorted(src.glob('*.png')):
    im=Image.open(p).convert('RGB').crop((700,0,1060,420))
    a=np.asarray(im,dtype=np.float32)
    opaque=binary_fill_holes(a.max(axis=2)<173)
    opaque=binary_dilation(opaque,iterations=1)
    weight=gaussian_filter(opaque.astype(np.float32),.65)[...,None]
    lifted=np.clip(a+255-oldbg,0,255)
    rgb=np.rint(a*weight+lifted*(1-weight)).astype('uint8')
    im=Image.fromarray(rgb).resize((432,504),Image.Resampling.LANCZOS)
    frame=base.copy(); frame.paste(im,(786,28)); ImageDraw.Draw(frame).rounded_rectangle((24,24,W-25,H-25),radius=28,outline='#cccccc',width=2)
    frame.save(dst/p.name,compress_level=3)
    if p.stem=='0000':frame.save(OUT/'header.png')
