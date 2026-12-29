"""Reproduce the colour swatches for A02. Read design boards, emit numbers only.
These are clusters of lit sRGB samples, not measured diffuse reflectances.
"""
import argparse
import json
from pathlib import Path
import numpy as np
from PIL import Image

# Interior sample windows avoid the board background. Each rectangle is [x0, y0, x1, y1].
WINDOWS = {
    'Bare': {
        'skin': [(307, 202, 441, 283), (337, 493, 415, 525)],
        'cheek': [(267, 369, 329, 417), (426, 370, 490, 414)],
        'brow': [(273, 292, 350, 311), (408, 291, 481, 310)],
        'lips': [(345, 462, 411, 485)], 'iris': [(306, 334, 324, 350), (435, 333, 452, 349)],
    },
    'Hair': {
        'hair': [(210, 240, 258, 316), (178, 430, 233, 536), (373, 113, 469, 148)],
        'cloth': [(240, 607, 311, 650), (506, 604, 581, 654), (279, 671, 342, 685)],
        'ribbon': [(90, 216, 160, 233), (54, 377, 92, 399)],
        'gilt': [(289, 87, 339, 103), (414, 660, 452, 687)],
    },
}

def clusters(samples, k=5):
    order = samples.mean(axis=1).argsort(kind='stable')
    center = samples[order[np.int32(np.linspace(.04, .96, k)*(len(samples)-1))]]
    for _ in range(60):
        label = ((samples[:,None,:]-center)**2).sum(axis=2).argmin(axis=1)
        new = np.array([samples[label==j].mean(axis=0) if (label==j).any() else c for j,c in enumerate(center)])
        if np.allclose(center, new, atol=.001, rtol=0):
            break
        center = new
    return np.rint(center[center.mean(axis=1).argsort()]).astype(int).tolist()

def read(boards):
    out = {}
    for name,components in WINDOWS.items():
        rgb = np.asarray(Image.open(boards/name/'A02.png').convert('RGB'), dtype=np.float64)
        if rgb.shape != (724,2172,3):
            raise ValueError('Use the original three-view boards')
        for key,boxes in components.items():
            out[key] = clusters(np.vstack([rgb[y:v,x:u].reshape(-1,3) for x,y,u,v in boxes]))
    return out

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('boards',type=Path)
    print(json.dumps(read(parser.parse_args().boards)))
