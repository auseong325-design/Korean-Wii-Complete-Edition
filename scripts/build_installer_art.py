"""Build the small embedded glyph atlas and channel pictograms used by the Wii installer."""
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools/channel-python'))
from PIL import Image, ImageDraw, ImageFont
SRC = ROOT / 'homebrew/kwce-installer-rc/source'
REF = ROOT / 'workspace/channels/forecast/references'


def icons():
    # Each line describes one 28-unit pictogram. Supersample for television output.
    shapes = [
        ['e 13 2 23 12', 'e 3 11 15 22', 'e 10 7 22 22', 'e 16 13 26 22', 'r 8 16 22 22'],  # weather
        ['b 3 5 25 24', 'r 6 9 13 15', 'l 16 10 22 10', 'l 16 14 22 14', 'l 6 19 22 19'],
        ['b 3 13 25 24', 'l 8 16 20 16', 'l 9 8 13 12 21 3'],  # ballot
        ['e 9 4 18 13', 'e 4 15 23 26'],  # Mii
        ['l 2 14 14 4 26 14', 'b 6 12 22 24', 'r 12 17 16 24'],
        ['b 2 5 26 22', 'p 12 9 12 18 19 13', 'l 9 25 19 25'],  # Nintendo channel
        ['b 4 3 24 25', 'e 8 7 14 13', 'l 8 18 20 18', 'l 8 21 16 21'],
        ['o 3 3 25 25', 'o 9 3 19 25', 'l 4 14 24 14'],  # internet
        ['p 14 2 18 10 27 11 20 17 22 26 14 21 6 26 8 17 1 11 10 10'],
        ['b 2 4 26 23', 'e 17 7 21 11', 'l 4 20 11 12 17 18 20 15 25 20'],
        ['l 6 3 6 12 12 12 12 3', 'l 9 3 9 25', 'l 21 3 17 13 21 13 21 25'],
        ['b 10 2 18 16', 'l 6 12 6 15 9 20 18 20 22 15 22 12', 'l 14 20 14 25', 'l 9 25 19 25'],
        ['o 2 2 26 26', 'o 11 11 17 17', 'l 5 13 12 5'],  # DVD
        ['b 2 8 26 23', 'l 9 2 14 8 20 2', 'l 8 26 20 26'],
    ]
    data = bytearray()
    for shape in shapes:
        im = Image.new('L', (112, 112))
        draw = ImageDraw.Draw(im)
        for item in shape:
            kind, *points = item.split()
            xy = [int(v) * 4 for v in points]
            if kind == 'l':
                draw.line(xy, fill=255, width=8, joint='curve')
            elif kind == 'p':
                draw.polygon(xy, fill=255)
            elif kind in ('b', 'r'):
                draw.rounded_rectangle(xy, radius=5, fill=255 if kind == 'r' else None, outline=255, width=8)
            else:
                draw.ellipse(xy, fill=255 if kind == 'e' else None, outline=255, width=8)
        data.extend(im.resize((28, 28), Image.Resampling.LANCZOS).tobytes())
    return data


def main():
    fontpath = REF / 'NotoSansKR.ttf'
    if hashlib.sha256(fontpath.read_bytes()).hexdigest() != '194018e6b2b293a7964f037b25c0249ce1418bc9ab3c971060a03aa57861e252':
        raise ValueError('installer font source differs')
    text = ''.join(p.read_text(encoding='utf-8') for p in sorted(SRC.glob('*.c')))
    codes = sorted(set(range(32, 127)) | {ord(c) for c in text if 127 < ord(c) <= 65535})
    data = bytearray(struct.pack('>H', len(codes)))
    data.extend(struct.pack(f'>{len(codes)}H', *codes))
    for size, width, height in [(15, 18, 20), (22, 24, 28)]:
        font = ImageFont.truetype(str(fontpath), size)
        font.set_variation_by_axes([550])
        for code in codes:
            ch = chr(code)
            im = Image.new('L', (width, height))
            ImageDraw.Draw(im).text((0, size + 1), ch, font=font, fill=255, anchor='ls')
            raw = im.tobytes()
            data.append(round(font.getlength(ch)))
            data.extend((a & 240) | (b >> 4) for a, b in zip(raw[::2], raw[1::2]))
    data.extend(icons())
    data.extend((REF / 'NotoSansKR-OFL.txt').read_bytes())
    (SRC / 'ui-art.bin').write_bytes(data)
    print(f'{len(codes)} glyphs, {len(data):,} bytes including icon masks and OFL notice')


if __name__ == '__main__':
    main()
