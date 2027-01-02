"""Compara las copias que lleva la tarjeta con el procesador, sin DXC ni tarjeta. Python 3.10+ y numpy 1.26+.

Ejecuta el texto de los .inc en 32 bits. No sustituye a la imagen hecha en la tarjeta.
"""
import re
import sys
import unittest
from copy import copy
from pathlib import Path
from types import SimpleNamespace
import numpy as np

RAIZ = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(RAIZ / "materiales"))
from probar_shader import expresiones

AZULES = 8192
NUMERO = r"-?\d+\.\d+"


def leer(ruta):
    return (RAIZ / ruta).read_text(encoding="utf8")


def entorno():
    f = np.float32
    return dict(f32=f, u32=np.uint32, vec2f=lambda *v: np.array(v * 2 if len(v) == 1 else v, dtype=f),
                sqrt=np.sqrt, clamp=np.clip, min=min, mix=lambda a, b, t: a + (b - a) * t, dato=lambda x: x)


def tabla_tarjeta():
    trozo = leer("tarjeta/gpu/vuelta.inc").split("// TABLA\n")[1].split("// FIN TABLA")[0]
    return np.array(re.findall(NUMERO, trozo), dtype=np.float32)


def tabla_procesador(nombre):
    m = re.search(rf"const {nombre}: \[f64; (\d+)\] = \[(.*?)\]", leer("brillos/vuelta.blood"), re.S)
    datos = np.array(re.findall(NUMERO, m[2]), dtype=float)
    assert len(datos) == int(m[1])
    return datos


def vuelta_tarjeta():
    fuente = leer("tarjeta/gpu/vuelta.inc").split("TEXTO(\n")[1].split("\n);")[0]
    fuente = re.sub(r"@group[^\n]*\n", "", fuente).replace("bitcast<f32>", "dato")
    env = entorno() | dict(azul=np.concatenate([np.full(AZULES, np.nan, np.float32), tabla_tarjeta()]))
    exec("\n".join(expresiones(fuente)), env)
    return env


def orden_blood(nombre):
    """Una función corta de `brillos/vuelta.blood`, escrita en Python."""
    cuerpo = re.search(rf"fn {re.escape(nombre)}\(.*?\{{\n(.*?)\n\}}", leer("brillos/vuelta.blood"), re.S)[1]
    salida = []
    for linea in re.sub(r"//[^\n]*", "", cuerpo).splitlines():
        linea = re.sub(r"^\s*let ", "", linea).strip()
        linea = re.sub(r"(\w+)\.to_u64\(\)", r"int(\1)", re.sub(r"(\w+)\.to_f64\(\)", r"float(\1)", linea))
        linea = linea.replace("std.f64.", "").replace("std.num.", "")
        if "if " in linea:
            pone, ramas = linea.split("if ", 1)
            ramas = re.sub(r"if (.*?) \{ (.*?) \}", r"(\2) if \1", "if " + ramas)
            linea = pone + re.sub(r"\{ (.*?) \}$", r"(\1)", ramas)
        if linea:
            salida.append(linea)
    return salida


def partes(alfa, correlada, m):
    x = min(max((alfa ** .5 - 0.045) * (15 / (1 - 0.045)), 0), 15)
    i = min(int(x), 14)

    class R:
        pass
    r = R()
    r.alfa, r.inicio, r.entre = alfa, 16 * correlada + i, x - i
    env = dict(r=r, m=m, clamp=lambda v, a, b: min(max(v, a), b), min=min, borde=lambda c: (1 - min(max(c, 0), 1)) ** 5,
               mezcla=lambda a, b, k: a + (b - a) * k, VUELTAS=tabla_procesador("VUELTAS"))
    *pasos, final = orden_blood("Vuelta.partes")
    exec("\n".join(pasos), env)
    return np.array(eval(final, env))


class VueltaGgx(unittest.TestCase):
    def test_misma_tabla(self):
        debe = np.concatenate([tabla_procesador("VUELTAS"), tabla_procesador("MEDIAS")]).astype(np.float32)
        self.assertEqual(len(debe), 2 * (2 * 16 * 18 + 32))
        np.testing.assert_array_equal(tabla_tarjeta(), debe)

    def test_misma_luz(self):
        # Entre los nodos y justo en ellos, de rasante a de frente, con las dos sombras.
        t = vuelta_tarjeta()
        for fila in (0, 1):
            for aspereza in (0.045, 0.1, 0.27, 0.5, 0.83, 1.0):
                alfa = aspereza ** 2
                for m in (0.0, 1e-4, 1e-3, 0.004, 0.01, 0.03, 0.08, 0.2, 0.45, 0.7, 0.95, 1.0):
                    da = t["vuelta_ggx"](np.float32(alfa), np.float32(m), np.uint32(16 * fila))
                    np.testing.assert_allclose(da, partes(alfa, fila, m), atol=3e-5, err_msg=f"{fila} {aspereza} {m}")

    def test_misma_media(self):
        t = vuelta_tarjeta()
        medias = tabla_procesador("MEDIAS").reshape(2, 16, 2)
        for fila in (0, 1):
            for aspereza in np.linspace(0.045, 1.0, 40):
                x = (aspereza - 0.045) * 15 / 0.955
                i = min(int(x), 14)
                debe = medias[fila, i] + (medias[fila, i + 1] - medias[fila, i]) * (x - i)
                da = t["vuelta_media"](np.float32(aspereza ** 2), np.uint32(16 * fila))
                np.testing.assert_allclose(da, debe, atol=2e-5)


def registro(campos):
    return lambda *v: SimpleNamespace(**dict(zip(campos.split(), v, strict=True)))


def procesos_tarjeta():
    """`historia` y lo que usa, en 64 bits para que solo cuenten las fórmulas."""
    f = np.float64
    camino = leer("tarjeta/gpu/camino.inc")
    trozos = [leer("tarjeta/gpu/materia.inc").split("TEXTO(\n")[1].split("fn por_niveles")[0],
              re.search(r"fn suave01[^\n]*", leer("tarjeta/gpu/materia.inc"))[0],
              leer("tarjeta/gpu/procesos.inc").split("TEXTO(\n")[1].split("\n);")[0],
              camino[camino.index("fn paso_en("):camino.index("@dib\n// El canto que da la luz")],
              camino[camino.index("fn historia("):camino.index("// El relieve que no cabe")]]
    fuente = re.sub(r"//[^\n]*", "", "\n".join(trozos))
    fuente = re.sub(r"@amplio\b(.*?)(?:@normal\b(.*?))?@finA\b", lambda m: m[2] or "", fuente, flags=re.S)
    fuente = re.sub(r"for \(var (\w+) = ([^;]+); \1 (<=?) ([^;]+); \1\+\+\)",
                    lambda m: f"for {m[1]} in range({m[2]}, {m[4]}{' + 1u' if m[3] == '<=' else ''})", fuente)
    fuente = re.sub(r"var (\w+): array<f32, (\d+)>;", r"var \1 = ceros(\2);", fuente)
    # En WGSL asignar copia el registro.
    fuente = re.sub(r"(\b[\w.]+) = ([a-z]\w*(?:\.\w+)?);", r"\1 = copy(\2);", fuente)
    fuente = re.sub(r"return ([a-z]\w*);", r"return copy(\1);", fuente)
    vector = lambda n, t: lambda *v: np.array(v * n if len(v) == 1 else v, dtype=t)
    env = dict(f32=f, u32=np.uint32, vec2u=vector(2, np.uint32), vec2f=vector(2, f), vec3f=vector(3, f), vec4f=vector(4, f),
               dot=np.dot, cross=np.cross, floor=np.floor, sin=np.sin, cos=np.cos, sqrt=np.sqrt, clamp=np.clip, abs=abs, min=min, max=max,
               length=np.linalg.norm, normalize=lambda v: v / np.linalg.norm(v), select=lambda a, b, c: b if c else a,
               mix=lambda a, b, t: a + (b - a) * t, ceros=np.zeros, copy=copy, aj=SimpleNamespace(sin_mezcla=128), pintadas=[],
               Toca=registro("color metal aspereza alto"), Paso=registro("eje tipo tinta ancho fuerza profundidad sal"),
               Lugar=registro("p saliente n hundido arriba dibujo huella pixel"), Estado=registro("base visible altura cubierta fondo capa"))
    exec("\n".join(expresiones(fuente)), env)
    return env


def receta_tarjeta(cual, pasos):
    """La receta aplanada como la sube `receta_plana`, con las medias de `procesos/tarjeta_tests.blood`."""
    cero = np.zeros(3)
    nada = dict(u=cero, clase=0, v=cero, escala=0.0, w=cero, semilla=0, otro=cero, relieve=0.0, desgaste=0.0, polvo=0.0, n0=0, n1=0)

    def pintada(color=cero, metal=0.0, luz=cero, aspereza=0.0, **m):
        return SimpleNamespace(m=SimpleNamespace(**(nada | m)), color=np.array(color, dtype=float), metal=metal, luz=np.array(luz), aspereza=aspereza)
    dibujo, metal = ((2, 1.0), (0, 0.75), (0, 0.9), (1, 0.0))[cual]
    tintas = {11: (0.33, 0.073, 0.018), 12: (0.46, 0.39, 0.29)}
    out = [pintada((0.52, 0.53, 0.54), metal, aspereza=0.48, semilla=len(pasos), n0=1 | dibujo << 1)]
    for _, tipo, fuerza, ancho, hondo, sal in pasos:
        out.append(pintada(u=np.array([1.0, 0.0, 0.0]), clase=int(tipo), v=np.array(tintas.get(tipo, (0.035, 0.19, 0.32))),
                           escala=ancho, desgaste=fuerza, relieve=hondo, semilla=np.uint32(sal)))
    for x in range(9 * len(pasos)):
        a = x * 7 % 11 / 100 - 0.05
        out.append(pintada((a, -a, a * 0.5), a, (x * 5 % 9 / 100, 0.2 + x * 3 % 7 / 10, 0.0), a * -0.5,
                           u=np.full(3, a * 0.2), escala=a * 0.02, relieve=a * 0.01, desgaste=a * 0.3, polvo=a * 0.1))
    return out


class Procesos(unittest.TestCase):
    def test_mismos_pasos(self):
        # `procesos/tarjeta_tests.blood` comprueba que el procesador da estos mismos números.
        texto = leer("procesos/tarjeta_tests.blood")
        tabla = lambda n, lado: np.array(re.findall(NUMERO, re.search(rf"const {n}: .*?= \[\n(.*?)\n\]", texto, re.S)[1]), dtype=float).reshape(-1, lado)
        pasos, casos = tabla("PASOS", 6), tabla("CASOS", 9)
        self.assertEqual({int(c[0]) for c in casos}, {0, 1, 2, 3})
        t = procesos_tarjeta()
        normales = np.array([(0.0, -1.0, 0.0), (0.0, 0.0, 1.0), (0.6, 0.0, 0.8)])
        anchos = (0.0, 0.05, 0.4, 1.0, 1.7)
        material = SimpleNamespace(escala=50.0, n1=0, relieve=0.8)
        with np.errstate(over="ignore"):
            for cual, k, pixel, *debe in casos:
                t["pintadas"] = receta_tarjeta(int(cual), [p for p in pasos if p[0] == cual])
                lugar = np.array([k * 1.37 + 0.21, 0.4 - k * 0.83, k * 2.11 - 5.0])
                k = int(k)
                x = t["historia"](material, lugar, normales[k % 3], np.array([0.0, 0.0, 1.0]), k % 7 * 0.25 - 0.5, anchos[k % 5], False, pixel)
                np.testing.assert_allclose([*x.color, x.metal, x.aspereza, x.alto / 0.8], debe, atol=1e-6, err_msg=f"receta {cual}, lugar {k}")


if __name__ == "__main__":
    unittest.main()
