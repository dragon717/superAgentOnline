"""Read the restricted, literal-only macro records shared with ResidentCards.h."""
import json
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[4] / 'Source/Aincrad/Play/AF/ResidentCards.inl'

def cards(path=SOURCE):
    if Path(path).suffix == '.json':
        return json.loads(Path(path).read_text(encoding='utf-8'))
    records = {}
    for raw in Path(path).read_text(encoding='utf-8').splitlines():
        line = raw.strip()
        if not line or line.startswith('//'):
            continue
        if not line.startswith('AF_') or not line.endswith(')'):
            raise ValueError(line)
        tag, _, body = line[3:-1].partition('(')
        key, _, data = body.partition(',')
        values = json.loads('[' + data + ']')
        if tag == 'CARD':
            code, name, pattern, style = values
            if int(key) != len(records) or code in records:
                raise ValueError(line)
            current = records[code] = dict(id=code, name=name, pattern=pattern, style=style,
                swatch={}, fit={}, face={'profile': [], 'mark': None}, detail={})
        elif tag == 'PROFILE':
            points = current['face']['profile']
            if int(key) != len(points) or len(values) != 3:
                raise ValueError(line)
            points.append(values)
        elif tag in ('FIT','FACE','DETAIL','SWATCH'):
            dst = current[tag.lower()]
            if key in dst and dst[key] is not None:
                raise ValueError(line)
            dst[key] = values[0] if len(values) == 1 else values
        else:
            raise ValueError(line)
    if len(records) != 8 or any(len(c['face']['profile']) != 16 or len(c['detail']) != 50 for c in records.values()):
        raise ValueError('Incomplete AF recipe')
    return records
