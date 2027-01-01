"""Compara las fórmulas de suelo de Blood y WGSL sin compilar ni dibujar."""
import re
from types import SimpleNamespace
import numpy as np
from probar_shader import GPU, datos, shader
from probar_procesador import V3


def procesador(gpu):
    # El ruido y la clave de celda ya se prueban por separado. Aquí se
    # comparten en doble precisión y se interpreta la receta de Blood.
    def fibra(p, s, peso):
        return gpu.fibra_tabla(np.array([p.x, p.y, p.z]), np.uint32(s), peso)

    env = dict(motor=SimpleNamespace(v3=V3), Toque=SimpleNamespace, parejo=lambda x: V3(x,x,x),
               clamp=np.clip, sin=np.sin, cos=np.cos, sqrt=np.sqrt, floor=np.floor,
               escalar=gpu.escalar, orilla=gpu.orilla, mezclado=gpu.mix, fibra_tabla=fibra,
               clave_tabla=lambda a,b,c,s: gpu.clave_tabla(a,b,c,np.uint32(s)),
               pcg32=gpu.pcg32, parte_tabla=gpu.parte_tabla, cabe_tabla=gpu.cabe_tabla,
               perdida_tabla=gpu.perdida_tabla, mixto=lambda a,b,t: a.add(b.sub(a).mul(t)))
    src = (GPU.parents[1] / "pantalla/materia_suelo.blood").read_text(encoding="utf8")
    out = []
    for line in src.splitlines():
        if not line or line.startswith(("namespace", "///", "}")):
            continue
        line = re.sub(r"(?:priv )?fn (?:Hecha\.)?(\w+)\((.*)\) -> [\w.]+ {",
                      lambda m: "def "+m[1]+"("+re.sub(r": [\w.]+","",m[2])+ "):", line)
        line = line.replace("let ", "").replace("std.f64.", "").replace(".wrapping_mul(101u64)", " * 101").replace("u32", "")
        line = line.replace("||", "or").replace("!lejano", "not lejano").replace(".Tierra", "19")
        line = re.sub(r"= if tierra { (.*?) } else { (.*?) }", r"= \1 if tierra else \2", line)
        line = re.sub(r"Toque { (.*) }", lambda m: "Toque("+m[1].replace(": ", "=")+")", line)
        line = line.replace("} else {", "else:").replace(" {", ":").replace(" }", "")
        if line.strip() in ("t",) or line.startswith(("    mezclado(", "    inclusion(")):
            line = "    return "+line.strip()
        if line.strip() != "}":
            out.append(line)
    exec("\n".join(out), env)
    return env["suelo"]


def probar():
    f = np.float32
    gpu = shader(f)
    doble = shader(np.float64)
    cpu = procesador(doble)
    rng = np.random.default_rng(2026)
    for clase, periodo in ((18, 4.6), (19, 8.7)):
        m = datos(f, clase, 50, 2, 6)
        assert not gpu.deriva(m)
        n = np.array([1,1,1], dtype=f) / np.sqrt(f(3))
        h = SimpleNamespace(clase=clase, escala=50, semilla=2, desgaste=1., relieve=.9,
                            u=V3(*m.u), v=V3(*m.v), w=V3(*m.w),
                            plano=lambda p,n: (p.y,p.z), pesos_lados=lambda n: V3(1/3,1/3,1/3))
        for lados in (False, True):
            h.lados = lados
            m.n1 = 38 if lados else 6
            m.otro = np.array([.72,.85,.8 if clase == 18 and not lados else 0], dtype=f)
            h.otro = V3(*map(float, m.otro))
            for ancho in (.07, 3.8):
                def muestra(q):
                    t = gpu.suelo(m, q, n, f(.8), f(ancho), False)
                    x = cpu(h, V3(*map(float,q)), None, .8, ancho, False)
                    a = np.array([*t.color, t.metal, t.alto, t.aspereza])
                    b = np.array([x.color.x,x.color.y,x.color.z,x.metal,x.alto,x.aspereza])
                    assert np.isfinite(a).all() and np.isfinite(b).all()
                    assert max(abs(a-b)) < .0002, (clase, q, a, b)
                    return a
                pares = []
                for q in rng.uniform(-20,20,(80,3)).astype(f):
                    pares.append([muestra(q), muestra(q+np.array([0,periodo,0],dtype=f))])
                y = np.array(pares)[:,:,4]
                assert np.std(y) > .003
                assert abs(np.corrcoef(y.T)[0,1]) < .9
                print(clase, lados, ancho, "correlación de altura vecina", round(np.corrcoef(y.T)[0,1],3))


if __name__ == "__main__":
    with np.errstate(over="ignore", divide="raise", invalid="raise"):
        probar()
