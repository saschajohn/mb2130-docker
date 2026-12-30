#!/usr/bin/env python3
"""Writes the PPD. Paper sizes come from src/gdi.c, so filter and PPD cannot disagree."""
import re, sys
label = dict(Letter='US Letter', Legal='US Legal', A4='A4', A5='A5', B5='B5 (JIS)', ISOB5='B5 (ISO)', Env10='Envelope #10',
  EnvDL='Envelope DL', Youkei4gou='Japanese Envelope You #4', Choukei3gou='Japanese Envelope Chou #3',
  Choukei4gou='Japanese Envelope Chou #4')
label.update({'16K': '16K 195x270mm', '85x13': '216x330mm', '85x134': '216x340mm'})
P = []
for m in re.finditer(r'\{ "(\w+)",\s*(.*?) \}', open(sys.argv[1]).read()):
    P.append((m[1], *map(int, m[2].split(','))))
assert len(P) == 14
o = []; w = o.append
w('''*PPD-Adobe: "4.3"
*FormatVersion: "4.3"
*FileVersion: "1.0"
*LanguageVersion: English
*LanguageEncoding: ISOLatin1
*PCFileName: "MB2100.PPD"
*Manufacturer: "Panasonic"
*Product: "(KX-MB2100series)"
*ModelName: "Panasonic KX-MB2100series"
*ShortNickName: "Panasonic KX-MB2100 native"
*NickName: "Panasonic KX-MB2100series, rastertomb2100 1.0"
*PSVersion: "(3010.000) 0"
*LanguageLevel: "3"
*ColorDevice: False
*DefaultColorSpace: Gray
*FileSystem: False
*Throughput: "24"
*LandscapeOrientation: Plus90
*TTRasterizer: Type42
*cupsVersion: 1.2
*cupsModelNumber: 2100
*cupsManualCopies: True
*cupsBackSide: Normal
*cupsFilter: "application/vnd.cups-raster 100 rastertomb2100"
''')
for key in 'PageSize', 'PageRegion':
    w(f'*OpenUI *{key}/Page Size: PickOne\n*OrderDependency: 10 AnySetup *{key}\n*Default{key}: A4')
    for p in P: w(f'*{key} {p[0]}/{label[p[0]]}: "<</PageSize[{p[1]} {p[2]}]/ImagingBBox null>>setpagedevice"')
    w(f'*CloseUI: *{key}\n')
w('*DefaultImageableArea: A4')
for n, pw, ph, code, W, H, L, *_ in P:
    rows = int(ph * 600 / 72 + .5); top = 100 + max(0, rows - H - 200)
    f = lambda px: f'{px * .12:.2f}'
    w(f'*ImageableArea {n}/{label[n]}: "{f(L)} {f(rows - top - H)} {f(L + W)} {f(rows - top)}"')
w('\n*DefaultPaperDimension: A4')
for p in P: w(f'*PaperDimension {p[0]}/{label[p[0]]}: "{p[1]} {p[2]}"')
def ui(key, title, default, order, choices, kind='PickOne'):
    w(f'\n*OpenUI *{key}/{title}: {kind}\n*OrderDependency: {order} AnySetup *{key}\n*Default{key}: {default}')
    for c, t, code in choices: w(f'*{key} {c}/{t}: "{code}"')
    w(f'*CloseUI: *{key}')
sp = lambda s: f'<<{s}>>setpagedevice'
ui('ColorModel', 'Color Mode', 'Gray', 10, [('Gray', 'Grayscale', sp('/cupsColorSpace 1/cupsBitsPerColor 8/cupsColorOrder 0'))])
ui('Resolution', 'Print Quality', '600dpi', 20, [('600dpi', 'Standard (600 dpi)', sp('/HWResolution[600 600]')), ('300dpi', 'Draft (300 dpi)', sp('/HWResolution[300 300]'))])
ui('InputSlot', 'Paper Source', 'Tray1', 30, [('Tray1', 'Input Tray (#1)', sp('/MediaPosition 0')), ('Manual', 'Manual Tray (#2)', sp('/MediaPosition 1'))])
ui('MediaType', 'Media Type', 'Plain', 40, [(c, t, sp(f'/MediaType({c})')) for c, t in [('Plain', 'Plain Paper'), ('ThinPaper', 'Thin Paper'), ('ThickPaper', 'Thick Paper'), ('Label', 'Label'), ('Envelope', 'Envelope')]])
ui('Duplex', '2-Sided Printing', 'DuplexNoTumble', 50, [('None', 'Off', sp('/Duplex false')), ('DuplexNoTumble', 'Long Edge (Portrait)', sp('/Duplex true/Tumble false')), ('DuplexTumble', 'Short Edge (Landscape)', sp('/Duplex true/Tumble true'))])
ui('TonerSave', 'Toner Save', 'False', 60, [('True', 'On', sp('/cupsInteger0 1')), ('False', 'Off', sp('/cupsInteger0 0'))], 'Boolean')
w('')
for p in P:
    if not p[9]:
        for d in 'DuplexNoTumble', 'DuplexTumble': w(f'*UIConstraints: *PageSize {p[0]} *Duplex {d}\n*UIConstraints: *Duplex {d} *PageSize {p[0]}')
for m in 'ThickPaper', 'Label':
    for d in 'DuplexNoTumble', 'DuplexTumble': w(f'*UIConstraints: *MediaType {m} *Duplex {d}\n*UIConstraints: *Duplex {d} *MediaType {m}')
w('\n*DefaultFont: Courier')
for f in 'Courier Courier-Bold Courier-BoldOblique Courier-Oblique Helvetica Helvetica-Bold Helvetica-BoldOblique Helvetica-Oblique Symbol Times-Bold Times-BoldItalic Times-Italic Times-Roman'.split():
    e, c = ('Special', 'Special') if f == 'Symbol' else ('Standard', 'Standard')
    w(f'*Font {f}: {e} "(001.000)" {c} ROM')
w('*% End of file')
print('\n'.join(o))
