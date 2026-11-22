from pathlib import Path
import json

root = Path(__file__).resolve().parents[1]
template = root / 'host/prototype/template.html'
source = json.loads((root / 'docs/design/screens.json').read_text())
payload = json.dumps(source, ensure_ascii=False).replace('</', r'<\/')
fragment = template.read_text()
if fragment.count('__SCREENS_JSON__') != 1:
    raise SystemExit('Expected exactly one screen data placeholder')
fragment = fragment.replace('__SCREENS_JSON__', payload)
face = (root / 'docs/design/assets/core-face.svg').read_text().replace('<svg ', '<svg class="hs-face" aria-hidden="true" ', 1)
face = face.replace('#f4f0e5', 'var(--hs-board, #f4f0e5)').replace('#af332c', 'var(--hs-red, #af332c)')
if fragment.count('__FACEPLATE__') != 1:
    raise SystemExit('Expected exactly one faceplate placeholder')
fragment = fragment.replace('__FACEPLATE__', face)
document = ('<!doctype html><html lang="zh-CN"><head><meta charset="utf-8">'
            '<meta name="viewport" content="width=device-width,initial-scale=1">'
            '<title>HiSpark-Badge 交互演示</title>'
            '<style>body{margin:0;padding:24px;background:#f5f1e8}main{max-width:980px;margin:auto}</style>'
            '</head><body><main>' + fragment + '</main></body></html>')
output = root / 'host/prototype/index.html'
output.write_text(document)
print(f'Generated {output.relative_to(root)}')
