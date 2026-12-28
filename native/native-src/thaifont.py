"""สร้างฟอนต์ Tahoma ของ Wine ที่มีอักษรไทย
ใช้: thaifont.py <tahoma.ttf> <ฟอนต์ไทย> <ผลลัพธ์.ttf>"""
import sys
from fontTools.ttLib import TTFont
from fontTools.ttLib.scaleUpem import scale_upem
from fontTools import subset
from fontTools.merge import Merger
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.fontBuilder import FontBuilder

base_path, thai_path, out = sys.argv[1:4]
base = TTFont(base_path)
upem = base['head'].unitsPerEm

thai = TTFont(thai_path)
opts = subset.Options()
opts.layout_features = ['*']
opts.drop_tables += ['FFTM', 'DSIG', 'kern']
sub = subset.Subsetter(opts)
sub.populate(unicodes=range(0x0E01, 0x0E5C))
sub.subset(thai)

if 'CFF ' in thai:                      # แปลงเส้นโค้งแบบ OTF ให้เป็น TTF
    from fontTools.ttLib import newTable
    order = thai.getGlyphOrder()
    glyphs = thai.getGlyphSet()
    glyf = newTable('glyf')
    glyf.glyphOrder = order
    glyf.glyphs = {}
    for name in order:
        pen = TTGlyphPen(None)
        glyphs[name].draw(Cu2QuPen(pen, 1.0, reverse_direction=True))
        glyf.glyphs[name] = pen.glyph()
    del thai['CFF ']
    thai['glyf'] = glyf
    thai['loca'] = newTable('loca')
    for g in glyf.glyphs.values():
        g.recalcBounds(glyf)
    maxp = thai['maxp']
    maxp.tableVersion = 0x00010000
    maxp.maxZones = 1
    for k in ('maxTwilightPoints', 'maxStorage', 'maxFunctionDefs', 'maxInstructionDefs',
              'maxStackElements', 'maxSizeOfInstructions', 'maxComponentElements',
              'maxPoints', 'maxContours', 'maxCompositePoints', 'maxCompositeContours', 'maxComponentDepth'):
        setattr(maxp, k, 0)
    thai.sfntVersion = '\x00\x01\x00\x00'
    thai['post'].formatType = 2.0
    thai['post'].extraNames = []
    thai['post'].mapping = {}
    thai['head'].glyphDataFormat = 0
scale_upem(thai, upem)
thai.save(out + '.thai.ttf')

merged = Merger().merge([base_path, out + '.thai.ttf'])
# ให้บรรทัดสูงพอสำหรับสระล่างและวรรณยุกต์
t = TTFont(out + '.thai.ttf')
os2, hhea = merged['OS/2'], merged['hhea']
os2.usWinAscent = max(base['OS/2'].usWinAscent, t['head'].yMax)
os2.usWinDescent = max(base['OS/2'].usWinDescent, -t['head'].yMin)
hhea.ascent, hhea.descent = os2.usWinAscent, -os2.usWinDescent
os2.ulUnicodeRange1 |= 1 << 24          # Thai
os2.ulCodePageRange1 |= 1 << 16         # cp874
for tag in ("VDMX", "hdmx", "LTSH", "DSIG"):   # ตารางขนาดเดิมทำให้สระล่างถูกตัด
    if tag in merged:
        del merged[tag]
merged.save(out)
import os
os.remove(out + '.thai.ttf')
