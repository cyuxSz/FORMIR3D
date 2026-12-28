"""Desde la raíz, con Pillow. Sin argumentos comprueba solo las cuentas."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

CAPAS = "color,directa,rebotes,profundidad,normales,movimiento,objeto"
TODAS = "directa,rebotes,niebla,emision,fondo,sombras,resplandor,color,profundidad,normales,objeto,calculo,aspereza,relieve_lejos,brillos,movimiento"


def cuentas():
    for n in (0, 1, 7, 16):
        paso = 25 + 3 * n if n else 13
        print(n, "capas", 4 * paso, "B/píxel", 1920 * 1080 * 4 * paso, "B")
        ids = list(range(15, 15-n, -1))
        palabras = [0, 0]
        for j, i in enumerate(ids):
            palabras[j // 8] |= i << (4 * (j % 8))
        assert [palabras[j // 8] >> (4 * (j % 8)) & 15 for j in range(n)] == ids
    assert (25 + 7 * 3) * 4 * 1920 * 1080 == 381542400


def filmar(exe, escena, destino, capas, gpu, cuadros="4", env=None):
    cmd = [exe, escena, "--toma", "medir", destino, "--cuadro", cuadros,
           "--cps", "10", "--tamano", "160x96", "--muestras", "8"]
    if capas:
        cmd += ["--capas", capas]
    if gpu:
        cmd.append("--tarjeta")
    r = subprocess.run(cmd, capture_output=True, env=env)
    texto = (r.stdout + r.stderr).decode(errors="replace")
    assert r.returncode == 0, texto
    if gpu:
        intervalo = list(map(int, cuadros.split("-")))
        assert texto.count("tarjeta: rayos=") == intervalo[-1] - intervalo[0] + 1, texto
        assert "se usa el procesador" not in texto, texto
    return texto


def comparar(a, b, tope=2.0):
    from PIL import Image, ImageChops, ImageStat
    x, y = Image.open(a), Image.open(b)
    assert x.size == y.size == (160, 96) and x.mode == y.mode
    d = ImageChops.difference(x.convert("RGB"), y.convert("RGB"))
    error = max(ImageStat.Stat(d).mean)
    print(a.name, error)
    assert error <= tope, (a, error)


def probar(exe, ruta):
    escena = Path("tarjeta/medir.formir")
    for n, capas in enumerate(("movimiento", CAPAS, "todas")):
        a, b = ruta / f"cpu{n}", ruta / f"gpu{n}"
        filmar(exe, escena, a, capas, False)
        filmar(exe, escena, b, capas, True)
        nombres = (TODAS if capas == "todas" else capas).split(",")
        archivos = {"cuadro-0004.png"} | {f"cuadro-0004-{k}.png" for k in nombres}
        assert archivos == {p.name for p in b.glob("*.png")}
        for p in sorted(archivos):
            comparar(a / p, b / p, 0.25 if p.endswith(("objeto.png", "movimiento.png")) else 2)
    from PIL import Image
    assert any(3 < abs(r - 128) < 125 and azul for r, _, azul in Image.open(b / "cuadro-0004-movimiento.png").convert("RGB").getdata())


if __name__ == "__main__":
    cuentas()
    if len(sys.argv) > 1:
        with TemporaryDirectory() as ruta:
            probar(sys.argv[1], Path(ruta))
