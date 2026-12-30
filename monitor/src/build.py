"""Bundle the offline monitor. Only Python's standard library is needed."""
from pathlib import Path
import base64
import json
import re
HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUTPUT = ROOT / 'ST2-Monitor.html'


def embedded(file, mime):
    encoded = base64.b64encode((HERE / file).read_bytes()).decode('ascii')
    return 'data:' + mime + ';base64,' + encoded


def font_css():
    faces = []
    for slug, family, scripts in (
        ('mr-dafoe', 'Mr Dafoe', ('latin',)),
        ('russo-one', 'Russo One', ('latin', 'cyrillic')),
    ):
        license_text = (HERE / 'fonts' / (slug + '-LICENSE.txt')).read_text('utf-8')
        faces.append('/* ' + license_text + ' */')
        for script in scripts:
            src = embedded(f'fonts/{slug}-{script}-400-normal.woff2', 'font/woff2')
            subset = 'unicode-range:U+0400-052F;' if script == 'cyrillic' else ''
            faces.append(f'@font-face{{font-family:"{family}";src:url("{src}") format("woff2");'
                         f'font-display:swap;{subset}}}')
    return '\n'.join(faces)


def build():
    # Preserve the device's actual nibble-packed sprites, including F2 orientation.
    fw = ROOT.parent / 'firmware/assets'
    source = (fw / 'mn_assets.h').read_text('utf-8') + (fw / 'mn_face_D.h').read_text('utf-8')
    parts = {}
    for key in ('tile_l', 'tile_c', 'tile_r', 'diode_rows', 'diode_index', 'palette', 'rows', 'index'):
        data = re.search(r'mn_' + key + r'\[\]\s*=\s*\{(.*?)\}', source, re.S)[1]
        numbers = [int(x, 0) for x in re.findall(r'0x[0-9a-fA-F]+|\d+', data)]
        parts[key] = numbers if key == 'palette' else base64.b64encode(bytes(numbers)).decode()
    def read(name):
        return (HERE / name).read_text('utf-8').strip()
    app = ['"use strict";', 'const sprites = ' + json.dumps(parts) + ';',
           'const scopeWindows = ' + read('scope_windows.json') + ';']
    app += [read(module+'.js') for module in
            ('i18n', 'protocol', 'data', 'demo', 'archive', 'plot', 'view', 'miami', 'scope_data')]
    app.append('const scopeDemo=null, hidApi=navigator.hid;')
    app += [read(module+'.js') for module in ('scope_single', 'scope', 'guide', 'app')]
    html = read('index.html').replace('/* STYLE */', font_css()+'\n'+read('style.css')+'\n'+read('scope.css')+'\n'+read('guide.css'))
    html = html.replace('<!-- SCOPE -->',read('scope.html'))
    html = html.replace('<!-- WORDMARK -->',read('wordmark.svg')).replace('/* APP */', '\n'.join(app))
    html = re.sub(r'src="(art/[\w-]+\.png)"',
                  lambda m: 'src="' + embedded(m[1], 'image/png') + '"', html)
    assert html.count('data:image/png;base64,') == 2
    assert html.count('</script>') == 1
    return html + '\n'


if __name__ == '__main__':
    OUTPUT.write_text(build(), 'utf-8', newline='\n')
    print(OUTPUT)
