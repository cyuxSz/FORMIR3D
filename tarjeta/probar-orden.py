"""Pruebas sin tarjeta ni compilador. Ejecutar con python -B tarjeta/probar-orden.py."""
import math
import os
from pathlib import Path
import random
import re
import sys

os.chdir(Path(__file__).resolve().parent / "gpu")
sys.path.insert(0, os.getcwd())
import a_hlsl as gpu


def listas(s):
    medidas = {"Prueba": 32, "f32": 4, "u32": 4}
    return sum(medidas[t] * int(n) for t, n in re.findall(r"array<(\w+), (\d+)>", s))


def probar_programas():
    texto = Path("camino.inc").read_text(encoding="utf8")
    trozos = re.findall(r"^TEXTO\(\n(.*?)^\)$", texto, re.S | re.M)
    assert len(trozos) == texto.count("TEXTO(")
    assert all(t.count("(") == t.count(")") for t in trozos)
    for v in range(10):
        # Las variantes salen del programa sencillo: lo que va entre @si y @fin es del completo.
        s = re.sub(r"@si\b(.*?)(?:@no\b(.*?))?@fin\b", lambda m: m[2] or "", gpu.texto(f"camino.inc:{v}"), flags=re.S)
        assert s.count("{") == s.count("}")
        assert ("conteo" in s) == (v >= 8)
        if v >= 8:
            assert all(f"conteo[{j}]++" in s for j in (0, 1, 2, 4, 5, 6, 7))
            continue
        assert listas(s) == (564 if v < 4 else 32)
        assert s.count("en(pinta.m,") == (3, 3, 1, 0)[v % 4]
        assert ("aj.densidad" in s) == (v % 4 == 0)
        assert ("marcos[f.y]" in s) == (v % 4 != 3)
        if v % 4 == 3:
            assert "let pinta = pintadas" not in s
            assert sorted(re.findall(r"pintadas\[f.x\]\.(\w+)", s)) == ["aspereza", "color", "luz", "metal"]
        if v >= 4:
            assert s.count("suma[lugar * 13u") == 26
            assert s.index("let golpe = elegir") < s.index("let hasta = cruza") < s.index("if (!hay)")
            assert s.index(">= prob") < s.index("if (!libre") < s.index("return aporte / prob")
            assert "ceil(256.0 * pico / aj.n0)" in s
            assert "luz += sombra(p, elegida, aporta(" in s
        h = gpu.raygen(gpu.traduce(s))
        assert h.count("dx::MaybeReorderThread(") == 1
        assert h.index("hay = golpe.id") < h.index("MaybeReorderThread") < h.index("chocar(golpe.k")
    consulta = Path("consulta.hlsl").read_text(encoding="utf8").split("bool tapa_tarjeta")[1].split("#ifdef")[0]
    assert "ACCEPT_FIRST_HIT_AND_END_SEARCH" in consulta and "toca(" not in consulta
    assert "if (toca(r, i) < LEJOS) { return true; }" in gpu.texto("rayos.inc:RAYOS")
    print("Listas privadas de camino y suma 564 -> 32 B. Acumulación global por punto y envío 104 B.")


def probar_luces():
    rng = random.Random(28)
    # La referencia descuenta incluso el último peso. El camino breve lo deja por defecto.
    for n in range(1, 9):
        for _ in range(1000):
            pesos = [rng.choice([0, rng.random()]) for _ in range(n)]
            positivos = [i for i, p in enumerate(pesos) if p > 0]
            if not positivos:
                continue
            for u in [0, rng.random(), 1]:
                cae = u * sum(pesos)
                for esperado in positivos:
                    cae -= pesos[esperado]
                    if cae <= 0:
                        break
                cae = u * sum(pesos)
                elegido = positivos[-1]
                for i in range(elegido):
                    if pesos[i] > 0:
                        cae -= pesos[i]
                        if cae <= 0:
                            elegido = i
                            break
                assert esperado == elegido
    # Una estratificación exacta, con el umbral de 1/1024 y cuatro intensidades.
    lanzadas = 0
    for pico in [0, 1/4096, 1/2048, 1/1024]:
        p = math.ceil(256 * pico * 1024) / 256
        aportes = [pico / p for j in range(256) if j/256 < p]
        lanzadas += len(aportes)
        assert sum(aportes) / 256 == pico
    assert lanzadas == 448
    print("Sombras sintéticas 448 de 1024, misma suma.")


def memoria():
    pixeles = 1920 * 1080
    # Un estado y dos listas de índices. Se reservan dos sombras por punto.
    por_punto = 144 + 2 * 4 + 16 + 2 * 48 + 52
    total = pixeles * por_punto + 4096
    assert total == 655261696 and total < 10**9
    print("Etapas, sólo diseño", total, "B")
    for muestras in (176, 512, 1024):
        print(muestras, "muestras", pixeles * muestras, "caminos,",
              pixeles * muestras * 104, "B de suma si se envía una muestra a la vez")
    for a, b, error, referencia in ((14.24, 3.82, .00410, .00251), (17.16, 4.42, .00634, .00494)):
        print(f"T4 {a/b:.2f}×, diferencia {a-b:.2f} s, factor de varianza estimado {(error/referencia)**2:.2f}")


if __name__ == "__main__":
    probar_programas()
    probar_luces()
    memoria()
