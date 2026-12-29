"""Intersect the actual AF surface with a fitting plane."""

def intersection(v,f,z,axis=2):
    positive=v[:,axis]>=z
    m=positive[f]
    rows=f[m.any(1)&~m.all(1)]
    a=rows.ravel();b=rows[:,[1,2,0]].ravel()
    mask=positive[a]&~positive[b]
    p,q=v[a[mask]],v[b[mask]]
    return p+(q-p)*((z-p[:,axis])/(q[:,axis]-p[:,axis]))[:,None]
