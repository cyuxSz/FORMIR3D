"""Traduce los programas de la tarjeta (WGSL dentro de TEXTO) a HLSL, para que Linux y Windows hagan las mismas cuentas.
Solo entiende la parte del lenguaje que usan esos programas; lo demás falla al compilar con dxc. Uso: a_hlsl.py salida.hlsl archivo.inc[:NOMBRE] ..."""
import re, sys

AYUDAS = """
template<typename T> T val(T x) { return x; }
float2 vec2f_(float a, float b) { return float2(a, b); } float2 vec2f_(float a) { return float2(a, a); } float2 vec2f_(uint2 a) { return float2(a); }
float3 vec3f_(float a) { return float3(a, a, a); } float3 vec3f_(float a, float b, float c) { return float3(a, b, c); } float3 vec3f_(float2 a, float b) { return float3(a, b); }
float4 vec4f_(float a) { return float4(a, a, a, a); }
uint2 vec2u_(uint a) { return uint2(a, a); } uint2 vec2u_(uint a, uint b) { return uint2(a, b); }
uint4 vec4u_(uint2 a, uint2 b) { return uint4(a, b); }
float elige(float f, float t, bool c) { return c ? t : f; } uint elige(uint f, uint t, bool c) { return c ? t : f; }
float3 elige(float3 f, float3 t, bool c) { return c ? t : f; } uint2 elige(uint2 f, uint2 t, bool c) { return c ? t : f; }
float3 elige(float3 f, float3 t, bool3 c) { return float3(c.x ? t.x : f.x, c.y ? t.y : f.y, c.z ? t.z : f.z); }
cbuffer Cuantos : register(b7) { uint cuantos_hay; }
"""
FIRMA = '"SRV(t0), SRV(t1), SRV(t2), SRV(t3), SRV(t4), SRV(t5), SRV(t6), UAV(u2), UAV(u6), UAV(u7), CBV(b8), RootConstants(num32BitConstants=1, b7), DescriptorTable(SRV(t3, space=1)), StaticSampler(s4, filter=FILTER_MIN_MAG_LINEAR_MIP_POINT)"'
TIPOS = {"f32": "float", "u32": "uint", "bool": "bool", "vec2f": "float2", "vec3f": "float3", "vec4f": "float4", "vec2u": "uint2", "vec3u": "uint3", "vec4u": "uint4"}
tipo = lambda t: TIPOS.get(t.strip(), t.strip())

def texto(ruta):
    ruta, _, nombre = ruta.partition(":")
    s = open(ruta, encoding="utf8").read()
    return "\n".join(m[2] for m in re.finditer(r"const (\w+) = TEXTO\(\n(.*?)\n\);", s, re.S) if not nombre or m[1] == nombre)

def campos(s): return [c.split(":") for c in re.split(r",", s) if c.strip()]

def traduce(s):
    s = re.sub(r"//[^\n]*", "", s)
    estructuras = re.findall(r"struct (\w+) \{", s)
    for n in estructuras: s = re.sub(rf"(?<!struct )(?<!\w)\b{n}\(", f"hace_{n}(", s)
    s = re.sub(r"\b(vec[234][fu])\(", r"\1_(", s)
    s = re.sub(r"(?<![\w.])(\d+\.\d+(?:e-?\d+)?)", r"\1f", s)
    s = s.replace("(o >= lo) & (o <= hi)", "and(o >= lo, o <= hi)").replace("bitcast<u32>(", "asuint(")
    s = re.sub(r"\bselect\(", "elige(", s); s = re.sub(r"\bmix\(", "lerp(", s); s = s.replace("reverseBits(", "reversebits(")
    s = re.sub(r"arrayLength\(&\w+\)", "cuantos_hay", s)
    s = re.sub(r"textureSampleLevel\((\w+), (\w+), ", r"\1.SampleLevel(\2, ", s)
    s = re.sub(r"\bf32\(", "float(", s); s = re.sub(r"\bu32\(", "uint(", s)
    def estructura(m):
        c = [(a.strip(), tipo(t)) for a, t in campos(m[2])]
        return f"struct {m[1]} {{ " + " ".join(f"{t} {a};" for a, t in c) + f" }};\n{m[1]} hace_{m[1]}(" + ", ".join(f"{t} {a}_" for a, t in c) + f") {{ {m[1]} r_; " + " ".join(f"r_.{a} = {a}_;" for a, t in c) + " return r_; }"
    s = re.sub(r"struct (\w+) \{([^}]*)\}", estructura, s)
    s = re.sub(r"@group\(0\) @binding\((\d)\) var<storage, read> (\w+): array<(\w+)>;", lambda m: f"StructuredBuffer<{tipo(m[3])}> {m[2]} : register(t{m[1]});", s)
    s = re.sub(r"@group\(0\) @binding\((\d)\) var<storage, read_write> (\w+): array<(\w+)>;", lambda m: f"RWStructuredBuffer<{tipo(m[3])}> {m[2]} : register(u{m[1]});", s)
    s = re.sub(r"@group\(0\) @binding\((\d)\) var<uniform> (\w+): (\w+);", r"ConstantBuffer<\3> \2 : register(b\1);", s)
    s = re.sub(r"@group\(0\) @binding\((\d)\) var (\w+): texture_2d<f32>;", r"Texture2D<float4> \2 : register(t\1, space1);", s)
    s = re.sub(r"@group\(0\) @binding\((\d)\) var (\w+): sampler;", r"SamplerState \2 : register(s\1);", s)
    s = re.sub(r"var<private> (\w+): array<(\w+), (\w+)>;", lambda m: f"static {tipo(m[2])} {m[1]}[{m[3]}];", s)
    s = re.sub(r"var (\w+): array<(\w+), (\w+)>;", lambda m: f"{tipo(m[2])} {m[1]}[{m[3]}] = ({tipo(m[2])}[{m[3]}])0;", s)
    s = re.sub(r"\bconst (\w+): (\w+) =", lambda m: f"static const {tipo(m[2])} {m[1]} =", s)
    def entrada(m):
        lados = [x.strip() for x in m[1].split(",")] + ["1", "1"]
        return f"[RootSignature({FIRMA})]\n[numthreads({', '.join(lados[:3])})]\nvoid {m[2]}(uint3 {m[3]} : SV_DispatchThreadID) {{"
    s = re.sub(r"@compute @workgroup_size\(([\d, ]+)\)\s*fn (\w+)\(@builtin\(global_invocation_id\) (\w+): vec3u\) \{", entrada, s)
    s = re.sub(r"\bfn (\w+)\(([^)]*)\)(?: -> (\w+))? \{", lambda m: f"{tipo(m[3] or 'void')} {m[1]}(" + ", ".join(f"{tipo(t)} {a.strip()}" for a, t in campos(m[2])) + ") {", s)
    s = re.sub(r"for \(var (\w+) =", r"for (uint \1 =", s)
    s = re.sub(r"\bvar (\w+): (\w+)", lambda m: f"{tipo(m[2])} {m[1]}", s)
    s = re.sub(r"\b(let|var) (\w+) = ([^;]*);", lambda m: f"{'const ' if m[1] == 'let' else ''}__decltype(val({m[3]})) {m[2]} = {m[3]};", s)
    # En WGSL un caso nunca sigue en el siguiente.
    s = re.sub(r"case ([\du]+), ([\du]+): \{", r"case \1: case \2: {", s)
    dentro, out = False, []
    for l in s.split("\n"):
        if l.startswith("  switch"): dentro = True
        elif l == "  }": dentro = False
        out.append(l + (" break;" if dentro and l == "    }" else ""))
    return "\n".join(out)

def por_pieza(rayos, materia, camino):
    """Solo para DXR. Mantiene las mismas cuentas de toca, chocar y camino."""
    def cambia(s, viejo, nuevo):
        if s.count(viejo) != 1:
            raise ValueError(f"Revisar la variante por pieza: {viejo}")
        return s.replace(viejo, nuevo)

    tipos = rayos[:rayos.index("@group")]
    constantes = rayos[rayos.index("const LEJOS"):rayos.index("var<private>")]
    toca = rayos[rayos.index("fn toca"):rayos.index("fn elegir")]
    toca = cambia(toca, "k: u32", "g: Triangulo")
    toca = cambia(toca, "let g = triangulos[k];", "")
    camino = cambia(camino, "centro: vec3f, n4: u32", "centro: vec3f, n4: u32, origen: vec3f, n5: u32")
    camino = cambia(camino, "normales: array<vec4f>", "datos: array<u32>")
    camino = cambia(camino, "fn chocar(k: u32", "fn chocar(pieza: u32, k: u32")
    camino = cambia(camino, "chocar(golpe.k,", "chocar(golpe.id, golpe.k,")
    camino = cambia(camino, "let f = triangulos[k];", "let f = cara_mundo(pieza, k);")
    for i, sufijo in enumerate(["", " + 1u", " + 2u"]):
        camino = cambia(camino, f"normales[f.id * 3u{sufijo}].xyz", f"normal_mundo(pieza, k, {i}u)")
    camino = cambia(camino, "fn exponer(", "fn exponer_grupos(")
    camino = cambia(camino, "const PI:", "#consulta_grupos\nconst PI:")
    consulta = open("consulta.hlsl", encoding="utf8").read()
    consulta = "#define GRUPOS\n" + consulta
    fuente = "\n".join([tipos, constantes, toca, materia, camino])
    acceso = open("grupos.hlsl", encoding="utf8").read()
    return traduce(fuente).replace("#consulta_grupos", acceso + consulta)

if __name__ == "__main__":
    programa = "// Generado por a_hlsl.py. No editar." + AYUDAS
    if sys.argv[2] == "--grupos":
        programa += por_pieza(*(texto(r) for r in sys.argv[3:]))
    elif sys.argv[2] in ("--rayquery", "--contrastar"):
        fuentes = [texto(r) for r in sys.argv[3:]]
        fuentes.insert(1, "#include_consulta")
        consulta = open("consulta.hlsl", encoding="utf8").read()
        if sys.argv[2] == "--contrastar":
            programa += f"#define FIRMA {FIRMA}\n#define COMPARAR\n"
        programa += traduce("\n".join(fuentes)).replace("#include_consulta", consulta)
    else:
        programa += traduce("\n".join(texto(r) for r in sys.argv[2:]))
    open(sys.argv[1], "w", encoding="utf8", newline="\n").write(programa + "\n")
