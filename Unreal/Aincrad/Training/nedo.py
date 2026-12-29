"""Fit the shared, rotationally equivariant cloth / strand update offline.

Usage: python3.13 Training/nedo.py path/to/checkpoints/2026-12-05.pt output.h
The reference network and its checkpoint are from zhojyu/nedo (Apache-2.0).
Only tensors are read. No Warp, CUDA, garment assets or Python in the game.
"""
import hashlib
import sys
from pathlib import Path

import torch as t
import torch.nn.functional as F

t.set_num_threads(3)
t.manual_seed(78113)
path = Path(sys.argv[1])
if hashlib.sha256(path.read_bytes()).hexdigest() != '2be06733c735120e89ad008b1a79e216290a3026db9b83d5cb6389e06b3c498f':
    raise ValueError('Expected the upstream 2026-12-05 checkpoint')
weights = t.load(path, map_location='cpu', weights_only=True)['network']


def teacher(x, adj, scale):
    # CPU tensor evaluation of the standalone repository's 9-channel checkpoint.
    def linear(a, key):
        return F.linear(a, weights[key + '.weight'], weights[key + '.bias'])

    def norm(a, key):
        return F.layer_norm(a, (96,), weights[key + '.weight'], weights[key + '.bias'])

    def mlp(a, key, act=F.silu):
        return linear(act(linear(a, key + '.0')), key + '.2')

    h = mlp(10 * t.tanh(x / 10), 'input_encoder')
    h = h + linear(adj @ norm(h, 'blocks.0.norm1'), 'blocks.0.projection')
    h = h + mlp(norm(h, 'blocks.0.norm2'), 'blocks.0.mlp', F.gelu)
    h = norm(h, 'output_norm')
    d = t.tanh(mlp(h, 'direction_head'))
    c = mlp(h.mean(1, keepdim=True), 'scale_head')
    step = (scale.log() + 2 * t.tanh(.5 * c) - 1).clamp(-20, 0).exp()
    return d * step, step


def limit(v, radius):
    return v * (radius / v.norm(dim=-1, keepdim=True).clamp_min(1.e-12)).clamp_max(1)


def field(rows, cols, batch):
    # Rest lengths and attachment masks vary across draped panels and rods.
    n = rows * cols
    y, x = t.meshgrid(t.arange(rows), t.arange(cols), indexing='ij')
    q = t.stack([x.flatten(), y.flatten(), t.zeros(n)], -1) * .026
    q = q.expand(batch, -1, -1).clone()
    q[:, :, 2] = t.randn(batch, 1) * .022 * t.sin(q[:, :, 1] * 23)
    q[:, :, 0] += .006 * t.randn(batch, 1) * (q[:, :, 1] * 19).sin()
    free = t.ones(batch, n, 1)
    free[:, :cols] = 0
    free[::2, -cols:] = 0
    edges = []
    for i in range(n):
        r, c = divmod(i, cols)
        for dr, dc, k in [(1, 0, 1.), (0, 1, .8), (1, 1, .32), (1, -1, .32),
                          (2, 0, .14), (0, 2, .14)]:
            if r + dr < rows and 0 <= c + dc < cols:
                edges.append((i, i + dr * cols + dc, k))
    a, b, stiffness = map(t.tensor, zip(*edges))
    adj = t.zeros(n, n)
    adj[a, b] = adj[b, a] = 1.
    adj /= adj.sum(1, keepdim=True)
    incidence = (F.one_hot(a, n) - F.one_hot(b, n)).float()
    rest = (incidence @ q).norm(dim=-1, keepdim=True)
    k = stiffness[None, :, None] * (.75 + .5 * t.rand(batch, len(edges), 1))
    inertia = (.035 + .17 * t.rand(batch, 1, 1))
    diag = (incidence.T.abs() @ k) + inertia
    start = (t.randn(batch, 1, 3) * .003 + .0014 * t.randn_like(q)) * free
    pos = q + start
    target = pos + free * .0007 * t.randn_like(pos)
    return q, free, adj, incidence, rest, k, inertia, diag, pos, target


@t.no_grad()
def samples(rows, cols, batch):
    _, free, adj, e, rest, k, inertia, diag, pos, target = field(rows, cols, batch)
    prev = delta = t.zeros_like(pos)
    scale = t.full((batch, 1, 3), .0001)
    prior = t.ones(batch, 1, 1)
    out = []
    for _ in range(8):
        edge = e @ pos
        elastic = k * (edge - rest * F.normalize(edge, dim=-1))
        grad = free * ((e.T @ elastic) + inertia * (pos - target)) / diag
        rms = (grad.square().sum((1, 2), keepdim=True) / (3 * free.sum(1, keepdim=True))).sqrt().clamp_min(1e-10)
        feat = t.stack((grad / rms, prev / rms, delta / prior, adj @ grad / rms), dim=2)
        change, scale = teacher(t.cat([grad / rms, prev / rms, delta / scale], dim=-1), adj, scale)
        change = limit(change / rms, 2.5) * free
        out.append((limit(feat, 6.), rms, change, edge, pos - target, k, rest, free, inertia))
        # Mix teacher and projected steps so the network sees imperfect histories too.
        fraction = t.rand(batch, 1, 1) * .8
        delta = fraction * change * rms - (1. - fraction) * grad
        prev, prior = grad, rms
        pos += delta
    return e, [t.cat(s) for s in zip(*out)]

# Mixing vectors rather than independent axes makes rotation commute with inference.
w = t.nn.Parameter(t.randn(6, 5) * .35)


def predict(x):
    h = t.einsum('sf,bnfc->bnsc', w[:, :4], x)
    h = h * (1 + h.square().mean(-1, keepdim=True)).rsqrt()
    return (h * w[:, 4, None]).sum(2)


def loss(e, batch):
    x, rms, teacher_step, edge, inertial, k, rest, free, mass = batch
    update = limit(predict(x), 2.5) * free

    def potential(d):
        stretch = (edge + e @ d).norm(dim=-1, keepdim=True) - rest
        return ((k * stretch.square()).sum(1) + mass[:, 0] * (inertial + d).square().sum((1, 2))[:, None])
    base = potential(t.zeros_like(update))
    ratio = potential(update * rms) / base.clamp_min(1.e-20)
    fit = F.smooth_l1_loss(update, teacher_step)
    return fit, ratio.mean()


train = [samples(6, 7, 128), samples(9, 1, 384)]
test = [samples(8, 8, 32), samples(13, 1, 64)]
opt = t.optim.Adam([w], lr=.018)
for i in range(2400):
    e, batch = train[i % 2]
    ix = t.randint(len(batch[0]), (32 if i % 2 == 0 else 72,))
    fit, ratio = loss(e, [v[ix] for v in batch])
    opt.zero_grad()
    (fit + (.02 if i < 500 else 2.0) * ratio).backward()
    opt.step()
    if i == 1800:
        opt.param_groups[0]['lr'] = .003
    if i in (499, 1199, 2399):
        with t.no_grad():
            for label, (edges, data) in zip(('panel', 'rod'), test):
                fit, ratio = loss(edges, data)
                print(i + 1, label, 'holdout teacher Huber', fit.item(), 'energy ratio', ratio.item(), flush=True)
                assert ratio < 1.0
lines = ['// Generated by Training/nedo.py. Derived from NeDO, Apache-2.0.',
         '// Modified for radial vector features and self-supervision on panels and rods.',
         '#pragma once', 'namespace ain::nedo {', 'inline constexpr double weights[6][5]={']
for row in w.detach():
    lines.append('    {' + ','.join(f'{v:.10g}' for v in row) + '},')
Path(sys.argv[2]).write_text('\n'.join(lines + ['};', '}', '']), encoding='utf-8')
