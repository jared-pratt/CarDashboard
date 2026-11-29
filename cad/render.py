"""
Clean CAD-style renders of build123d shapes to PNG — numpy only, no GPU, nothing to install.

A small z-buffer rasteriser: every surface is scan-converted pixel by pixel, the nearest one wins,
then it is lit by two lights, and outlines are drawn wherever a part, a depth jump or a sharp
crease shows up on screen. Rendered at 2× and scaled down, so the lines are smooth.

    render([body, plate], "out.png", views=((20, -60), (25, 120)), colors=[(0.86, 0.86, 0.84), ...],
           titles=["front", "back"])
Views are (elevation, azimuth) in degrees, the same convention as matplotlib's view_init:
azimuth -90 looks at the front (from -y), 90 at the back, elevation 90 from straight above.
"""
import math, sys
import numpy as np
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from build123d import import_step

LIGHT_GREY = (0.86, 0.86, 0.84)       # default plastic colour

def tris(shape, tol=0.06, ang=0.2):
    v, t = shape.tessellate(tol, ang)
    if not t: return np.zeros((0, 3, 3))
    V = np.array([[p.X, p.Y, p.Z] for p in v], np.float64)
    return V[np.array(t)]

def _camera(el, az):
    el, az = math.radians(el), math.radians(az)
    d = np.array([math.cos(el) * math.cos(az), math.cos(el) * math.sin(az), math.sin(el)])   # toward the camera
    r = np.cross([0.0, 0.0, 1.0], d)
    if np.linalg.norm(r) < 1e-6: r = np.array([math.cos(az + math.pi / 2), math.sin(az + math.pi / 2), 0.0])
    r /= np.linalg.norm(r); u = np.cross(d, r)
    return d, r, u

def _raster(meshes, view, W, H, fit):
    """Scan-convert every camera-facing triangle into a z-buffer (depth, normal, part id per pixel)."""
    d, r, u = _camera(*view)
    center, scale = fit(d, r, u)
    zb = np.full(W * H, -np.inf, np.float64); nb = np.zeros((W * H, 3), np.float32); ib = np.full(W * H, -1, np.int32)
    for sid, T in enumerate(meshes):
        if len(T) == 0: continue
        n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); nl = np.linalg.norm(n, axis=1)
        keep = nl > 1e-12; T, n = T[keep], n[keep] / nl[keep, None]
        keep = (n @ d) > 1e-7; T, n = T[keep], n[keep]                       # back faces never show on a closed solid
        P = T - center
        X = (P @ r) * scale + W / 2; Y = H / 2 - (P @ u) * scale; Z = P @ d
        e1x, e1y, e1z = X[:, 1] - X[:, 0], Y[:, 1] - Y[:, 0], Z[:, 1] - Z[:, 0]
        e2x, e2y, e2z = X[:, 2] - X[:, 0], Y[:, 2] - Y[:, 0], Z[:, 2] - Z[:, 0]
        den = e1x * e2y - e1y * e2x
        ok = np.abs(den) > 1e-9
        X, Y, Z, n = X[ok], Y[ok], Z[ok], n[ok]
        den, e1x, e1y, e1z, e2x, e2y, e2z = den[ok], e1x[ok], e1y[ok], e1z[ok], e2x[ok], e2y[ok], e2z[ok]
        gx = (e1z * e2y - e2z * e1y) / den; gy = (e2z * e1x - e1z * e2x) / den   # depth gradient on screen
        y0 = np.clip(np.ceil(Y.min(1) - 0.5), 0, H).astype(np.int64)
        y1 = np.clip(np.floor(Y.max(1) - 0.5), -1, H - 1).astype(np.int64)
        for c0 in range(0, len(X), 6000):
            sl = slice(c0, c0 + 6000)
            cnt = np.maximum(y1[sl] - y0[sl] + 1, 0)
            if cnt.sum() == 0: continue
            ti = np.repeat(np.arange(c0, c0 + len(cnt)), cnt)
            off = np.repeat(np.cumsum(cnt) - cnt, cnt)
            row = y0[ti] + (np.arange(len(ti)) - off); yc = row + 0.5
            xs = []
            with np.errstate(invalid="ignore", divide="ignore"):
                for a, b in ((0, 1), (1, 2), (2, 0)):
                    ya, yb, xa, xb = Y[ti, a], Y[ti, b], X[ti, a], X[ti, b]
                    hit = ((ya <= yc) & (yc < yb)) | ((yb <= yc) & (yc < ya))
                    t = (yc - ya) / np.where(yb != ya, yb - ya, 1.0)
                    xs.append(np.where(hit, xa + t * (xb - xa), np.nan))
                xs = np.stack(xs, 1)
                good = np.sum(~np.isnan(xs), 1) >= 2
                xl = np.nanmin(np.where(good[:, None], xs, 0), 1); xr = np.nanmax(np.where(good[:, None], xs, 0), 1)
            cx0 = np.clip(np.ceil(xl - 0.5), 0, W).astype(np.int64); cx1 = np.clip(np.floor(xr - 0.5), -1, W - 1).astype(np.int64)
            cntx = np.where(good, np.maximum(cx1 - cx0 + 1, 0), 0)
            if cntx.sum() == 0: continue
            si = np.repeat(np.arange(len(ti)), cntx)
            offx = np.repeat(np.cumsum(cntx) - cntx, cntx)
            col = cx0[si] + (np.arange(len(si)) - offx)
            tri = ti[si]; rr = row[si]
            z = Z[tri, 0] + gx[tri] * (col + 0.5 - X[tri, 0]) + gy[tri] * (rr + 0.5 - Y[tri, 0])
            pix = rr * W + col
            o = np.lexsort((-z, pix)); pix, z, tri = pix[o], z[o], tri[o]
            first = np.ones(len(pix), bool); first[1:] = pix[1:] != pix[:-1]
            pix, z, tri = pix[first], z[first], tri[first]
            win = z > zb[pix]
            pix, z, tri = pix[win], z[win], tri[win]
            zb[pix] = z; nb[pix] = n[tri]; ib[pix] = sid
    return zb.reshape(H, W), nb.reshape(H, W, 3), ib.reshape(H, W), (d, r, u), scale

def _shade(zb, nb, ib, cam, colors, scale, bg):
    d, r, u = cam
    H, W = ib.shape
    n = nb.copy()
    flip = (n @ d) < 0; n[flip] *= -1                       # two-sided lighting
    L1 = -0.45 * r + 0.65 * u + 0.75 * d; L1 /= np.linalg.norm(L1)
    L2 = 0.70 * r - 0.15 * u + 0.55 * d; L2 /= np.linalg.norm(L2)
    lam = 0.30 + 0.58 * np.clip(n @ L1, 0, 1) + 0.22 * np.clip(n @ L2, 0, 1)
    hv = L1 + d; hv /= np.linalg.norm(hv)
    spec = 0.10 * np.clip(n @ hv, 0, 1) ** 24
    cols = np.array(list(colors) + [bg], np.float32)
    base = cols[np.where(ib >= 0, ib, len(colors))]
    img = np.clip(base * lam[..., None] + spec[..., None], 0, 1)
    img[ib < 0] = bg
    zb = np.where(ib >= 0, zb, 0.0)
    # outlines: part boundaries, depth jumps, sharp creases (fillets stay smooth)
    e = np.zeros((H, W), bool)
    nr, nu, nd = n @ r, n @ u, np.maximum(n @ d, 0.05)
    for dy, dx in ((0, 1), (1, 0), (1, 1)):
        a_id, b_id = ib[: H - dy, : W - dx], ib[dy:, dx:]
        a_z, b_z = zb[: H - dy, : W - dx], zb[dy:, dx:]
        a_n, b_n = n[: H - dy, : W - dx], n[dy:, dx:]
        both = (a_id >= 0) & (b_id >= 0)
        # depth change a flat surface tilted like this one would have anyway (so steep surfaces don't turn black)
        sl = (slice(0, H - dy), slice(0, W - dx))
        expect = (-nr[sl] * dx + nu[sl] * dy) / (nd[sl] * scale)
        jump = both & (np.abs((b_z - a_z) - expect) > max(0.35, 2.2 / scale))
        crease = both & (np.sum(a_n * b_n, -1) < math.cos(math.radians(28)))
        sil = (a_id != b_id)
        m = jump | crease | sil
        e[: H - dy, : W - dx] |= m
    img[e] = img[e] * 0.18
    return img

def render_images(shapes, views, colors=None, size=(900, 700), fit_box=None, bg=(0.97, 0.97, 0.975), ssaa=2):
    """One RGB array per view. fit_box: optional (xmin, xmax, ymin, ymax, zmin, zmax) to zoom on a region."""
    colors = colors or [LIGHT_GREY] * len(shapes)
    meshes = [tris(s) for s in shapes]
    W, H = size[0] * ssaa, size[1] * ssaa
    if fit_box is not None:
        x0, x1, y0, y1, z0, z1 = fit_box
        pts = np.array([[x, y, z] for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], float)
    else:
        pts = np.concatenate([m.reshape(-1, 3) for m in meshes if len(m)])
    def fit(d, r, u):
        c = (pts.min(0) + pts.max(0)) / 2
        pr, pu = (pts - c) @ r, (pts - c) @ u
        sc = 0.90 * min(W / (pr.max() - pr.min() + 1e-9), H / (pu.max() - pu.min() + 1e-9))
        c = c + r * (pr.max() + pr.min()) / 2 + u * (pu.max() + pu.min()) / 2
        return c, sc
    tiles = []
    for v in views:
        zb, nb, ib, cam, sc = _raster(meshes, v, W, H, fit)
        img = _shade(zb, nb, ib, cam, colors, sc, np.array(bg, np.float32))
        img = img.reshape(size[1], ssaa, size[0], ssaa, 3).mean(axis=(1, 3))
        tiles.append(img)
    return tiles

def render(shapes, out, views=((25, -60), (25, -120), (-20, -60), (80, -90)), colors=None, title=None,
           titles=None, size=(900, 700), fit_box=None, bg=(0.97, 0.97, 0.975), ssaa=2, legend=None):
    """Render each view side by side into one PNG. legend: [(label, colour), ...] drawn under the images."""
    tiles = render_images(shapes, views, colors, size, fit_box, bg, ssaa)
    extra = (0.5 if (title or titles) else 0) + (0.4 if legend else 0)
    fig, axes = plt.subplots(1, len(tiles), figsize=(size[0] / 100 * len(tiles), size[1] / 100 + extra))
    axes = np.atleast_1d(axes)
    for i, (ax, t) in enumerate(zip(axes, tiles)):
        ax.imshow(t, interpolation="lanczos"); ax.axis("off")
        if titles: ax.set_title(titles[i], fontsize=12)
    if title: fig.suptitle(title, fontsize=13)
    fig.patch.set_facecolor(bg)
    if legend:
        from matplotlib.patches import Patch
        fig.legend(handles=[Patch(facecolor=c, edgecolor="k", label=l) for l, c in legend], loc="lower center",
                   ncol=len(legend), frameon=False, fontsize=11)
    plt.tight_layout(pad=0.3, rect=(0, 0.06 if legend else 0, 1, 1)); plt.savefig(out, dpi=100, facecolor=bg); plt.close(fig)

if __name__ == "__main__":
    out = sys.argv[1]; files = sys.argv[2:]
    render([import_step(f) for f in files], out, colors=[LIGHT_GREY, (0.78, 0.82, 0.9)][: len(files)])
