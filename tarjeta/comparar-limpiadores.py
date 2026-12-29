"""Compara los limpiadores de FORMIR con Open Image Denoise en una toma con movimiento, en luz lineal."""
import json, os, pathlib, re, subprocess, sys, time
import numpy as np
from PIL import Image
OIDN = sys.argv[1]; escena, toma = sys.argv[2].rsplit(":", 1); REF = int(sys.argv[3]); W, H = 480, 270
CUADROS = range(8, 16); nombre = pathlib.Path(escena).stem + "-" + toma
SAL = pathlib.Path("salida/limpiadores"); SAL.mkdir(parents=True, exist_ok=True)

# La referencia va sin limpiar y con otra semilla.
p = json.load(open(escena, encoding="utf8"))
for m in p["modulos"]:
    if m["nombre"] == "pantalla": m["datos"]["imagen"][toma]["limpiar"] = 0
sin = str(pathlib.Path(escena).with_name("sin-limpiar.formir")); json.dump(p, open(sin, "w", encoding="utf8"))

def traza(k, n, es_ref):
    d = SAL / f"{nombre}-{n}-{int(es_ref)}"; env = dict(os.environ, FORMIR_CRUDO="1", FORMIR_REFERENCIA="1" if es_ref else "0")
    r = subprocess.run(["./salida/formir-pantalla", sin if es_ref else escena, "--toma", toma, str(d), "--cuadro", str(k), "--cps", "24", "--tamano", f"{W}x{H}", "--muestras", str(n)], env=env, capture_output=True, text=True)
    if r.returncode: raise SystemExit("falla: " + r.stdout + r.stderr)
    b = (d / f"cuadro-{k:04d}.luz").read_bytes(); assert np.frombuffer(b, "<u4", 2).tolist() == [W, H]
    v = np.frombuffer(b, "<f4", offset=8); q = W * H * 3; assert v.size == q * 5, v.size
    guia = v[q:3 * q].reshape(H, W, 6); assert np.isfinite(v).all()
    return dict(sin=v[:q].reshape(H, W, 3), color=guia[..., :3], cara=guia[..., 3:], suelto=v[3 * q:4 * q].reshape(H, W, 3), video=v[4 * q:].reshape(H, W, 3))

def pfm(ruta, x):
    with open(ruta, "wb") as f: f.write(f"PF\n{W} {H}\n-1.0\n".encode()); f.write(x[::-1].astype("<f4").tobytes())
def lee(ruta):
    c = open(ruta, "rb").read().split(b"\n", 3); return np.frombuffer(c[3], "<f4").reshape(H, W, 3)[::-1].copy()
def ajeno(t):
    pfm("x.pfm", t["sin"]); pfm("a.pfm", np.clip(t["color"], 0, 1)); pfm("n.pfm", t["cara"])
    def corre(*o):
        r = subprocess.run([OIDN + "/bin/oidnDenoise", "-d", "cpu", *o], capture_output=True, text=True, env=dict(os.environ, LD_LIBRARY_PATH=OIDN + "/lib"))
        if r.returncode: raise SystemExit("falla: " + r.stdout + r.stderr)
    corre("--alb", "a.pfm", "-o", "a2.pfm"); corre("--nrm", "n.pfm", "-o", "n2.pfm")
    corre("--hdr", "x.pfm", "--alb", "a2.pfm", "--nrm", "n2.pfm", "--clean_aux", "-o", "o.pfm")
    return lee("o.pfm")

T = lambda x: np.maximum(x, 0) / (1 + np.maximum(x, 0))
orilla = lambda x: np.concatenate([np.diff(x, axis=0)[:, :-1], np.diff(x, axis=1)[:-1]], -1)
raiz = lambda d: 1000 * float(np.sqrt(np.mean(np.square(d, dtype=np.float64))))
g = lambda u: (np.clip(T(u) * 1.6, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)
t0 = time.time(); ref = [traza(k, REF, True)["sin"] for k in CUADROS]; R = [T(x) for x in ref]
# Donde la imagen cambia de verdad entre un cuadro y el siguiente es donde salen las estelas.
mueve = [np.abs(R[i] - R[i - 1]).max(-1) > 0.03 for i in range(1, len(R))]
print(f"{nombre}: referencia {REF} en {time.time() - t0:.0f} s; cambia {100 * np.mean(mueve):.1f} % de la imagen", flush=True)
print("TABLA muestras quien error detalle parpadeo estelas sesgo%")
for n in [int(x) for x in sys.argv[4].split(",")]:
    t0 = time.time(); ts = [traza(k, n, False) for k in CUADROS]
    series = {"sin": [t["sin"] for t in ts], "FORMIR-suelto": [t["suelto"] for t in ts], "FORMIR-video": [t["video"] for t in ts], "OIDN": [ajeno(t) for t in ts]}
    for quien, s in series.items():
        e = [T(u) - r for u, r in zip(s, R)]
        filas = (raiz(e), raiz([orilla(T(u)) - orilla(r) for u, r in zip(s, R)]), raiz([b - a for a, b in zip(e, e[1:])]),
                 raiz(np.concatenate([x[m] for x, m in zip(e[1:], mueve)])), 100 * (np.mean(s) / np.mean(ref) - 1))
        print("TABLA", n, quien, *(f"{x:.2f}" for x in filas), flush=True)
    print(f"{n} en {time.time() - t0:.0f} s", flush=True)
    i = len(ts) // 2; f = lambda a, b: np.concatenate([g(series[a][i]) if a else g(ref[i]), g(series[b][i]) if b else g(ref[i])], 1)
    Image.fromarray(np.concatenate([f("sin", "FORMIR-video"), f("OIDN", None)], 0)).save(SAL / f"{nombre}-{n}-hoja.png")
    for quien, s in {**series, "referencia": ref}.items():
        for k, u in enumerate(s): Image.fromarray(g(u)).save(SAL / f"{nombre}-{n}-{quien}-c{k}.png")
