"""python3 medir_publico.py luces|tres|tarjeta|tope|antes|juicio [escena ...]"""
import sys, json, lzma, base64
MODO = sys.argv[1]; assert MODO in ("luces", "tres", "tarjeta", "tope", "antes", "juicio"), __doc__
COLAB = True; REPO = "https://github.com/cyuxSz/FORMIR3D.git"; COMMIT = '706b7d0eadc0d0f9f8e7038c88723562ec0d297b'; COMMIT_VIEJO = 'df046b048e7c35a695adf90cb00e79ce2fa4c305'; DATOS = ""; GUARDADO = {}; NUEVA = False
ESCENAS = json.loads(lzma.decompress(base64.b64decode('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'))); ESCENAS = {n: ESCENAS[n] for n in sys.argv[2:] or ESCENAS}
BLENDER = ""
# Corre dentro de Kaggle. Delante llegan DATOS (el árbol de FORMIR), COMMIT, ESCENAS, MODO y GUARDADO.
#   base    los dos motores enteros y sus referencias de muchas muestras: una sola vez por escena
#   medir   solo FORMIR, contra las referencias guardadas; Bob entra nada más como reloj de la máquina
#   vista   una imagen rápida de cada motor, para revisar una escena nueva
#   brillo  la misma escena por partes, para ver de dónde sale una diferencia de luz
import base64, hashlib, io, json, os, re, shutil, statistics as st, struct, subprocess, tarfile, threading, time, urllib.request
CARTA = MODO in ("tarjeta", "tope", "antes"); CON_BLENDER = False  # se compara solo FORMIR y Bob
COLAB = globals().get("COLAB", False)  # en Colab el código sale del repositorio público y todo se puede retomar
MARCA = COMMIT[:7] + "-bob133"  # nada de otra versión se aprovecha
O = f"/content/salida/{MODO}-{MARCA}" if COLAB else "/kaggle/working"; T = f"/content/m-{MARCA}" if COLAB else "/tmp/m"; os.makedirs(T, exist_ok=True); os.makedirs(O, exist_ok=True); LISTO = COLAB and os.path.exists("/content/listo") and open("/content/listo").read() == COMMIT
ANTES = bool(COMMIT_VIEJO) and (MODO == "antes" if CARTA else not LISTO)  # la versión anterior solo se compila cuando se va a medir
PUBLICO = COLAB or globals().get("PUBLICO", False)  # el código se baja del repositorio público, no viaja en DATOS
if COLAB: os.environ["LD_LIBRARY_PATH"] = "/usr/lib64-nvidia:" + os.environ.get("LD_LIBRARY_PATH", "")
if PUBLICO:
    ANTES = ANTES and not os.path.exists("/tmp/viejo/salida/formir-pantalla")
    if not LISTO or ANTES:
        for d, q in [("/tmp/fm", COMMIT.split()[0])]*(not LISTO) + [("/tmp/viejo", COMMIT_VIEJO)]*ANTES: subprocess.run(["bash", "-c", f"set -e; rm -rf {d}; git init -q {d}; cd {d}; git fetch -q --depth 1 {REPO} {q}; git checkout -q --detach FETCH_HEAD; [ $(git rev-parse HEAD) = {q} ]"], check=True)
else:
    os.makedirs("/tmp/fm", exist_ok=True); tarfile.open(fileobj=io.BytesIO(base64.b64decode(DATOS))).extractall("/tmp/fm")
    if COMMIT_VIEJO: os.rename("/tmp/fm/viejo", "/tmp/viejo")
open(T + "/blender.py", "w").write(BLENDER)
NOTA = open(f"{O}/notas.txt", "a" if COLAB else "w")
def di(*a): print(*a, flush=True); print(*a, file=NOTA, flush=True)
def sh(n, c, env=None, lim=1500):
    t = time.time(); p = subprocess.run(["bash", "-c", c], capture_output=True, text=True, errors="replace", timeout=lim, cwd="/tmp/fm", env={**os.environ, **(env or {})})
    open(f"{O}/{n}.log", "w").write(p.stdout + p.stderr); di(f"{n}: código {p.returncode}, {time.time()-t:.0f} s")
    if p.returncode: di((p.stdout + p.stderr)[-3000:])
    return p.returncode
def apt(): sh("apt", """set -e
. /etc/os-release
curl -fsSL -o /etc/apt/trusted.gpg.d/llvm.asc https://apt.llvm.org/llvm-snapshot.gpg.key
echo "deb http://apt.llvm.org/$VERSION_CODENAME/ llvm-toolchain-$VERSION_CODENAME-19 main" > /etc/apt/sources.list.d/llvm.list
apt-get update -qq
apt-get install -y -qq --no-install-recommends clang-19 lld-19 time pkg-config libfreetype-dev libharfbuzz-dev libfontconfig-dev """ + ("libvulkan1 vulkan-tools libwayland-dev wayland-protocols libxkbcommon-dev libxkbcommon-x11-dev libxcb1-dev libx11-dev libx11-xcb-dev libxcb-cursor-dev libxcb-xkb-dev libxcb-randr0-dev libxcb-xfixes0-dev libxcb-sync-dev libxcb-present-dev libxcb-shape0-dev libsm6 libice6 libxi6 libxxf86vm1 libxfixes3 libxrender1 libgl1 libegl1" if COLAB else "libvulkan1 vulkan-tools libxkbcommon0 libsm6 libice6 libxi6 libxxf86vm1 libxfixes3 libxrender1 libgl1 libegl1" if CON_BLENDER or CARTA else "") + """
for n in clang clang++ lld ld.lld; do ln -sf /usr/bin/$n-19 /usr/local/bin/$n; done""")
def baja_blender():
    # El paquete oficial y su suma, como en programas.yml de FORMIR3D.
    sh("blender", """set -e
mkdir -p /tmp/bl; cd /tmp/bl; de=https://download.blender.org/release/Blender5.2
curl -fsSLO $de/blender-5.2.6-linux-x64.tar.xz; curl -fsSL $de/blender-5.2.6.sha256 | grep linux-x64.tar.xz | sha256sum -c
tar xf blender-5.2.6-linux-x64.tar.xz; rm blender-5.2.6-linux-x64.tar.xz""")
def baja_wgpu(): sh("wgpu", """set -e
mkdir -p /tmp/wgpu; cd /tmp/wgpu
curl -fsSL --retry 3 -o w.zip https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip
echo "95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a  w.zip" | sha256sum -c
python3 -m zipfile -e w.zip .; mkdir -p /usr/local/include; cp -r include/webgpu /usr/local/include/; cp lib/libwgpu_native.so /usr/local/lib/; ldconfig
printf '#!/bin/sh\\nexec clang -DUI_LINUX_HAS_WGPU=1 -I/tmp/wgpu/include -L/tmp/wgpu/lib -Wl,-rpath,/tmp/wgpu/lib "$@"\\n' > /tmp/clang-wgpu; chmod +x /tmp/clang-wgpu""")
h = [threading.Thread(target=apt), threading.Thread(target=lambda: sh("preparar", "sh ./preparar.sh"))] + ([threading.Thread(target=baja_blender)] if CON_BLENDER else []) + ([threading.Thread(target=baja_wgpu)] if CARTA or COLAB else [])
if LISTO: h = []
[x.start() for x in h]; [x.join() for x in h]
TARJETA = ""
if CARTA:
    os.environ["FORMIR_RAYOS"] = "mano"; dirs = ["/usr/lib64-nvidia", "/usr/local/nvidia/lib64", "/usr/lib/x86_64-linux-gnu", "/usr/local/nvidia/lib"]
    os.environ["LD_LIBRARY_PATH"] = ":".join([d for d in dirs if os.path.isdir(d) and "x86_64" not in d] + [os.environ.get("LD_LIBRARY_PATH", "")])
    TARJETA = subprocess.run("nvidia-smi --query-gpu=name,driver_version --format=csv,noheader", shell=True, capture_output=True, text=True).stdout.strip(); di("tarjeta:", TARJETA or "ninguna"); VE = False
    for lib in [f"{d}/{n}" for n in ("libEGL_nvidia.so.0", "libGLX_nvidia.so.0") for d in dirs if os.path.exists(f"{d}/{n}")]:
        json.dump({"file_format_version": "1.0.0", "ICD": {"library_path": lib, "api_version": "1.3.0"}}, open("/tmp/icd.json", "w")); os.environ.update(VK_ICD_FILENAMES="/tmp/icd.json", VK_DRIVER_FILES="/tmp/icd.json")
        p = subprocess.run("vulkaninfo --summary", shell=True, capture_output=True, text=True); VE = "NVIDIA" in p.stdout or "Tesla" in p.stdout; di("vulkan con", lib, "ve la tarjeta" if VE else "no la ve: " + (p.stdout + p.stderr)[-300:])
        if VE: break
    if not VE: di(subprocess.run("find / -name 'lib*nvidia*so*' -not -path '/proc/*' 2>/dev/null | head -60", shell=True, capture_output=True, text=True).stdout); raise SystemExit("esta máquina no deja usar la tarjeta con Vulkan")
CC = "/tmp/clang-wgpu" if CARTA or COLAB else "clang"
if not LISTO and sh("pantalla", "bash ./construir.sh pantalla", {"BLOOD_CC": CC}): raise SystemExit("FORMIR no compiló")
F = "/tmp/fm/salida/formir-pantalla"; VIEJO = "/tmp/viejo/salida/formir-pantalla"
if ANTES and sh("viejo", "for p in /tmp/viejo/*/ /tmp/fm/*/; do n=$(basename $p); [ $n = blood ] || rm -rf /tmp/fm/blood/apps/$n; done; mv /tmp/fm/blood /tmp/viejo/blood; cd /tmp/viejo && bash ./construir.sh pantalla", {"BLOOD_CC": CC}): raise SystemExit("la versión anterior no compiló")
if COLAB: open("/content/listo", "w").write(COMMIT)
OTROS = {}
def variante(n, cambios):
    """Otra copia de FORMIR con un cálculo cambiado, solo aquí y solo para averiguar."""
    antes = {}
    for f, a, b in cambios:
        f = "/tmp/fm/pantalla/" + f; x = open(f).read(); antes.setdefault(f, x); assert x.count(a) == 1, (n, a, x.count(a)); open(f, "w").write(x.replace(a, b))
    subprocess.run(["cp", F, T + "/original"], check=True)
    if sh("variante-" + n, "bash ./construir.sh pantalla", {"BLOOD_CC": "clang"}): raise SystemExit(n)
    # Junto al original: el programa busca sus letras en la carpeta de al lado.
    OTROS[n] = "/tmp/fm/salida/formir-" + n; os.replace(F, OTROS[n]); subprocess.run(["cp", T + "/original", F], check=True)
    for f, x in antes.items(): open(f, "w").write(x)
if MODO == "brillo":
    # Desde 2314ac4 el brillo mate ya va corregido; solo queda ver el tope.
    variante("sin-tope", [("trazador.blood", "    tope: f64 = 8.0\n", "    tope: f64 = 1.0e30\n")])
BOB_V, BOB_H = "v1.3.3", "4dddf1efefe726e28ce609f941261d51837717cc09961dfd063032f098e5d7d0"
b = urllib.request.urlopen(f"https://github.com/Bndrwe/bob/releases/download/{BOB_V}/bob-linux-x86_64").read()
assert hashlib.sha256(b).hexdigest() == BOB_H, "la huella de Bob no coincide"
B = T + "/bob"; open(B, "wb").write(b); os.chmod(B, 0o755)
HILOS = os.cpu_count(); BL = "/tmp/bl/blender-5.2.6-linux-x64/blender"
if CARTA:
    G = T + "/bob-gpu"; de = f"https://github.com/Bndrwe/bob/releases/download/{BOB_V}/"
    b = urllib.request.urlopen(de + "bob-gpu-linux-x86_64").read(); sumas = urllib.request.urlopen(de + "SHA256SUMS-gpu").read().decode()
    assert hashlib.sha256(b).hexdigest() in sumas, "la huella de bob-gpu no coincide"
    open(G, "wb").write(b); os.chmod(G, 0o755)
    di(subprocess.run(f"nvidia-smi; find / -name 'libnvoptix*' -o -name 'libnvidia-rtcore*' 2>/dev/null; vulkaninfo --summary | grep -i devicename; {G} devices", shell=True, capture_output=True, text=True).stdout)
di("Bob", BOB_V, BOB_H); di("FORMIR", COMMIT); di("hilos", HILOS); di(subprocess.run("lscpu | grep -E 'Model name|Thread|L2|L3'; free -m | head -2; nm -C " + F + " | grep -i 'bosque\\|exponer\\|limpiar' | head -20", shell=True, capture_output=True, text=True).stdout)
import numpy as np
from PIL import Image, ImageDraw

def corre(cmd, cwd=T):
    """Segundos de reloj, segundos de procesador, memoria máxima en MB y lo que dijo."""
    # El programa `time` va en medio: si no, la memoria de Python se cuenta como si fuera del motor.
    with open(T + "/sale", "w+") as s:
        t = time.perf_counter(); p = subprocess.run(["/usr/bin/time", "-q", "-o", T + "/uso", "-f", "%U %S %M", *cmd], stdout=s, stderr=s, cwd=cwd); t = time.perf_counter() - t; s.seek(0); x = s.read()
    if p.returncode: di("FALLÓ", cmd, x[-2000:]); raise SystemExit(1)
    u, k, m = open(T + "/uso").read().split(); return t, float(u) + float(k), int(m) / 1024, x

def glb(ruta):
    """Triángulos por material, en unidades de Bob y con Z arriba, y los puntos repetidos juntos."""
    d = open(ruta, "rb").read(); n = struct.unpack_from("<I", d, 12)[0]; j = json.loads(d[20:20+n]); z = d[28+n:]
    def lee(i):
        a = j["accessors"][i]; v = j["bufferViews"][a["bufferView"]]; k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        return np.frombuffer(z, {5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]], a["count"]*k, v.get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(-1, k)
    out = []
    for nodo in j["nodes"]:
        if "mesh" not in nodo: continue
        for p in j["meshes"][nodo["mesh"]]["primitives"]:
            v = (lee(p["attributes"]["POSITION"]).astype(float) + nodo.get("translation", [0, 0, 0])) * 10
            v = np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).round(6); u, i = np.unique(v, axis=0, return_inverse=True)
            out.append((j["materials"][p["material"]], u, i.reshape(-1)[lee(p["indices"]).reshape(-1)].reshape(-1, 3)))
    return out

def srgb(x): return np.where(x <= .0031308, 12.92*x, 1.055*np.maximum(x, 1e-9)**(1/2.4) - .055)
def lineal(x): return np.where(x <= .04045, x/12.92, ((x + .055)/1.055)**2.4)
def lee(ruta, formir):
    """La imagen como se vería sin curva de color. La de FORMIR se deshace primero: x / (x + 0.82)."""
    v = np.asarray(Image.open(ruta).convert("RGB")).astype(float)/255
    if formir: v = np.minimum(lineal(v), .999); v = srgb(np.minimum(.82*v/(1 - v), 1))
    return v
ES = lambda m: m.startswith("FORMIR")
def error(a, b): return float(np.sqrt(((a - b)**2).mean()))

def zonas(e):
    """Una máscara por zona; las formas van en puntos de la imagen. Lo que no cae en ninguna es «resto»."""
    w, h = e["tamano"]; out = {}; libre = np.ones((h, w), bool)
    for n, z in e.get("zonas", {}).items():
        x = Image.new("L", (w, h)); d = ImageDraw.Draw(x); d.polygon([tuple(p) for p in z["dentro"]], fill=1)
        for c in z.get("menos_circulo", []): d.ellipse([c[0]-c[2], c[1]-c[2], c[0]+c[2], c[1]+c[2]], fill=0)
        x = np.asarray(x) > 0
        for c in z.get("en_circulo", []): y, u = np.mgrid[:h, :w]; x &= (u - c[0])**2 + (y - c[1])**2 <= c[2]**2
        out[n] = x & libre; libre &= ~x
    out["resto"] = libre; return out
P = lambda x: Image.fromarray((x*255).round().astype("uint8"))

def con_memoria(nombre, m, f):
    """En Colab la sesión se corta: cada imagen terminada se guarda con sus medidas y no se repite."""
    def g(n, semilla, limpio, *otros):
        r = f"{T}/{nombre}/hecho-{'tarjeta' if CARTA else MODO}-{m.replace(' ', '_')}-{n}-{semilla}-{int(limpio)}{''.join('-' + str(x) for x in otros)}.json"
        if os.path.exists(r): return json.load(open(r))
        x = f(n, semilla, limpio, *otros); json.dump(x, open(r + ".a", "w")); os.replace(r + ".a", r); return x
    return g
def preparar(nombre, e, otro=0):
    M, tri = preparar_todo(nombre, e, otro); return ({m: con_memoria(nombre, m, f) for m, f in M.items()} if COLAB or CARTA else M), tri
def preparar_todo(nombre, e, otro=0):
    """Escribe la escena para los dos y devuelve cómo pedirle una imagen a cada uno. `otro`: rebotes de más para Bob."""
    D = f"{T}/{nombre}"; os.makedirs(D, exist_ok=True); w, h = e["tamano"]
    luz = [{"tipo": "punto", **l} for l in e["luces"]]
    im = {"muestras": e["muestras"], "rebotes": e["rebotes"], "limpiar": 1, "entorno": {"arriba": e["entorno"], "horizonte": e["entorno"], "abajo": e["entorno"], "fuerza": 1}, "tono": {"contraste": 1}}
    json.dump({"formato": 1, "piezas": e["piezas"], "modulos": [{"nombre": "pantalla", "datos": {"tallas": e["tallas"], "colores": e["colores"], "acabados": e["acabados"], "imagen": {"t": im}}},
        {"nombre": "escena", "datos": {"tomas": [{"nombre": "t", "segundos": 1, "camara": [{"segundo": 0, **e["camara"]}], "luces": luz}]}}]}, open(D + "/e.formir", "w"))
    di(nombre, corre([F, "e.formir", "e.glb"], D)[3].strip())
    L = ["sd = 1", "dn = false", "cl = 10"]; tri = 0
    for i, (m, v, t) in enumerate(glb(D + "/e.glb")):
        with open(f"{D}/p{i}.obj", "w") as f: f.writelines("v %.6f %.6f %.6f\n" % tuple(p) for p in v); f.writelines("f %d %d %d\n" % tuple(c + 1) for c in t)
        p = m["pbrMetallicRoughness"]; c = "(%.6f, %.6f, %.6f)" % tuple(float(srgb(np.array(x))) for x in p["baseColorFactor"][:3]); tri += len(t)
        L.append(f'p{i} = load("p{i}.obj") | smooth(40) | mat(color={c}, metallic={p["metallicFactor"]}, roughness={p["roughnessFactor"]}, wear=0, round=0, vary=0)')
    U = lambda p: "(" + ", ".join(f"{x/100:.6f}" for x in p) + ")"
    # FORMIR: la luz a 100 mm es 0.8 × fuerza por pi. Bob: potencia / (4 pi d²).
    for l in e["luces"]:
        k = l["fuerza"]*.8*np.pi; V = lambda v: "(" + ", ".join(f"{x:.6f}" for x in v) + ")"
        if l.get("tipo") == "sol": L.append(f'light("sun", dir={V([-x for x in l["direccion"]])}, color="{l["color"]}", power={k:.6f}, radius={l["tamano"]})'); continue
        cono = f', dir={V(l["direccion"])}, angle={l["cono"]}, blend=0.3' if l.get("cono") else ""
        L.append(f'light("{"spot" if cono else "point"}", at={U(l["lugar"])}, color="{l["color"]}", power={k*4*np.pi:.6f}, radius={l["tamano"]/100}{cono})')
    c = e["camara"]; L += [f'world(color="{e["entorno"]}", strength=1)', f'camera({U(c["desde"])}, {U(c["hacia"])}, fov={c["abertura"]})',
        f'render(size=({w}, {h}), spp={e["muestras"]}, bounces={e["rebotes"] + otro}, tonemap="none", exposure=0, bloom=0, lens=0, ground=false, seed=sd, clamp=cl, denoise=dn, threads={HILOS})']
    open(D + "/e.pipe", "w").write("\n".join(L) + "\n"); di("triángulos", tri)
    # FORMIR guarda la malla y el árbol junto a sus cuadros; Bob no guarda nada: cada corrida empieza sin eso.
    def limpia(): [shutil.rmtree(d, ignore_errors=True) for d in (D + "/f", D + "/p")]
    def formir(n, semilla, limpio, cual=None, tope=True):
        limpia()
        t, cpu, mb, _ = corre([OTROS.get(cual, F), "e.formir", "--toma", "t", "f", "--cuadro", str(semilla), "--muestras", str(n), "--tamano", f"{w}x{h}"] + (["--sin", ",".join(q)] if (q := ["limpiar"]*(not limpio) + ["tope"]*(not tope)) else []), D)
        s = f"{D}/F-{n}-{semilla}-{int(limpio)}{cual or ''}{'' if tope else '-sin-tope'}.png"; os.replace(f"{D}/f/cuadro-{semilla:04d}.png", s); return dict(t=t, cpu=cpu, mb=mb, png=s)
    def bob(n, semilla, limpio, clamp=10):
        s = f"{D}/B-{n}-{semilla}-{int(limpio)}.png"; t, cpu, mb, x = corre([B, "eval", "--render", s, "--spp", str(n), "--set", f"sd={semilla}", "--set", f"cl={clamp}", "--set", f"dn={'true' if limpio else 'false'}", "e.pipe"], D)
        m = re.search(r"bvh=([\d.]+)ms trace=([\d.]+)ms denoise=([\d.]+)ms", x)
        if semilla == 1 and n == e["muestras"]: di(x.strip()[-1500:])
        return dict(t=t, cpu=cpu, mb=mb, png=s, arbol=float(m[1])/1e3, traza=float(m[2])/1e3, limpia=float(m[3])/1e3)
    if CON_BLENDER: json.dump(e, open(D + "/bl.json", "w")); x = corre([BL, "-b", "--factory-startup", "--python-exit-code", "1", "-P", T + "/blender.py", "--", "arma", "e.glb", "bl.json", "e.blend"], D)[3]; di("\n".join(l for l in x.split("\n") if l.startswith(("MATERIAL", "TRIANGULOS", "Error"))))
    def blender(n, semilla, limpio, donde="CPU", adapta=False):
        s = f"{D}/L-{donde}-{n}-{semilla}-{int(limpio)}-{int(adapta)}.png"; t, cpu, mb, x = corre([BL, "-b", "e.blend", "-t", str(HILOS), "--python-exit-code", "1", "-P", T + "/blender.py", "--", "pinta", s, str(n), str(semilla), str(int(limpio)), str(int(adapta)), donde], D)
        return dict(t=t, cpu=cpu, mb=mb, png=s, pinta=float(re.search(r"PINTA ([\d.]+)", x)[1]))
    if not CARTA:
        out = {"FORMIR": lambda n, r, l, tope=True: formir(n, r, l, None, tope), "Bob": lambda n, r, l, tope=True: bob(n, r, l, 10 if tope else 0)}
        if CON_BLENDER: out["Blender"] = blender
        if COMMIT_VIEJO: OTROS["viejo"] = VIEJO; out["FORMIR anterior"] = lambda n, r, l, tope=True: formir(n, r, l, "viejo", tope)
        return out, tri
    def con_tarjeta(n, semilla, limpio, tope=True, prog=None, extra=(), cola=""):
        limpia()
        t, cpu, mb, x = corre(["env", *extra, prog or F, "e.formir", "--toma", "t", "f", "--cuadro", str(semilla), "--muestras", str(n), "--tamano", f"{w}x{h}", "--tarjeta"] + (["--sin", ",".join(q)] if (q := ["limpiar"]*(not limpio) + ["tope"]*(not tope)) else []), D)
        s = f"{D}/G{cola}-{n}-{semilla}-{int(limpio)}{'' if tope else '-sin-tope'}.png"; os.replace(f"{D}/f/cuadro-{semilla:04d}.png", s)
        if "se usa el procesador" in x: di("FORMIR no usó la tarjeta:", x.strip()[-600:]); raise SystemExit("sin tarjeta")
        if semilla == 1: di(f"FORMIR{cola} con tarjeta dijo:", x.strip()[-1500:])
        us = re.findall(r"tarjeta: us (.*)", x); us = {k: int(v)/(1 if k in ("envios", "grados", "bytes") else 1e6) for k, v in re.findall(r"(\w+)=(\d+)", us[-1])} if us else {}
        return dict(t=t, cpu=cpu, mb=mb, png=s, us=us)
    def bob_gpu(n, semilla, limpio, tope=True):
        s = f"{D}/BG-{n}-{semilla}-{int(limpio)}{'' if tope else '-sin-tope'}.png"; t, cpu, mb, x = corre([G, "render", "--gpu", "--out", s, "--spp", str(n), "--set", f"sd={semilla}", "--set", f"dn={'true' if limpio else 'false'}", "--set", f"cl={10 if tope else 0}", "e.pipe"], D); return dict(t=t, cpu=cpu, mb=mb, png=s)
    out = {"FORMIR": con_tarjeta, "Bob": bob_gpu}
    # Los dos interruptores nuevos. Traza lo mismo, así que se mide contra la referencia de FORMIR.
    if MODO == "tarjeta": out = {"FORMIR": con_tarjeta, "FORMIR piezas": lambda n, r, l, tope=True: con_tarjeta(n, r, l, tope, None, ("FORMIR_PIEZAS=1", "FORMIR_RESIDENTE=1"), "-piezas"), "Bob": bob_gpu}
    if MODO == "antes": out["FORMIR anterior"] = lambda n, r, l, tope=True: con_tarjeta(n, r, l, tope, VIEJO, (), "-anterior")
    for d in ("OPTIX", "CUDA") if CON_BLENDER else ():
        try: blender(1, 1, False, d); out["Blender " + d] = lambda n, r, l, d=d: blender(n, r, l, d)
        except SystemExit: di("Blender no pudo con", d)
    return out, tri

def pasos(nombre, M, N, cor):
    """Segundos de cada paso. FORMIR los dice siempre; a Bob se le piden en una corrida aparte, porque medirlos lo frena un poco."""
    D = f"{T}/{nombre}"; med = lambda l, k: st.median(x.get("us", {}).get(k, 0) for x in l); R = {}
    for q in ("crudo", "limpio"):
        for f in [m for m in cor if ES(m)]: l = cor[f][q]; R[f"{f} {q}"] = dict(abrir=med(l, "abrir"), subir=med(l, "armar_y_subir"), trazar=med(l, "trazar"), descanso_dentro_de_trazar=med(l, "descanso"), bajar=med(l, "bajar"), envios=med(l, "envios"), segundos_por_envio=st.median((x.get("us", {}).get("trazar", 0) - x.get("us", {}).get("descanso", 0))/max(x.get("us", {}).get("envios", 0), 1) for x in l), limpiar_y_revelar=med(l, "limpiar_y_revelar"), resto_leer_y_guardar=st.median(x["t"] - x.get("us", {}).get("total", 0) for x in l))
        x = corre(["env", "BOB_GPU_TIMES=1", G, "render", "--gpu", "--out", D + "/pasos.png", "--spp", str(N), "--set", "sd=1", "--set", f"dn={'true' if q == 'limpio' else 'false'}", "--set", "cl=10", "e.pipe"], D); open(f"{O}/{nombre}-pasos-Bob-{q}.txt", "w").write(x[3]); R["Bob " + q] = dict(total=x[0], dijo=x[3][-3000:])
    # ¿Acepta la máquina la unidad de rayos?
    x = corre(["env", "FORMIR_RAYOS=tarjeta", F, "e.formir", "--toma", "t", "p", "--cuadro", "1", "--muestras", str(N), "--tarjeta", "--sin", "limpiar"], D); R["FORMIR_RAYOS=tarjeta"] = dict(total=x[0], dijo=x[3][-1500:]); di("pidiendo la unidad de rayos:", x[3].strip()[-1500:])
    if b"--medir-arranque" in open(F, "rb").read():
        shutil.rmtree(D + "/p", ignore_errors=True)
        for q in ("sin caché", "con caché"): x = corre([F, "e.formir", "--toma", "t", "p", "--cuadro", "1", "--muestras", "1", "--tarjeta", "--sin", "limpiar", "--medir-arranque"], D); R["arranque " + q] = dict(total=x[0], dijo=x[3][-1500:]); di("arranque", q, f"{x[0]:.2f} s", x[3].strip()[-900:])
    return R
def medir(nombre, e):
    if CARTA: e = {**e, "muestras": 1024, "referencia": 16384}
    if COLAB or MODO == "tres": e = {**e, "referencia": 16384 if CARTA else 2048}  # el ruido de la referencia agranda el error un 3 % como mucho: raíz de 1 + 1/16 o 1 + 1/32
    di("\n=====", nombre); w, h = e["tamano"]; M, tri = preparar(nombre, e); N = e["muestras"]; R = {}; med = lambda l, k: st.median(x[k] for x in l); Z = zonas(e)
    solo = MODO == "medir"; G = GUARDADO.get(nombre, {}); van = ["FORMIR"] if solo else list(M)
    for m in M: M[m](1, 0, False)  # calienta el disco
    cor = {m: {"uno": [], "crudo": [], "limpio": []} for m in M}
    for r in (1, 2, 3):
        for m in (list(M) if r % 2 else list(M)[::-1]):
            cor[m]["uno"].append(M[m](1, r, False)); cor[m]["crudo"].append(M[m](N, r, False))
            if m in van: cor[m]["limpio"].append(M[m](N, r, True))
    ref = {}
    for m in van:
        if m == "FORMIR piezas": ref[m] = ref["FORMIR"]; continue
        if solo and not NUEVA: open(f"{T}/ref.png", "wb").write(base64.b64decode(G["refs"][m])); ref[m] = lee(f"{T}/ref.png", False); continue
        x = M[m](e["referencia"], 29, False); di("referencia terminada", m); ref[m] = lee(x["png"], ES(m)); di("referencia", m, f"{x['t']:.1f} s"); P(ref[m]).save(f"{O}/{nombre}-{m}-referencia.png")
    if not solo: di(f"las dos referencias: diferencia {error(ref['FORMIR'], ref['Bob']):.4f}, luz media FORMIR {lineal(ref['FORMIR']).mean():.4f} Bob {lineal(ref['Bob']).mean():.4f}")
    I = lambda m, x: lee(x["png"], ES(m))
    porzona = lambda m, l: {z: st.median(error(x[k], ref[m][k]) for x in l) for z, k in Z.items() if k.any()}
    for m in M:
        c = cor[m]; uno, tot = med(c["uno"], "t"), med(c["crudo"], "t"); traza = (tot - uno)*N/(N - 1)
        R[m] = dict(total=tot, traza=traza, preparar=tot - traza, mb=med(c["crudo"], "mb"), millones_s=w*h*N/traza/1e6, cpu=med(c["crudo"], "cpu"), totales=[x["t"] for x in c["crudo"]])
        if m == "Bob" and not CARTA: R[m].update(arbol=med(c["crudo"], "arbol"), traza_propia=med(c["crudo"], "traza"))
        if m not in van: continue
        cr, li = [I(m, x) for x in c["crudo"]], [I(m, x) for x in c["limpio"]]; todos = np.ones((h, w), bool)
        R[m].update(total_limpio=med(c["limpio"], "t"), mb_limpio=med(c["limpio"], "mb"), error=st.median(error(x, ref[m]) for x in cr), error_limpio=st.median(error(x, ref[m]) for x in li),
            parpadeo=float(np.abs(li[0] - li[1]).mean()*255), parpadeo_crudo=float(np.abs(cr[0] - cr[1]).mean()*255), zonas=porzona(m, cr), zonas_limpio=porzona(m, li),
            # Si un cambio corrige un sesgo, la luz media se aparta de la referencia vieja: hay que rehacerla.
            luz_contra_referencia={z: float(np.mean([lineal(x)[k].mean() for x in cr])/lineal(ref[m])[k].mean() - 1) for z, k in {"todo": todos, **Z}.items() if k.any()})
        if m == "Bob" and not CARTA: R[m]["limpia_propia"] = med(c["limpio"], "limpia")
    # Al mismo tiempo de trazado: el que Bob ocupa hoy en esta máquina.
    tope = R["Bob"]["traza"]
    for m in van:
        n = max(1, round(N*tope/R[m]["traza"])); cr = [M[m](n, r, False) for r in (1, 2, 3)]; li = [M[m](n, r, True) for r in (1, 2, 3)]; a, b_ = [I(m, x) for x in cr], [I(m, x) for x in li]
        R[m].update(igual_n=n, igual_t=med(cr, "t"), igual_error=st.median(error(x, ref[m]) for x in a), igual_error_limpio=st.median(error(x, ref[m]) for x in b_), igual_zonas=porzona(m, a), igual_zonas_limpio=porzona(m, b_), igual_parpadeo=float(np.abs(b_[0] - b_[1]).mean()*255))
    if solo: R["reloj"] = R["Bob"]["traza"]/G["Bob"]["traza"]; R["Bob"] = {**G["Bob"], "hoy": R["Bob"]}
    if "Blender" in M:
        # Su uso normal: para cuando el ruido baja de 0.01, con 4096 muestras de tope.
        q = {}
        for l in (False, True): x = [M["Blender"](4096, r, l, "CPU", True) for r in ((1, 2) if COLAB else (1, 2, 3))]; v = [lee(y["png"], False) for y in x]; q["limpio" if l else "crudo"] = dict(total=med(x, "t"), pinta=med(x, "pinta"), mb=med(x, "mb"), error=st.median(error(y, ref["Blender"]) for y in v), parpadeo=float(np.abs(v[0] - v[1]).mean()*255))
        R["Blender"]["adaptable"] = q
    meta = R["Bob"]["error"]
    for m in M: R[m].update(hasta_meta=R[m]["traza"]*(R[m]["error"]/meta)**2, veces_mas_lento=R[m]["traza"]/R["Bob"]["traza"], veces_mas_ruido=(R[m]["error"]/meta)**2)
    filas = [[I(m, cor[m]["crudo"][0]), I(m, cor[m]["limpio"][0]), ref[m]] for m in van]
    H = Image.new("RGB", (w*3, h*len(van))); dr = ImageDraw.Draw(H)
    for a, (m, ims) in enumerate(zip(van, filas)):
        for b_, (x, q) in enumerate(zip(ims, (f"{N} muestras", "con limpiador", "referencia"))): H.paste(P(x), (b_*w, a*h)); dr.text((b_*w + 8, a*h + 8), f"{m}: {q}", fill=(255, 255, 255), stroke_width=2, stroke_fill=(0, 0, 0))
    H.save(f"{O}/{nombre}-lado-a-lado.png")
    cx, cy, q = *e.get("acerca", [w//2, h//2]), 60; A = Image.new("RGB", (q*2*4*3, q*2*4*len(van)))
    for a, ims in enumerate(filas):
        for b_, x in enumerate(ims): A.paste(P(x).crop((cx - q, cy - q, cx + q, cy + q)).resize((q*8, q*8), 0), (b_*q*8, a*q*8))
    A.save(f"{O}/{nombre}-acercamiento.png")
    x = P(ref[van[0]]).convert("RGB"); v = np.asarray(x).astype(float); 
    for i, (z, k) in enumerate(Z.items()):
        if z != "resto": v[k] = v[k]*.5 + np.array([(255, 60, 60), (60, 160, 255), (255, 210, 0), (60, 220, 120), (200, 90, 255)][i % 5])*.5
    Image.fromarray(v.astype("uint8")).save(f"{O}/{nombre}-zonas.png")
    if CARTA: R["pasos"] = pasos(nombre, M, N, cor)
    R["triangulos"] = tri; di(json.dumps(R, indent=1, ensure_ascii=False)); return R

def brillo(nombre, e):
    """Luz media por zona, FORMIR entre Bob. Con n rebotes FORMIR alumbra n+1 choques y Bob n: por eso «lampara» le da uno más a Bob."""
    di("\n===== brillo", nombre); Z = zonas(e); R = {}; n = 1024; negro = "#000000"; nada = [{**l, "fuerza": 1e-6} for l in e["luces"]]
    if MODO == "puntual":
        # Lámpara grande y casi puntual, con la misma potencia: si la diferencia se va con la chica, viene del tamaño. Todo se compara en luz lineal.
        g = lambda r: [{**l, "tamano": r} for l in e["luces"]]; T0 = e["luces"][0]["tamano"]
        casos = [(f"lámpara de {r:g} mm, {q}, {b} rebotes", {"luces": g(r), "entorno": c}, o, b) for r in (T0, 10, 1) for q, c, o, b in (("sin entorno", negro, 1, 0), ("sin entorno", negro, 1, 6), ("con entorno", e["entorno"], 0, 6))]
    else: casos = [("completa", {}, 0, 6), ("completa, un choque más en Bob", {}, 1, 6)] + [(f"solo lámpara, {b} rebotes", {"entorno": negro}, 1, b) for b in (0, 1, 2, 6)] + [(f"solo entorno, {b} rebotes", {"luces": nada}, 0, b) for b in (1, 2, 6)]
    for t, cambia, otro, b in casos:
        M, _ = preparar(f"{nombre}-b", {**e, **cambia, "rebotes": b}, otro); L = {}
        for c in [None, *OTROS]: L[f"FORMIR {c or 'normal'}"] = lee(M["FORMIR"](n, 7, False, c)["png"], True)
        for c in (10, 0): L[f"Bob tope {c}"] = lee(M["Bob"](n, 7, False, c)["png"], False)
        quemado = {k: float((v >= .999).mean()*100) for k, v in L.items()}; di(f"\n{t}: puntos quemados, en %", quemado); L = {k: lineal(v) for k, v in L.items()}; q = {"todo": np.ones(Z["resto"].shape, bool), **Z}
        R[t] = {k: {z: float(v[m].mean()) for z, m in q.items() if m.any()} for k, v in L.items()}; base = R[t]["Bob tope 10"]
        di(f"\n{t}"); di("  " + " "*24 + "".join(f"{z[:16]:>18}" for z in base))
        for k, v in R[t].items(): di(f"  {k:24}" + "".join(f"{v[z]:9.4f}{(v[z]/base[z] - 1)*100 if base[z] else 0:+8.1f}%" for z in base))
    return R
def luces(nombre, e):
    """La luz media de cada motor, entera y por zonas, antes de medir nada."""
    di("\n===== luces", nombre); w, h = e["tamano"]; M, tri = preparar(nombre, e); Z = {"todo": np.ones((h, w), bool), **zonas(e)}; H = Image.new("RGB", (w*2, h*2)); R = {}
    for i, m in enumerate(M):
        x = M[m](256, 7, False); v = lee(x["png"], ES(m)); H.paste(P(v), (i % 2*w, i//2*h)); R[m] = {z: float(lineal(v)[k].mean()) for z, k in Z.items() if k.any()}; di(m, f"{x['t']:.1f} s, {x['mb']:.0f} MB, quemado {(v >= .999).mean()*100:.2f} %, luz {R[m]['todo']:.5f}"); H.save(f"{O}/{nombre}-luces.png")
    H.save(f"{O}/{nombre}-luces.png"); di(" "*18 + "".join(f"{z[:22]:>24}" for z in R["Bob"]))
    for m in M: di(f"{m:18}" + "".join(f"{R[m][z]:14.4f}{(R[m][z]/R['Bob'][z] - 1)*100:+9.1f}%" for z in R[m]))
    return R
def tope(nombre, e):
    """Cuánto del error viene del tope de brillo (8 en FORMIR, 10 en Bob): lo mismo con y sin él, sin limpiador."""
    di("\n===== tope", nombre); M, tri = preparar(nombre, e); R = {}
    for m in M:
        for con in (True, False):
            v = [lee(M[m](1024, r, False, con)["png"], ES(m)) for r in (1, 2, 3)]; ref = lee(M[m](16384, 29, False, con)["png"], ES(m)); q = R[f"{m} {'con' if con else 'sin'} tope"] = dict(error=st.median(error(x, ref) for x in v), luz=float(lineal(ref).mean())); di(f"{m} {'con' if con else 'sin'} tope: error {q['error']:.5f}, luz {q['luz']:.5f}")
    return R
def clases(total, lampara, directa):
    """Qué luz manda en cada punto, medido con Bob: la directa de las lámparas, la que rebota de ellas o la del entorno en sombra."""
    g = lambda v: np.maximum(v.mean(2), 1e-6); d = g(directa)/g(total); rebota = np.maximum(g(lampara) - g(directa), 0); resto = np.maximum(g(total) - g(lampara), 0)
    tapado = d < .1; return {"luz directa": d >= .5, "sombra, manda el rebote": tapado & (rebota >= resto), "sombra, manda el entorno": tapado & (rebota < resto), "orilla de sombra y reflejos": (d >= .1) & (d < .5)}
def juicio(nombre, e):
    """Qué FORMIR acierta la luz: 4 semillas de 256 muestras a 480 de ancho, para saber también cuánto hay que creerle a cada número."""
    k = 480/e["tamano"][0]; m2 = lambda z: {q: [[x*k for x in p] for p in v] for q, v in z.items()}; R = {}; B = {}
    e = {**e, "tamano": [int(x*k) for x in e["tamano"]], "zonas": {q: m2(z) for q, z in e.get("zonas", {}).items()}}; w, h = e["tamano"]
    negro = {**e, "entorno": "#000000"}; mate = {**e, "acabados": {q: {**v, "aspereza": max(.6, v.get("aspereza", .6))} for q, v in e["acabados"].items()}}
    # Con n rebotes FORMIR alumbra n+1 choques y Bob n: con `otro` = 1 las lámparas cuentan igual; el cielo ya cuenta igual con 0.
    # Sin ninguna lámpara Bob pone las suyas, por eso en «solo entorno» quedan casi apagadas. «normal» es como se usa, con tope; las demás, sin él.
    casos = [("lámparas sin rebotes", {**negro, "rebotes": 0}, 1, False), ("lámparas con rebotes", negro, 1, False), ("normal", e, 0, True), ("sin tope y mismos rebotes", e, 1, False), ("solo entorno", {**e, "luces": [{**l, "fuerza": 1e-6} for l in e["luces"]]}, 0, False), ("todo áspero", mate, 1, False)]
    for i, (caso, q, otro, con) in enumerate(casos):
        di("\n===== juicio", nombre, "·", caso); M, tri = preparar(f"{nombre}-j{i}", q, otro); Z = {"todo": np.ones((h, w), bool), **zonas(q)}; V = {}; H = Image.new("RGB", (w*len(M), h))
        for c, (m, f) in enumerate(M.items()): x = [f(256, r, False, con) for r in (1, 2, 3, 4)]; V[m] = [lineal(lee(y["png"], ES(m))) for y in x]; H.paste(P(srgb(np.mean(V[m], 0))), (c*w, 0)); di(m, f"{sum(y['t'] for y in x):.0f} s, quemado {np.mean([(v >= .995).mean() for v in V[m]])*100:.2f} %")
        H.save(f"{O}/{nombre}-j{i}-juicio.png"); B[caso] = np.mean(V["Bob"], 0); R[caso] = {}
        if i == 2: Z2 = clases(B["normal"], B["lámparas con rebotes"], B["lámparas sin rebotes"]); di("parte de la imagen:", ", ".join(f"{z} {x.mean()*100:.0f} %" for z, x in Z2.items()))
        if i >= 2: Z |= Z2
        for m in V:
            if m == "Bob": continue
            media = lambda y, x: [v[x].mean() for v in V[y]]; duda = lambda y, x: np.std(media(y, x), ddof=1)/2/max(np.mean(media(y, x)), 1e-9)
            R[caso][m] = {z: dict(luz=float(np.mean(media(m, x))), luz_bob=float(np.mean(media("Bob", x))), contra_bob=float(np.mean(media(m, x))/max(np.mean(media("Bob", x)), 1e-9) - 1), duda=float(2*np.hypot(duda(m, x), duda("Bob", x))), error=error(srgb(np.mean(V[m], 0))[x], srgb(B[caso])[x])) for z, x in Z.items() if x.sum() >= 50}
            di(m, "contra Bob:"); [di(f"   {z:30} {x['contra_bob']*100:+7.2f} % ± {x['duda']*100:.2f}   error {x['error']:.4f}   luz {x['luz']:.4f}") for z, x in R[caso][m].items()]
        TODO["juicio"][nombre] = R; json.dump(TODO, open(f"{O}/resultado.json", "w"), indent=1)
    return R
def antes(nombre, e):
    """Qué versión de FORMIR da la luz de Bob: referencias de muchas muestras, por zonas y sin limpiador."""
    di("\n===== antes", nombre); M, tri = preparar(nombre, e); h, w = e["tamano"][::-1]; Z = {"todo": np.ones((h, w), bool), **zonas(e)}; V = {m: lineal(lee(f(16384, 29, False)["png"], ES(m))) for m, f in M.items()}
    R = {m: {z: float(v[k].mean()/V["Bob"][k].mean() - 1) for z, k in Z.items() if k.any()} for m, v in V.items() if m != "Bob"}
    for m in R: di(m, "contra Bob:", ", ".join(f"{z} {x*100:+.2f} %" for z, x in R[m].items()))
    return R
def vista(nombre, e):
    di("\n===== vista", nombre); w, h = e["tamano"]; M, tri = preparar(nombre, e); H = Image.new("RGB", (w*2, h)); q = []
    for i, m in enumerate(M): x = M[m](256, 1, False); y = M[m](1, 1, False); v = lee(x["png"], ES(m)); q.append(lineal(v)); H.paste(P(v), (i*w, 0)); di(m, f"256 muestras {x['t']:.1f} s, 1 muestra {y['t']:.2f} s, {x['mb']:.0f} MB, luz {q[-1].mean():.4f}, quemado {(v >= .999).mean()*100:.1f} %")
    H.save(f"{O}/{nombre}-vista.png"); return dict(triangulos=tri, diferencia=error(srgb(q[0]), srgb(q[1])))
TODO = json.load(open(f"{O}/resultado.json")) if COLAB and os.path.exists(f"{O}/resultado.json") else {}
TODO |= {"modo": MODO, "bob": BOB_V, "bob_sha256": BOB_H, "formir": COMMIT, "hilos": HILOS, "tarjeta": TARJETA}
if MODO == "juicio":
    TODO["juicio"] = {}
    for n, e in ESCENAS.items(): juicio(n, e)
    ESCENAS = {}  # el tiempo y la memoria van aparte, con «tres»
for n, e in ESCENAS.items():
    try: TODO[n] = {"brillo": brillo, "puntual": brillo, "vista": vista, "luces": luces, "tope": tope, "antes": antes}.get(MODO, medir)(n, e)
    except SystemExit:
        if not COLAB and not CARTA and MODO not in ("vista", "luces"): raise
    json.dump(TODO, open(f"{O}/resultado.json", "w"), indent=1)
if MODO == "tarjeta" and not COLAB:
    for n, e in ESCENAS.items():
        if n in TODO:
            TODO[n]["tope"] = tope(n, e); json.dump(TODO, open(f"{O}/resultado.json", "w"), indent=1)
    # simple ya tiene una sola lámpara; sin entorno no queda nada entre qué repartir las muestras.
    if "simple" in TODO: TODO["simple"]["solo lámpara"] = tope("simple-lampara", {**ESCENAS["simple"], "entorno": "#000000"}); json.dump(TODO, open(f"{O}/resultado.json", "w"), indent=1)
di("TODO BIEN" if all(n in TODO for n in ESCENAS) else "FALTÓ ALGUNA ESCENA")
