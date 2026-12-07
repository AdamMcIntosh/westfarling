#!/usr/bin/env python3
"""Create synthetic preview-audit files in a NEW directory; never opens viewers.

Usage: python tests/manual/preview-fixtures.py /tmp/westfarthing-preview-audit
Optional ImageMagick and FFmpeg add image/video fixtures. LibreOffice adds a
Writer-exported DOCX, two-sheet ODS/XLSX, two-slide ODP/PPTX, and a two-page PDF.
The minimal hand-built DOCX remains for comparison. No user files are read.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import wave
import zipfile
import zlib

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory', type=Path)
args = parser.parse_args()
root = args.directory.absolute()
root.mkdir(mode=0o700, parents=False, exist_ok=False)

(root / '01-text.txt').write_text('Westfarthing preview audit\nSynthetic UTF-8 text: café — 日本語.\n')
(root / '02-markdown.md').write_text('# Preview audit\n\n**Bold text**, a list, and a table:\n\n- First\n- Second\n\n| Tool | Purpose |\n| --- | --- |\n| Lynx | Preview |\n')
(root / '03-static.html').write_text('<!doctype html><html><head><title>Preview audit</title></head><body><h1>Preview audit</h1><p><strong>Bold text</strong> and a simple table.</p><table><tr><th>Tool</th><th>Purpose</th></tr><tr><td>Lynx</td><td>Preview</td></tr></table></body></html>')
(root / '04-vector.svg').write_text('<svg xmlns="http://www.w3.org/2000/svg" width="480" height="300"><rect width="480" height="300" fill="#203c29"/><circle cx="100" cy="150" r="60" fill="#dbbd78"/><text x="180" y="155" fill="white" font-size="26">Preview audit</text></svg>')

def chunk(kind, data):
    return struct.pack('!I', len(data)) + kind + data + struct.pack('!I', zlib.crc32(kind + data) & 0xffffffff)

width, height = 480, 300
pixels = b''.join(b'\0' + b''.join(bytes((30 + x * 180 // width, 50 + y * 150 // height, 100)) for x in range(width)) for y in range(height))
(root / '05-image.png').write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('!2I5B', width, height, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(pixels)) + chunk(b'IEND', b''))
if shutil.which('magick'):
    for name in ['06-image.jpg', '07-image.webp', '08-image.bmp']:
        subprocess.run(['magick', str(root / '05-image.png'), str(root / name)], check=True)
    subprocess.run(['magick', '-delay', '50', str(root / '05-image.png'), '(', str(root / '05-image.png'), '-negate', ')', '-loop', '0', str(root / '09-animation.gif')], check=True)

objects = [b'<< /Type /Catalog /Pages 2 0 R >>', b'<< /Type /Pages /Kids [3 0 R] /Count 1 >>', b'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 480 300] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>', b'<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>']
stream = b'BT /F1 24 Tf 40 230 Td (Westfarthing PDF preview audit) Tj ET'
objects.append(b'<< /Length ' + str(len(stream)).encode() + b' >>\nstream\n' + stream + b'\nendstream')
pdf = b'%PDF-1.4\n'
offsets = [0]
for number, obj in enumerate(objects, 1):
    offsets.append(len(pdf))
    pdf += f'{number} 0 obj\n'.encode() + obj + b'\nendobj\n'
xref = len(pdf)
pdf += b'xref\n0 6\n0000000000 65535 f \n' + b''.join(f'{o:010d} 00000 n \n'.encode() for o in offsets[1:])
pdf += b'trailer\n<< /Size 6 /Root 1 0 R >>\nstartxref\n' + str(xref).encode() + b'\n%%EOF\n'
(root / '10-document.pdf').write_bytes(pdf)
with wave.open(str(root / '11-silent-audio.wav'), 'wb') as audio:
    audio.setparams((1, 2, 16000, 0, 'NONE', 'not compressed'))
    audio.writeframes(b'\0' * 16000 * 2 * 2)
if shutil.which('ffmpeg'):
    subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-f', 'lavfi', '-i', 'testsrc2=size=480x300:rate=12', '-t', '3', '-an', '-c:v', 'libx264', '-pix_fmt', 'yuv420p', str(root / '12-silent-video.mp4')], check=True)

with zipfile.ZipFile(root / '13-document.docx', 'w') as doc:
    doc.writestr('[Content_Types].xml', '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>')
    doc.writestr('_rels/.rels', '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>')
    doc.writestr('word/document.xml', '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Westfarthing DOCX preview audit</w:t></w:r></w:p><w:sectPr/></w:body></w:document>')
with zipfile.ZipFile(root / '14-document.odt', 'w') as doc:
    doc.writestr('mimetype', 'application/vnd.oasis.opendocument.text')
    doc.writestr('META-INF/manifest.xml', '<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.2"><manifest:file-entry manifest:full-path="/" manifest:media-type="application/vnd.oasis.opendocument.text"/><manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/></manifest:manifest>')
    doc.writestr('content.xml', '<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" office:version="1.2"><office:body><office:text><text:p>Westfarthing ODT preview audit</text:p></office:text></office:body></office:document-content>')
(root / '15-corrupt.png').write_bytes(b'\x89PNG\r\n\x1a\nBROKEN')
(root / '16-unknown.bin').write_bytes(bytes(range(256)) * 4)
(root / '17-large-text.txt').write_bytes(b'Preview audit: bounded text fixture.\n' * 60000 + b'END-OF-FILE-MARKER\n')
(root / '18-corrupt.pdf').write_bytes(b'%PDF-1.4\nBROKEN\n%%EOF')
# A minimal OOXML package can expose stricter parser assumptions. Also test a
# document exported by a real office suite, using an isolated temporary profile.
if shutil.which('libreoffice'):
    with tempfile.TemporaryDirectory(prefix='westfarthing-office-audit-') as temp:
        work = Path(temp)
        subprocess.run(['libreoffice', '-env:UserInstallation=' + (work / 'profile').as_uri(),
                        '--headless', '--convert-to', 'docx', '--outdir', str(work),
                        str(root / '14-document.odt')], check=True, timeout=60)
        shutil.copyfile(work / '14-document.docx', root / '19-writer-document.docx')

# Real-suite exports distinguish parser gaps from incomplete hand-built packages.
# Flat ODF inputs stay in the disposable profile directory, outside the manifest.
if shutil.which('libreoffice'):
    with tempfile.TemporaryDirectory(prefix='westfarthing-office-extended-') as temp:
        work = Path(temp)
        namespaces = ('xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" '
                      'xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0" '
                      'xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" '
                      'xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" '
                      'xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" '
                      'xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" '
                      'xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" '
                      'xmlns:of="urn:oasis:names:tc:opendocument:xmlns:of:1.2"')
        sheet = ('<office:document ' + namespaces + ' office:version="1.2" '
                 'office:mimetype="application/vnd.oasis.opendocument.spreadsheet">'
                 '<office:body><office:spreadsheet>')
        for name in ('First sheet', 'Second sheet'):
            sheet += (f'<table:table table:name="{name}"><table:table-row>'
                      f'<table:table-cell office:value-type="string"><text:p>{name}</text:p></table:table-cell>'
                      '<table:table-cell office:value-type="float" office:value="7"><text:p>7</text:p></table:table-cell>'
                      '<table:table-cell table:formula="of:=[.B1]*3" office:value-type="float" office:value="21"><text:p>21</text:p></table:table-cell>'
                      '</table:table-row></table:table>')
        sheet += '</office:spreadsheet></office:body></office:document>'
        (work / 'sheets.fods').write_text(sheet, encoding='utf-8')
        slides = ('<office:document ' + namespaces + ' office:version="1.2" '
                  'office:mimetype="application/vnd.oasis.opendocument.presentation">'
                  '<office:automatic-styles><style:page-layout style:name="Layout">'
                  '<style:page-layout-properties fo:page-width="28cm" fo:page-height="21cm" style:print-orientation="landscape"/>'
                  '</style:page-layout></office:automatic-styles>'
                  '<office:master-styles><style:master-page style:name="Default" style:page-layout-name="Layout"/></office:master-styles>'
                  '<office:body><office:presentation>')
        for number in (1, 2):
            slides += (f'<draw:page draw:name="Slide {number}" draw:master-page-name="Default">'
                       '<draw:frame svg:x="2cm" svg:y="2cm" svg:width="24cm" svg:height="12cm">'
                       f'<draw:text-box><text:p>Westfarthing slide {number}</text:p>'
                       f'<text:p>Distinct page marker: PAGE-{number}</text:p></draw:text-box>'
                       '</draw:frame></draw:page>')
        slides += '</office:presentation></office:body></office:document>'
        (work / 'slides.fodp').write_text(slides, encoding='utf-8')
        for source, extension, target in (
            ('sheets.fods', 'ods', '20-spreadsheet.ods'),
            ('sheets.fods', 'xlsx', '21-spreadsheet.xlsx'),
            ('slides.fodp', 'odp', '22-presentation.odp'),
            ('slides.fodp', 'pptx', '23-presentation.pptx'),
            ('slides.fodp', 'pdf', '24-multipage.pdf'),
        ):
            subprocess.run(['libreoffice', '-env:UserInstallation=' + (work / 'profile').as_uri(),
                            '--headless', '--infilter=' + ('OpenDocument Presentation Flat XML' if source.endswith('.fodp') else 'OpenDocument Spreadsheet Flat XML'),
                            '--convert-to', extension, '--outdir', str(work),
                            str(work / source)], check=True, timeout=60)
            shutil.copyfile((work / source).with_suffix('.' + extension), root / target)
if shutil.which('ffmpeg'):
    subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-f', 'lavfi',
                    '-i', 'testsrc2=size=480x300:rate=24', '-t', '15', '-an',
                    '-c:v', 'libx264', '-pix_fmt', 'yuv420p',
                    str(root / '25-playback.mp4')], check=True, timeout=60)

manifest = {p.name: {'bytes': p.stat().st_size, 'sha256': hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(root.iterdir())}
(root / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
print(root)
print(f'{len(manifest)} fixtures created. WAV is silent; MP4 has no audio track.')
