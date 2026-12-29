"""Prueba las expresiones de los dos .inc sin DXC ni tarjeta. Python 3.10+, numpy 2.

Solo interpreta el subconjunto de WGSL de materia. Redondea cada operación
por separado (sin FMA ni reordenamiento del controlador). El PNG en tarjeta
sigue siendo necesario para aceptar un cambio.
"""
import re
from pathlib import Path
from types import SimpleNamespace
import numpy as np

GPU = Path(__file__).resolve().parents[1] / "tarjeta/gpu"
CLASES = (1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13)
PAPEL = 11  # conserva las diferencias: ver `deriva` en materia_rapida.inc


def expresiones(texto):
    texto = re.sub(r"//[^\n]*|@si|@fin|struct \w+ \{[^}]*\}", "", texto)
    texto = re.sub(r"fn por_niveles.*?(?=const ORIGEN)", "", texto, flags=re.S)
    texto = re.sub(r"fn (\w+)\((.*?)\) -> \w+", lambda m:
                   "def " + m[1] + "(" + re.sub(r": \w+", "", m[2]) + ")", texto)
    texto = re.sub(r"for \(var i = 0u; i < (\w+); i\+\+\)", r"for i in range(\1)", texto)
    texto = texto.replace("i / ", "i // ").replace("switch (m.clase)", "match m.clase")
    texto = texto.replace("default:", "case _:").replace("case 4u, 5u", "case 4u | 5u")
    texto = re.sub(r"case (\d+)u", r"case \1", texto).replace("| 5u:", "| 5:")
    texto = re.sub(r"\b(0x[\da-f]+|\d+)u\b", r"u32(\1)", texto)
    texto = re.sub(r"\b(\d+\.\d+(?:e-\d+)?)", r"f32(\1)", texto)
    texto = re.sub(r"\b(?:var|let) |const |: f32", "", texto)
    texto = texto.replace("else if", "elif").replace("&&", " and ").replace("||", " or ")
    texto = re.sub(r"!(?!=)", " not ", texto).replace("true", "True").replace("false", "False")
    texto = texto.replace("m.w", "m.eje_w")
    for i, eje in enumerate("xyzw"):
        texto = re.sub(rf"\.{eje}\b", f"[{i}]", texto)
    texto = texto.replace(".yzw", "[1:]").replace("m.eje_w", "m.w")
    texto = re.sub(r"(\w+(?:\.\w+)?) ([+*-])= ([^;]+);", r"\1 = \1 \2 (\3);", texto)
    nivel = 0
    for trozo in re.findall(r"[^{};]*[{};]", texto):
        linea = " ".join(trozo[:-1].split()).rstrip(":")
        if trozo[-1] == "}":
            nivel -= 1
        elif linea:
            yield "    " * nivel + linea + (":" if trozo[-1] == "{" else "")
            nivel += int(trozo[-1] == "{")


def shader(real):
    def vector(n, tipo):
        return lambda *v: np.array(v * n if len(v) == 1 else v, dtype=tipo)

    def registro(campos):
        return lambda *v: SimpleNamespace(**dict(zip(campos.split(), v, strict=True)))

    entorno = dict(f32=real, u32=np.uint32, vec2u=vector(2, np.uint32), vec2f=vector(2, real),
                   vec3f=vector(3, real), vec4f=vector(4, real), dot=np.dot, floor=np.floor,
                   sin=np.sin, cos=np.cos, atan2=np.arctan2, sqrt=np.sqrt, clamp=np.clip,
                   length=lambda v: np.sqrt(np.dot(v, v)), select=lambda a,b,c: b if c else a,
                   mix=lambda a,b,t: a + (b-a)*t, Toca3=registro("t hu hv"),
                   TocaGrad=registro("t grad"), EjesPlano=registro("ea eb a b"))
    for nombre in ("materia.inc", "materia_rapida.inc"):
        fuente = (GPU / nombre).read_text(encoding="utf8").split("TEXTO(\n")[1].split("\n);")[0]
        exec("\n".join(expresiones(fuente)), entorno)
    return SimpleNamespace(**entorno)


def datos(real, clase, escala, i, modo):
    ejes = np.eye(3, dtype=real)
    if i % 2:
        ejes = np.array([[.6, .8, 0], [-.64, .48, .6], [.48, -.36, .8]], dtype=real)
    return SimpleNamespace(u=ejes[0], v=ejes[1], w=ejes[2], clase=clase, escala=real(escala),
                           n1=modo, semilla=np.uint32(i * 101), relieve=real(.9),
                           desgaste=real((0, .6, 1)[i % 3]), polvo=real(.4),
                           otro=np.array([.6, .3, .1], dtype=real))


def base(real):
    return SimpleNamespace(color=np.array([.1, .2, .3], dtype=real),
                           metal=real(.1), aspereza=real(.4), alto=real(0))


def bits(t):
    return np.array([*t.color, t.metal, t.aspereza, t.alto], dtype=np.float32).view(np.uint32)


def vectores_azar32():
    s = shader(np.float32)
    for x, y, z, sem, esperado in [(0, 0, 0, 0, 15613533), (-1, 3, 5, 303, 1524885),
                                   (1048576, -1048576, 1, 4294967295, 13007105)]:
        assert s.dado32(x, y, z, np.uint32(sem)) * 16777216 == esperado


def crater_saturado():
    s = shader(np.float32)
    for signo in (-1, 1):
        p = np.array([signo * 1048577.5, .45, .7], dtype=np.float32)
        for semilla in (13, 303):
            for modo in (1, 5):
                azar = bool(modo & 4)
                sem = np.uint32(semilla)
                ref = s.crateres_grad(p, sem, modo & ~1)
                if not azar:
                    assert s.crateres(p, sem) == ref[0]
                assert s.crateres_n(p, sem, azar) == ref[0]
                assert np.array_equal(s.crateres_grad(p, sem, modo), ref)


def paridad():
    f = np.float32
    s = shader(f)
    rng = np.random.default_rng(514)
    for cl in CLASES:
        for i in range(96):
            e = (.001, .7, 1., 14., 62., 1000., 1e6)[i % 7]
            m = datos(f, cl, e, i, 1)
            q = (rng.uniform(-3, 3, 3) * e).astype(f)
            if i % 4 == 0:
                q[0] = f(e)
            paso = f((.015, 1.68)[i % 2])
            puntos = (q, q + m.u * paso, q + m.v * paso)
            args = (m.w, f(.7), f((0., .1, .42, 1., -.69)[i % 5]))
            ref = [s.en(m, base(f), p, *args, k != 0) for k,p in enumerate(puntos)]
            a = s.en_atajos(m, base(f), q, *args, False)
            g = s.en3_atajos(m, base(f), *puntos, *args, False)
            contexto = cl, i, q
            m.n1 |= 2
            assert s.deriva(m) == (cl != PAPEL)
            iguales = [a, g.t]
            if s.deriva(m):
                grad = s.en_grad(m, base(f), q, *args, False)
                assert np.isfinite(grad.grad).all()
                iguales.append(grad.t)
            for t in iguales:
                assert np.array_equal(bits(t), bits(ref[0])), (contexto, bits(t), bits(ref[0]))
            for h,t in zip((g.hu, g.hv), ref[1:]):
                assert h.tobytes() == t.alto.tobytes(), (contexto, h, t.alto)
    print("Paridad f32 de los 12 materiales")


def relieve_lejos():
    # Ejecutar el bucle de chocar. Fijar la huella y la secuencia de muestras,
    # registrar los puntos que entran y contrastar la covarianza con numpy.
    f = np.float32
    s = shader(f)
    fuente = (GPU / "camino.inc").read_text(encoding="utf8")
    cuerpo = fuente[fuente.index("    let atajos = pinta.m"):fuente.index("    if (hay) { n = gira")]
    cuerpo = re.sub(r"let va = vuelve\(marco, d\);.*?dy = proyectar.*?;", "", cuerpo, flags=re.S)
    cuerpo = cuerpo.replace("for (var vuelta = 0u; vuelta < veces; vuelta++)", "for vuelta in range(veces)")
    codigo = "\n".join(expresiones(cuerpo)).replace(" / por_punto", " // por_punto")
    q = np.array([.34, .72, -.28], dtype=f)
    m = datos(f, 10, 1.2, 2, 0)
    for hay, puntos in ((False, 0), (True, 0), (True, 2), (True, 7), (True, 32)):
        for modo in range(8):
            m.n1 = modo
            indices, visitas = [], []
            def par(h, dado, i):
                indices.append(int(i))
                return [f(.3)]
            def registra(fn):
                def visita(m, t, p, *args):
                    visitas.append((p, args[-1]))
                    return fn(m, base(f), p, *args)
                return visita
            env = dict(vars(s), pinta=SimpleNamespace(m=m), q=q, e=SimpleNamespace(a=m.u, b=m.v),
                       local=m.w, n=m.w, canto=f(.5), h=0, base=base(f), hay=hay, pasa=f(puntos > 0),
                       marco=SimpleNamespace(n2=puntos), dx=m.u[:2], dy=m.v[:2], par=par, PI=f(np.pi),
                       paso=f(.17), FINO=f(.015), log=np.log, veces=3 if hay else 1,
                       Varia=lambda media, xx, xy, yy: SimpleNamespace(media=media, xx=xx, xy=xy, yy=yy))
            for nombre in ("en", "en_grad", "en3_atajos", "en_atajos"):
                env[nombre] = registra(env[nombre])
            exec(codigo, env)
            assert indices == (list(range(1100, 1101 + puntos)) if puntos else [])
            assert np.array_equal(visitas[0][0], q) and not visitas[0][1]
            assert all(solo for _, solo in visitas[1:])
            paso = 1 if modo & 3 else 3
            assert len(visitas) == (1 + puntos * paso if puntos or not hay else paso)
            r = env["r"]
            todo = np.array([*r.media, r.xx, r.xy, r.yy], dtype=f)
            if modo % 2 == 0:
                antes = todo, bits(env["t"])
            else:
                assert np.array_equal(antes[0], todo) and np.array_equal(antes[1], bits(env["t"]))
            if puntos and modo & 2:
                pendientes = [s.en_grad(m, base(f), p, m.w, f(1), f(.5), True).grad[:2]
                              for p, _ in visitas[1:]]
                v = np.clip(pendientes, -1.5, 1.5)
                cov = np.cov(v.T, bias=True)
                assert np.allclose(r.media, v.mean(axis=0), atol=1e-6)
                assert np.allclose(todo[2:] / puntos, cov[[0, 0, 1], [0, 1, 1]], atol=1e-6)
    print("Relieve cercano, apagado y lejano en las ocho combinaciones")


def derivadas():
    # Diferencias en doble precisión para que el redondeo de la resta no
    # domine. No se desecha ningún punto en función del error observado.
    f = np.float64
    s = shader(f)
    rng = np.random.default_rng(592)
    for cl in CLASES:
        if cl == PAPEL:
            continue
        peor = 0.
        for i in range(144):
            e = (.001, .1, 1., 2., 42., 80., 300., 5000.)[i % 8]
            m = datos(f, cl, e, i, 2 | ((i // 8) % 2) | ((i // 16) % 2 * 4))
            q = rng.uniform(-1, 1, 3) * e
            args = ((m.u, m.v, m.w)[i % 3], f(.8), f((.42, .55, 0., .7)[i % 4]), True)
            # La referencia de 64 bits es siempre en(), incluso con atajos.
            en = s.en_atajos if m.n1 & 4 else s.en
            def alto(p):
                return en(m, base(f), p, *args).alto
            g = s.en_grad(m, base(f), q, *args)
            assert abs(g.t.alto - alto(q)) < 1e-10
            h = min(e * 1e-7, 1e-6)
            for j, dp in enumerate(np.eye(3) * h):
                d = (alto(q + dp) - alto(q - dp)) / (2*h)
                err = abs(d - g.grad[j]) / (1 + abs(d))
                assert err < 3e-5, (cl, i, e, q, j, d, g.grad[j])
                peor = max(err, peor)
        print(f"Pendiente {cl:2}: error escalado máximo {peor:.2g}", flush=True)

    # El centro de la tabla es una cúspide, sus vecinos sí tienen pendiente.
    m = datos(f, 1, 1., 2, 2)
    for y in (.499995, .5, .500005):
        q = np.array([.13, y, .38])
        args = (m.w, f(.8), f(.6), True)
        d = m.v * 1e-8
        a, b = (s.en(m, base(f), q + v, *args).alto for v in (d, -d))
        assert abs(s.en_grad(m, base(f), q, *args).grad[1] - (a-b)/2e-8) < 1e-6
    for x in (-1048576., -1., 0., 1., 1048576.):
        for lado in (-1., 0., 1.):
            p = np.array([x + lado * 1e-5, .23, -.7])
            for modo in (2, 3, 6, 7):
                dp = np.array([1e-7, 0., 0.])
                a, b = (s.ruido_n(p + v, np.uint32(303), bool(modo & 4)) for v in (dp, -dp))
                dx = s.ruido_grad(p, np.uint32(303), modo)[1]
                assert abs(dx - (a-b)/2e-7) < 1e-6


if __name__ == "__main__":
    with np.errstate(over="ignore", invalid="raise", divide="raise"):
        vectores_azar32()
        crater_saturado()
        relieve_lejos()
        derivadas()
        paridad()
