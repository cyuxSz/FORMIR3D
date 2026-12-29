"""Traduce a Blood las funciones de los mundos y del cielo (WGSL dentro de TEXTO): así el procesador y la tarjeta salen de las mismas cuentas.
Solo entiende la parte del lenguaje que usan esos programas. Uso: a_blood.py salida.blood planeta.inc cielo.inc"""
import re, sys

# Lo que ya existe en `pantalla` a mano, o solo lo usa la tarjeta.
FUERA = {"planeta_sencillo", "globo", "Globo", "estrellas", "nebulosa", "atardecer"}
TIPO = {"f32": "f64", "u32": "u32", "i32": "i64", "bool": "bool", "vec2f": "Par", "vec3f": "motor.V3", "vec4f": "Cuatro", "Toca": "Toque"}
CAMPOS = {"vec2f": "xy", "vec3f": "xyz", "vec4f": "xyzw"}
NIVEL = {"||": 1, "&&": 2, "==": 3, "!=": 3, "<": 3, ">": 3, "<=": 3, ">=": 3, "|": 4, "^": 5, "&": 6, "<<": 7, ">>": 7, "+": 8, "-": 8, "*": 9, "/": 9, "%": 9}
UNO = {"sqrt", "exp", "sin", "cos", "abs", "floor"}
estructuras, funciones = {"Toca": [("color", "vec3f"), ("metal", "f32"), ("aspereza", "f32"), ("alto", "f32")]}, {"escalar": "f32"}

# Lo que hay que guardar con un nombre antes de la orden que se está escribiendo.
ANTES, CUANTOS = [], [0]
def guarda(t):
    if re.fullmatch(r"\w+", t): return t
    CUANTOS[0] += 1; n = f"junto{CUANTOS[0]}"; ANTES.append(f"let {n} = {t}"); return n

def piezas(s):
    return re.findall(r"//[^\n]*|0x[0-9a-f]+u|\d+\.\d+(?:e-?\d+)?|\d+u?|\w+|->|&&|\|\||==|!=|<=|>=|<<|>>|\+\+|[-+*/^|&]=|\S", s)

class Lee:
    def __init__(self, t): self.t, self.i, self.v = t, 0, [{}]
    def ve(self): return self.t[self.i] if self.i < len(self.t) else ""
    def saca(self, x=None):
        a = self.t[self.i]; self.i += 1
        if x is not None and a != x: raise SystemExit(f"esperaba {x} y vino {a}: {' '.join(self.t[max(0, self.i - 25):self.i + 5])}")
        return a
    def es(self, x):
        if self.ve() == x: self.i += 1; return True
        return False
    def busca(self, n):
        for d in reversed(self.v):
            if n in d: return d[n]
        raise SystemExit(f"no conozco {n}: {' '.join(self.t[max(0, self.i - 25):self.i + 5])}")

    # Cada expresión es (texto, tipo, nivel); nivel 10 no necesita paréntesis.
    def expr(self, desde=1):
        a = self.unaria()
        while self.ve() in NIVEL and NIVEL[self.ve()] >= desde:
            op = self.saca(); a = junta(op, a, self.expr(NIVEL[op] + 1))
        return a
    def unaria(self):
        if self.es("-"):
            t, k, n = self.unaria()
            if k in CAMPOS: return (f"{suelto((t, k, n), 10)}.mul(-1.0)", k, 10)
            return (f"-{t}" if re.fullmatch(r"[\d.]+", t) else f"(0.0 - {suelto((t, k, n), 9)})", k, 10)
        if self.es("!"): return ("!" + suelto(self.unaria(), 10), "bool", 10)
        return self.tras(self.base())
    def tras(self, a):
        while self.es("."):
            c = self.saca(); t, k, n = a; t = suelto(a, 10)
            if k in CAMPOS and len(c) > 1:
                t = guarda(t)
                k2 = f"vec{len(c)}f"; a = (hace(k2, [f"{t}.{x}" for x in c]), k2, 10)
            elif k in CAMPOS: a = (f"{t}.{c}", "f32", 10)
            else: a = (f"{t}.{c}", dict(estructuras[k])[c], 10)
        return a
    def lista(self):
        out = []; self.saca("(")
        while not self.es(")"):
            out.append(self.expr()); self.es(",")
        return out
    def base(self):
        x = self.saca()
        if x == "(":
            a = self.expr(); self.saca(")"); return a
        if re.fullmatch(r"0x[0-9a-f]+u|\d+u", x): return (x[:-1] + "u32", "u32", 10)
        if re.fullmatch(r"\d+", x): return (x, "i32", 10)
        if re.match(r"\d", x): return (x, "f32", 10)
        if x in ("true", "false"): return (x, "bool", 10)
        if self.ve() == "(": return llama(x, self.lista())
        return (x, self.busca(x), 10)

    def bloque(self, h, nuevas=None):
        """Lo que va entre llaves, ya con su sangría."""
        self.v.append(dict(nuevas or {})); self.saca("{"); out = []
        while not self.es("}"):
            if self.ve().startswith("//"): out.append("    " * h + self.saca()); continue
            # Cada orden saca primero lo que necesitó guardar.
            fuera = ANTES[:]; ANTES.clear(); o = self.orden(h)
            out += ["    " * h + l for l in o]; ANTES[:] = fuera
        self.v.pop(); return out
    def cuerpo(self, h, nuevas=None):
        b = self.bloque(1, nuevas)
        if len(b) == 1 and len(b[0]) < 110 and "//" not in b[0]: return " " + b[0].strip() + " }"
        return "\n" + "\n".join(b) + "\n}"
    def orden(self, h):
        o = self.una(h); a = ANTES[:]; ANTES.clear(); return a + o
    def una(self, h):
        x = self.ve()
        if x == "for":
            self.saca(); self.saca("("); self.saca("var"); i = self.saca(); self.saca("="); a = self.expr(); self.saca(";")
            self.v.append({i: "u32"}); self.saca(i); self.saca("<"); b = self.expr(); self.saca(";"); self.saca(i); self.saca("++"); self.saca(")")
            c = f"for {i} in {a[0]}..{suelto(b, 8)} {{" + self.cuerpo(h); self.v.pop(); return c.split("\n")
        if x == "if":
            c = ""
            while True:
                self.saca("if"); a = self.expr(); c += f"if {a[0]} {{" + self.cuerpo(h)
                if not self.es("else"): break
                c += " else "
                if self.ve() != "if": c += "{" + self.cuerpo(h); break
            return c.split("\n")
        if x in ("let", "var"):
            self.saca(); n = self.saca(); t = self.saca() if self.es(":") else None
            self.saca("="); a = self.expr(); self.saca(";"); self.v[-1][n] = t or a[1]
            # Un número solo necesita que se diga su tipo.
            return [f"let {n}{': ' + TIPO[a[1]] if re.fullmatch(r'-?[0-9.]+', a[0]) else ''} = {a[0]}"]
        if x == "return":
            self.saca(); a = self.expr(); self.saca(";"); return [f"return {a[0]}"]
        if x in ("break", "continue"): self.saca(); self.saca(";"); return [x]
        a = self.tras(self.base()); op = self.saca(); b = self.expr(); self.saca(";")
        if op == "=": return [f"{a[0]} = {b[0]}"]
        if a[1] == "f32" and op != "^=": return [f"{a[0]} {op} {b[0]}"]
        return [f"{a[0]} = {junta(op[:-1], a, b)[0]}"]

def suelto(a, nivel): return a[0] if a[2] >= nivel else f"({a[0]})"
def hace(k, partes):
    if k == "vec3f": return "parejo(" + partes[0] + ")" if len(partes) == 1 else f"motor.v3({', '.join(partes)})"
    return f"{TIPO[k]} {{ {', '.join(f'{c}: {p}' for c, p in zip(CAMPOS[k], partes * (len(k) if len(partes) == 1 else 1)))} }}"
def junta(op, a, b):
    n = NIVEL[op]
    if a[1] in CAMPOS or b[1] in CAMPOS:
        k = a[1] if a[1] in CAMPOS else b[1]
        if op == "*" and a[1] == b[1]: return (f"por_canal({a[0]}, {b[0]})", k, 10)
        if op == "*": v, e = (a, b) if a[1] in CAMPOS else (b, a); return (f"{suelto(v, 10)}.mul({e[0]})", k, 10)
        if op == "/": return (f"{suelto(a, 10)}.mul(1.0 / {suelto(b, 10)})", k, 10)
        # Un número suelto vale para los tres canales.
        if a[1] == "f32": a = (f"parejo({a[0]})", k, 10)
        if b[1] == "f32": b = (f"parejo({b[0]})", k, 10)
        assert a[1] == b[1] and (k == "vec3f" or "parejo" not in a[0] + b[0]), (op, a, b)
        return (f"{suelto(a, 10)}.{'add' if op == '+' else 'sub'}({b[0]})", k, 10)
    if a[1] == "u32" and op in "+*": return (f"{suelto(a, 10)}.wrapping_{'add' if op == '+' else 'mul'}({b[0]})", "u32", 10)
    k = "bool" if n <= 3 else a[1]
    # Con los bits, los paréntesis se ponen siempre: su orden no es igual en todos los lenguajes.
    if 4 <= n <= 7: return (f"{suelto(a, 10)} {op} {suelto(b, 10)}", k, 4)
    return (f"{suelto(a, n)} {op} {suelto(b, n + 1)}", k, n)
def llama(f, a):
    t = [x[0] for x in a]
    k = a[0][1] if a else ""
    if f in CAMPOS:
        out = []
        for x in a:
            if x[1] in CAMPOS and not re.fullmatch(r"\w+", x[0]):
                # `v.xy * n` se reparte; lo demás se guarda antes con un nombre.
                m = re.fullmatch(r"Par \{ x: (\S+), y: (\S+) \}(?:\.mul\((.*)\))?", x[0])
                if m: out += [f"{c} * {m[3]}" if m[3] else c for c in (m[1], m[2])]
                else: n = guarda(x[0]); out += [f"{n}.{c}" for c in CAMPOS[x[1]]]
            elif x[1] in CAMPOS: out += [f"{x[0]}.{c}" for c in CAMPOS[x[1]]]
            else: out.append(x[0])
        return (hace(f, out), f, 10)
    if f in estructuras: return (f"{TIPO.get(f, f)} {{ {', '.join(f'{c}: {x}' for (c, _), x in zip(estructuras[f], t, strict=True))} }}", f, 10)
    v = suelto(a[0], 10)
    if f == "f32": return (f"{v}.to_f64()", "f32", 10)
    if f == "i32": return (f"{v}.to_i64()", "i32", 10)
    if f == "u32": return (f"{v}.to_u32()", "u32", 10)
    if f == "select": return (f"(if {t[2]} {{ {t[1]} }} else {{ {t[0]} }})", k, 10)
    if k in CAMPOS:
        d = {"dot": ("dot", "f32"), "cross": ("cross", k), "normalize": ("unit", k), "length": ("len", "f32"), "min": ("low", k), "max": ("high", k)}
        if f in d: return (f"{v}.{d[f][0]}({', '.join(t[1:])})", d[f][1], 10)
        if f == "floor": return (f"abajo({t[0]})", k, 10)
        if f == "exp": return (f"exp3({t[0]})", k, 10)
        if f == "clamp": return (f"{v}.high({t[1]}).low({t[2]})", k, 10)
        if f == "mix": return (f"{'mixto' if a[2][1] == 'f32' else 'mixto3'}({', '.join(t)})", k, 10)
    if f in UNO: return (f"std.f64.{f}({t[0]})", "f32", 10)
    if f in ("min", "max", "clamp", "pow", "atan2"): return (f"std.f64.{f}({', '.join(t)})", "f32", 10)
    if f == "log": return (f"std.f64.ln({t[0]})", "f32", 10)
    if f == "step": return (f"(if {t[1]} >= {t[0]} {{ 1.0 }} else {{ 0.0 }})", "f32", 10)
    if f == "mix": return (f"mezclado({', '.join(t)})", "f32", 10)
    if f not in funciones: raise SystemExit(f"no conozco la función {f}")
    return (f"{f}({', '.join(t)})", funciones[f], 10)

def traduce(s):
    for m in re.finditer(r"fn (\w+)\([^)]*\) -> (\w+)", s): funciones[m[1]] = m[2]
    p = Lee(piezas(s)); out = []; nota = []
    while p.i < len(p.t):
        x = p.saca()
        if x.startswith("//"): nota.append("/" + x); continue
        n = p.saca(); campos = []
        cierra = "}" if x == "struct" else ")"; p.saca()
        while not p.es(cierra):
            c = p.saca(); p.saca(":"); campos.append((c, p.saca())); p.es(",")
        if x == "struct":
            if n not in FUERA:
                estructuras[n] = campos
                out += nota + ["@derive(Copy)", f"struct {n} {{ {', '.join(f'{c}: {TIPO.get(t, t)}' for c, t in campos)} }}", ""]
        else:
            p.saca("->"); r = p.saca()
            if n in FUERA:
                hondo = 0
                while True:
                    c = p.saca(); hondo += (c == "{") - (c == "}")
                    if hondo == 0: break
            else:
                b = p.bloque(1, dict(campos)); b[-1] = re.sub(r"^    return ", "    ", b[-1])
                out += nota + [f"fn {n}({', '.join(f'{c}: {TIPO.get(t, t)}' for c, t in campos)}) -> {TIPO.get(r, r)} {{"] + b + ["}", ""]
        nota = []
    return out

CABEZA = """/// Generado por tarjeta/gpu/a_blood.py desde `planeta.inc` y `cielo.inc`. No editar: se cambia allá y se corre `generar.sh blood`.
/// Los mundos, sus anillos y el cielo lejano, con las mismas cuentas que hace la tarjeta.
namespace pantalla

@derive(Copy)
struct Par { x: f64, y: f64 }
priv fn Par.len(p: Par) -> f64 { std.f64.sqrt(p.x * p.x + p.y * p.y) }
@derive(Copy)
struct Cuatro { x: f64, y: f64, z: f64, w: f64 }
fn Cuatro.mul(a: Cuatro, k: f64) -> Cuatro { Cuatro { x: a.x * k, y: a.y * k, z: a.z * k, w: a.w * k } }
priv fn exp3(p: motor.V3) -> motor.V3 { motor.v3(std.f64.exp(p.x), std.f64.exp(p.y), std.f64.exp(p.z)) }
priv fn abajo(p: motor.V3) -> motor.V3 { motor.v3(std.f64.floor(p.x), std.f64.floor(p.y), std.f64.floor(p.z)) }
priv fn mixto3(a: motor.V3, b: motor.V3, t: motor.V3) -> motor.V3 { a.add(por_canal(b.sub(a), t)) }
"""
if __name__ == "__main__":
    textos = [re.search(r"= TEXTO\(\n(.*)\n\);", open(r, encoding="utf8").read(), re.S)[1] for r in sys.argv[2:]]
    out = []
    for t in textos: out += traduce(t)
    open(sys.argv[1], "w", encoding="utf8", newline="\n").write(CABEZA + "\n" + "\n".join(out).rstrip() + "\n")
