"""Compara la pendiente del procesador con la de la tarjeta y con diferencias pequeñas, sin compilar.

Traduce `pantalla/materia_derivada.blood` a Python y la enfrenta a `en_grad` y a `en` de los .inc, todo en 64 bits.
No sustituye a las pruebas de Blood.
"""
import re
from pathlib import Path
from types import SimpleNamespace
import numpy as np
from probar_shader import CLASES, PAPEL, base, datos, shader

BLOOD = Path(__file__).resolve().parents[1] / "pantalla/materia_derivada.blood"
NOMBRES = dict(zip(CLASES, "Madera Pintura Metal Pared Ladrillo Roca Paneles Plano Tela Papel Carton Ceramica".split()))


class V3:
    def __init__(self, x, y, z): self.x, self.y, self.z = x, y, z
    def add(self, o): return V3(self.x + o.x, self.y + o.y, self.z + o.z)
    def sub(self, o): return V3(self.x - o.x, self.y - o.y, self.z - o.z)
    def mul(self, k): return V3(self.x * k, self.y * k, self.z * k)
    def dot(self, o): return self.x * o.x + self.y * o.y + self.z * o.z
    def len(self): return self.dot(self) ** .5


def expresion(x):
    x = re.sub(r"\((i[^()]*)\)\.to_f64\(\)", r"float(\1)", x)
    x = re.sub(r"\bi / ", "i // ", x)
    x = re.sub(r"m\.clase ([!=]=) \.(\w+)", r"m.clase \1 '\2'", x)
    x = re.sub(r"\.wrapping_(add|mul)\((\w+?)(?:u64)?\)", lambda m: (" + " if m[1] == "add" else " * ") + m[2], x)
    x = re.sub(r"!(?!=)", "not ", x).replace("false", "False")
    return x.replace("&&", "and").replace("||", "or").replace("std.f64.", "")


def traduce(texto):
    """Una orden por línea, o `if … { orden }` seguidos; lo demás falla."""
    out, nivel = ["class Hecha: pass"], 0
    for linea in re.sub(r"//[^\n]*", "", texto).splitlines():
        for trozo in re.findall(r"[^{}]*[{}]|[^{}]+$", linea.strip()) if not linea.startswith(("priv fn cuesta", "priv fn rampa", "struct", "@", "namespace")) else []:
            fin = trozo[-1] if trozo[-1] in "{}" else ""
            o = trozo.rstrip("{}").strip()
            if o:
                if m := re.match(r"(?:priv )?fn ([\w.]+)\((.*)\) -> [\w.]+$", o):
                    o = f"def {m[1].split('.')[-1]}({re.sub(r': [\w.]+', '', m[2])})"
                elif m := re.match(r"for i in 0\.\.(\w+?)(?:u64)?$", o):
                    o = f"for i in range({m[1]})"
                else:
                    o = re.sub(r"^let (\w+)(?:: f64)? =", r"\1 =", o)
                    o = expresion(re.sub(r"^else if", "elif", o))
                if fin == "}" and re.match(r"(priv )?fn ", linea):
                    o = "return " + o
                out.append("    " * nivel + o + (":" if fin == "{" else ""))
            nivel += (fin == "{") - (fin == "}")
    assert nivel == 0
    return "\n".join(out[1:])


def procesador(s):
    def rampa(v, d): return SimpleNamespace(v=v, d=d)
    def cuesta_de(v, g): return SimpleNamespace(v=v, g=g)
    env = dict(motor=SimpleNamespace(v3=V3), rampa=rampa, cuesta_de=cuesta_de,
               cuesta=lambda v, x, y, z: cuesta_de(v, V3(x, y, z)),
               PI=6.283185307 / 2,  # la tarjeta escribe 2π así; en 32 bits es el mismo número
               entera=s.entera, escalar=s.escalar, suave01=s.suave01, mezclado=lambda a, b, t: a + (b - a) * t,
               dado_mat=lambda x, y, z, k, a32: s.dado_mat(x, y, z, np.uint32(k), a32),
               floor=np.floor, abs=abs, min=min, clamp=lambda x, a, b: min(max(x, a), b),
               sin=np.sin, cos=np.cos, sqrt=np.sqrt)
    # La función `cuesta` de Hecha se llama igual que el constructor: se separan.
    texto = traduce(BLOOD.read_text(encoding="utf8")).replace("def cuesta(m", "def material(m")
    exec(texto, env)
    return SimpleNamespace(**env)


def principal():
    f = np.float64
    s = shader(f)
    p = procesador(s)
    rng = np.random.default_rng(77)
    for cl in CLASES:
        tarjeta = resta = 0.
        for i in range(192):
            e = (.001, .1, 1., 2., 42., 80., 300., 5000.)[i % 8]
            m = datos(f, cl, e, i, 2 | ((i // 8) % 2 * 4))
            # Cada octavo punto cae justo en el borde de una celda.
            q = rng.uniform(-3, 3, 3) * e if i % 8 else np.round(rng.uniform(-3, 3, 3)) * e
            mira, canto = (m.u, m.v, m.w)[i % 3], f((.42, .55, 0., .7)[i % 4])
            h = SimpleNamespace(u=V3(*m.u), v=V3(*m.v), w=V3(*m.w), clase=NOMBRES[cl], escala=e, semilla=i,
                                relieve=m.relieve, desgaste=m.desgaste, azar32=bool(m.n1 & 4), derivada=True, lados=False, dibujo=False, limpio=False)
            assert p.deriva(h) == s.deriva(m) == (cl != PAPEL)
            if cl == PAPEL:
                continue
            alto = lambda x: s.en(m, base(f), x, mira, f(.8), canto, True).alto
            c = p.material(h, V3(*q), V3(*mira), canto)
            g = np.array([c.g.x, c.g.y, c.g.z])
            t = s.en_grad(m, base(f), q, mira, f(.8), canto, True)
            assert abs(c.v - alto(q)) <= 1e-11 * (1 + abs(c.v) + e), (cl, i, c.v, alto(q))
            assert np.isfinite(g).all() and np.isfinite(t.grad).all()
            tarjeta = max(tarjeta, np.max(np.abs(g - t.grad) / (1 + np.abs(g))))
            if i % 8:
                d = min(e * 1e-7, 1e-6)
                dif = np.array([(alto(q + x) - alto(q - x)) / (2 * d) for x in np.eye(3) * d])
                assert np.isfinite(dif).all()
                resta = max(resta, np.max(np.abs(g - dif) / (1 + np.abs(dif))))
        if cl == PAPEL:
            print(f"Clase {cl:2}: conserva las diferencias en los dos")
            continue
        assert tarjeta < 1e-9 and resta < 3e-5, (cl, tarjeta, resta)
        print(f"Clase {cl:2}: contra la tarjeta {tarjeta:.1e}, contra diferencias {resta:.1e}", flush=True)


if __name__ == "__main__":
    with np.errstate(over="ignore", invalid="raise", divide="raise"):
        principal()
