"""Compara el limpiador de FORMIR con Open Image Denoise en luz lineal, contra una referencia de muchas muestras."""
import os, pathlib, re, subprocess, sys, time
import numpy as np
from PIL import Image
OIDN = sys.argv[1]; escena, toma = sys.argv[2].rsplit(":", 1); W, H = 640, 360; SAL = pathlib.Path("salida/limpiadores"); SAL.mkdir(parents=True, exist_ok=True)
corto = pathlib.Path(escena).stem

def traza(n, otra):
    d = SAL / f"{corto}-{n}-{int(otra)}"; env = dict(os.environ, FORMIR_CRUDO="1", FORMIR_REFERENCIA="1" if otra else "0")
    t = time.time(); r = subprocess.run(["./salida/formir-pantalla", escena, "--toma", toma, str(d), "--cuadro", "0", "--tamano", f"{W}x{H}", "--muestras", str(n)], env=env, capture_output=True, text=True)
    if r.returncode: raise SystemExit(r.stdout + r.stderr)
    b = (d / "cuadro-0000.luz").read_bytes(); assert np.frombuffer(b, "<u4", 2).tolist() == [W, H]
    v = np.frombuffer(b, "<f4", offset=8); p = W * H * 3; assert v.size == p * 4, v.size
    guia = v[p:3 * p].reshape(H, W, 6)
    return v[:p].reshape(H, W, 3), guia[..., :3], guia[..., 3:], v[3 * p:].reshape(H, W, 3), time.time() - t

def pfm(ruta, x):
    with open(ruta, "wb") as f: f.write(f"PF\n{W} {H}\n-1.0\n".encode()); f.write(x[::-1].astype("<f4").tobytes())
def lee(ruta):
    b = open(ruta, "rb").read(); c = b.split(b"\n", 3); return np.frombuffer(c[3], "<f4").reshape(H, W, 3)[::-1]
def ajeno(x, color, cara, previo):
    pfm("x.pfm", x); pfm("a.pfm", np.clip(color, 0, 1)); pfm("n.pfm", cara); extra = []; total = 0.0
    def corre(o):
        r = subprocess.run([OIDN + "/bin/oidnDenoise", "-d", "cpu", *o], capture_output=True, text=True, env=dict(os.environ, LD_LIBRARY_PATH=OIDN + "/lib"))
        if r.returncode: raise SystemExit(r.stdout + r.stderr)
        m = re.search(r"Denoising\D*?msec=([\d.]+)", r.stdout, re.S); return float(m[1]) if m else float("nan")
    a, n = "a.pfm", "n.pfm"
    if previo:
        total += corre(["--alb", a, "-o", "a2.pfm"]) + corre(["--nrm", n, "-o", "n2.pfm"]); a, n = "a2.pfm", "n2.pfm"; extra = ["--clean_aux"]
    total += corre(["--hdr", "x.pfm", "--alb", a, "--nrm", n, *extra, "-o", "o.pfm"])
    return lee("o.pfm").copy(), total
T = lambda x: np.maximum(x, 0) / (1 + np.maximum(x, 0))
orilla = lambda x: np.concatenate([np.diff(x, axis=0)[:, :-1], np.diff(x, axis=1)[:-1]], -1)
raiz = lambda d: float(np.sqrt(np.mean(d * d))) * 1000
REF = int(sys.argv[3]); ref, _, _, _, t = traza(REF, True); R = T(ref); print(f"{corto}: referencia {REF} en {t:.0f} s", flush=True)
print("muestras quien error detalle parpadeo sesgo% ms")
for n in (16, 64, 256):
    x, a, c, nuestra, _ = traza(n, False)
    # El segundo calculo lleva otra semilla: la diferencia entre los dos ya limpios es lo que parpadearia.
    os.environ["OTRA"] = "1"; y, a2, c2, nuestra2, _ = traza(n, True)
    o, ms = ajeno(x, a, c, False); o2, _ = ajeno(y, a2, c2, False); q, ms2 = ajeno(x, a, c, True); q2, _ = ajeno(y, a2, c2, True)
    for quien, u, v, m in (("sin", x, y, 0), ("FORMIR", nuestra, nuestra2, 0), ("OIDN", o, o2, ms), ("OIDN+guias", q, q2, ms2)):
        print(n, quien, f"{raiz(T(u) - R):.2f} {raiz(orilla(T(u)) - orilla(R)):.2f} {raiz(T(u) - T(v)):.2f} {100 * (u.mean() / ref.mean() - 1):+.2f} {m:.0f}", flush=True)
    if n == 64:
        g = lambda u: (np.clip(T(u) * 1.6, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)
        Image.fromarray(np.concatenate([np.concatenate([g(x), g(nuestra)], 1), np.concatenate([g(q), g(ref)], 1)], 0)).save(SAL / f"{corto}-hoja.png")
