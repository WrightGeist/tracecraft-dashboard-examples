"""Regenerate checked-in Barlow LVGL fonts. Requires fonttools and lv_font_conv 1.5.3."""
import argparse
import json
import subprocess
from pathlib import Path
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[1]

def tabular_font(source, destination):
    font = TTFont(source)
    substitutions = {}
    gsub = font['GSUB'].table
    for record in gsub.FeatureList.FeatureRecord:
        if record.FeatureTag == 'tnum':
            for index in record.Feature.LookupListIndex:
                for subtable in gsub.LookupList.Lookup[index].SubTable:
                    substitutions.update(subtable.mapping)
    for table in font['cmap'].tables:
        if table.isUnicode():
            for code, glyph in list(table.cmap.items()):
                table.cmap[code] = substitutions.get(glyph, glyph)
    cmap = font.getBestCmap()
    assert len({font['hmtx'][cmap[ord(c)]][0] for c in '0123456789'}) == 1
    # Internal conversion derivative, renamed rather than redistributing a modified
    # upstream font under its original family name.
    for name in font['name'].names:
        if name.nameID in (1, 3, 4, 6, 16):
            name.string = 'P4TelemetryTabular'.encode(name.getEncoding())
    font.save(destination)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--converter', required=True, help='Path to lv_font_conv.js (1.5.3)')
    args = parser.parse_args()
    build = ROOT / '.font-build'
    build.mkdir(exist_ok=True)
    for weight in ('Bold', 'SemiBold'):
        tabular_font(ROOT / 'fonts' / f'BarlowSemiCondensed-{weight}.ttf', build / f'{weight}.ttf')
    for spec in json.loads((ROOT / 'fonts/manifest.json').read_text()):
        command = ['node', str(Path(args.converter).resolve()), '--font', f'.font-build/{spec["weight"]}.ttf',
                   '-r', spec['range'], '--size', str(spec['size']), '--bpp', '4',
                   '--format', 'lvgl', '--no-compress', '--no-kerning', '-o', spec['output']]
        subprocess.run(command, cwd=ROOT, check=True)
        print(spec['output'])

if __name__ == '__main__':
    main()
