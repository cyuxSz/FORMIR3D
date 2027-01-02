"""Traduce los programas de la tarjeta (WGSL dentro de TEXTO) a HLSL, para que Linux y Windows hagan las mismas cuentas.
Solo entiende la parte del lenguaje que usan esos programas; lo demás falla al compilar con dxc. Uso: a_hlsl.py salida.hlsl archivo.inc[:NOMBRE] ..."""
import re, sys

AYUDAS = """
template<typename T> T val(T x) { return x; }
float2 vec2f_(float a, float b) { return float2(a, b); } float2 vec2f_(float a) { return float2(a, a); } float2 vec2f_(uint2 a) { return float2(a); }
float3 vec3f_(float a) { return float3(a, a, a); } float3 vec3f_(float a, float b, float c) { return float3(a, b, c); } float3 vec3f_(float2 a, float b) { return float3(a, b); }
float4 vec4f_(float a) { return float4(a, a, a, a); } float4 vec4f_(float a, float b, float c, float d) { return float4(a, b, c, d); } float4 vec4f_(float3 a, float d) { return float4(a, d); } float4 vec4f_(float a, float3 b) { return float4(a, b); }
uint2 vec2u_(uint a) { return uint2(a, a); } uint2 vec2u_(uint a, uint b) { return uint2(a, b); }
uint4 vec4u_(uint2 a, uint2 b) { return uint4(a, b); }
float elige(float f, float t, bool c) { return c ? t : f; } uint elige(uint f, uint t, bool c) { return c ? t : f; }
float3 elige(float3 f, float3 t, bool c) { return c ? t : f; } uint2 elige(uint2 f, uint2 t, bool c) { return c ? t : f; }
float3 elige(float3 f, float3 t, bool3 c) { return float3(c.x ? t.x : f.x, c.y ? t.y : f.y, c.z ? t.z : f.z); }
#ifdef __spirv__
struct Cuantos_ { uint cuantos_hay; };
[[vk::push_constant]] Cuantos_ cuantos_pc_;
#define cuantos_hay cuantos_pc_.cuantos_hay
#else
cbuffer Cuantos : register(b7) { uint cuantos_hay; }
#endif
"""
FIRMA = '"SRV(t0), SRV(t1), SRV(t2), SRV(t3), SRV(t4), SRV(t5), SRV(t6), UAV(u2), UAV(u6), UAV(u7), CBV(b8), RootConstants(num32BitConstants=1, b7), DescriptorTable(SRV(t3, space=1)), SRV(t9), StaticSampler(s4, filter=FILTER_MIN_MAG_LINEAR_MIP_POINT)"'
TIPOS = {"f32": "float", "u32": "uint", "bool": "bool", "vec2f": "float2", "vec3f": "float3", "vec4f": "float4", "vec2u": "uint2", "vec3u": "uint3", "vec4u": "uint4"}
tipo = lambda t: TIPOS.get(t.strip(), t.strip())

def camino(s, variante, parejas=True):
    # Las mismas secciones que selecciona el preprocesador de tarjeta.c.
    rapida = variante == 10
    humo = variante == 11
    imagen = variante == 12
    if imagen: rapida = True
    if rapida or humo: variante = 0
    contar = variante >= 8
    if contar: variante = (variante - 8) * 4
    pila = [True]
    salida = []
    for l in s.splitlines():
        if l == "#ifdef BREVE": pila.append(bool(variante & 4))
        elif l == "#ifndef SIN_PAREJAS": pila.append(parejas)
        elif l == "#ifdef CONTAR": pila.append(contar)
        elif l == "#ifdef RAPIDA": pila.append(rapida)
        elif l == "#ifdef HUMO": pila.append(humo)
        elif l == "#ifndef HUMO": pila.append(not humo)
        elif l == "#ifdef IMAGEN": pila.append(imagen)
        elif l.startswith('#include "'):
            # Un trozo aparte de `camino.inc`: solo trae bloques TEXTO.
            if all(pila): salida += [x for x in open(l.split('"')[1], encoding="utf8").read().splitlines() if x not in ("TEXTO(", ")")]
        elif l.startswith("#if ESCENA < "): pila.append(variante % 4 < int(l.split()[-1]))
        elif l == "#else": pila[-1] = not pila[-1]
        elif l == "#endif": pila.pop()
        elif l.startswith("#"): raise ValueError(l)
        elif all(pila) and l not in ("TEXTO(", ")"): salida.append(l)
    assert pila == [True]
    return "\n".join(salida)

def texto(ruta):
    ruta, _, nombre = ruta.partition(":")
    s = open(ruta, encoding="utf8").read()
    if ruta == "camino.inc": return camino(s, int(nombre or 0), "--sin-parejas" not in sys.argv)
    return "\n".join(m[2] for m in re.finditer(r"const (\w+) = TEXTO\(\n(.*?)\n\);", s, re.S) if not nombre or m[1] == nombre)

def campos(s): return [c.split(":") for c in re.split(r",", s) if c.strip()]

def elegir_modo(s):
    # Ver `modo.inc`. Cada marca decide hasta la siguiente.
    completo, dibujo = "const COMPLETO" in s, "const DIBUJO" in s
    incluir = {"si": completo, "no": not completo, "dib": dibujo or completo, "medio": dibujo, "base": not (dibujo or completo), "fin": True}
    trozos = re.split(r"@(si|no|dib|medio|base|fin)\b", s)
    return trozos[0] + "".join(t for marca, t in zip(trozos[1::2], trozos[2::2]) if incluir[marca])

def traduce(s):
    s = elegir_modo(re.sub(r"//[^\n]*", "", s))
    parte = 1 if "const AMPLIO" in s else 2
    s = re.sub(r"@amplio\b(.*?)(?:@normal\b(.*?))?@finA\b", lambda m: m[parte] or "", s, flags=re.S)
    estructuras = re.findall(r"struct (\w+) \{", s)
    for n in estructuras: s = re.sub(rf"(?<!struct )(?<!\w)\b{n}\(", f"hace_{n}(", s)
    s = re.sub(r"\b(vec[234][fu])\(", r"\1_(", s)
    s = re.sub(r"(?<![\w.])(\d+\.\d+(?:e-?\d+)?)", r"\1f", s)
    s = s.replace("(o >= lo) & (o <= hi)", "and(o >= lo, o <= hi)").replace("bitcast<u32>(", "asuint(").replace("bitcast<f32>(", "asfloat(").replace("bitcast<vec4f>(", "asfloat(")
    s = re.sub(r"\bselect\(", "elige(", s); s = re.sub(r"\bmix\(", "lerp(", s); s = s.replace("reverseBits(", "reversebits(")
    s = re.sub(r"arrayLength\(&\w+\)", "cuantos_hay", s)
    s = re.sub(r"textureSampleLevel\((\w+), (\w+), ", r"\1.SampleLevel(\2, ", s)
    s = re.sub(r"\bf32\(", "float(", s); s = re.sub(r"\bu32\(", "uint(", s); s = re.sub(r"\bi32\(", "int(", s)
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
    s = re.sub(r"var<private> (\w+): (\w+);", lambda m: f"static {tipo(m[2])} {m[1]};", s)
    def arreglo_local(m):
        ind, nombre, t, n = m[1], m[2], tipo(m[3]), m[4]
        if n.isdigit():
            ceros = ", ".join([f"{t}(0)"] * int(n))
            return f"#ifdef __spirv__\n{ind}{t} {nombre}[{n}] = {{{ceros}}};\n#else\n{ind}{t} {nombre}[{n}] = ({t}[{n}])0;\n#endif"
        return f"{ind}{t} {nombre}[{n}] = ({t}[{n}])0;"
    s = re.sub(r"^([ \t]*)var (\w+): array<(\w+), (\w+)>;", arreglo_local, s, flags=re.M)
    s = re.sub(r"\bconst (\w+): (\w+) =", lambda m: f"static const {tipo(m[2])} {m[1]} =", s)
    def entrada(m):
        lados = [x.strip() for x in m[1].split(",")] + ["1", "1"]
        return f"#ifndef __spirv__\n[RootSignature({FIRMA})]\n#endif\n[numthreads({', '.join(lados[:3])})]\nvoid {m[2]}(uint3 {m[3]} : SV_DispatchThreadID) {{"
    s = re.sub(r"@compute @workgroup_size\(([\d, ]+)\)\s*fn (\w+)\(@builtin\(global_invocation_id\) (\w+): vec3u\) \{", entrada, s)
    s = re.sub(r"\bfn (\w+)\(([^)]*)\)(?: -> (\w+))? \{", lambda m: f"{tipo(m[3] or 'void')} {m[1]}(" + ", ".join(f"{tipo(t)} {a.strip()}" for a, t in campos(m[2])) + ") {", s)
    # Lo que se cuenta con `vuelta` no se copia una vez por vuelta: con cuerpos grandes el programa crecería sin fin.
    s = s.replace("for (var i = 0u; i < VIDRIOS;", "[loop] for (uint i = 0u; i < VIDRIOS;")
    s = s.replace("for (var vuelta =", "[loop] for (uint vuelta =")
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

def raygen(s):
    # DispatchRays toma las dimensiones exactas, incluida la última franja.
    entrada = f"#ifndef __spirv__\n[RootSignature({FIRMA})]\n#endif\n[numthreads(8, 8, 1)]\nvoid exponer(uint3 id : SV_DispatchThreadID) {{"
    punto = "const __decltype(val(golpe.id != NADA)) hay = golpe.id != NADA;"
    assert s.count(entrada) == s.count(punto) == 1
    s = s.replace(entrada, '[shader("raygeneration")]\nvoid ordenar() {\n  uint3 id = DispatchRaysIndex();')
    return s.replace(punto, punto + """
    if (b != 0u) {
      uint material = 0u;
      if (hay) material = triangulos[golpe.k].x;
      uint octante = uint(d.x < 0) | (uint(d.y < 0) << 1) | (uint(d.z < 0) << 2);
      uint finaliza = uint(!hay || b == (aj.rebotes & 31u));
      dx::MaybeReorderThread((finaliza << 11) | ((material & 255u) << 3) | octante, 12u);
    }""")

def para_dxil(programa):
    # Quitar también las líneas de las directivas para conservar la numeración.
    def elegir(m):
        si, _, no = m[2].partition("#else\n")
        return si if m[1] == "ifndef" else no
    return re.sub(r"^#(ifdef|ifndef) __spirv__\n(.*?)^#endif\n", elegir, programa, flags=re.M | re.S)

if __name__ == "__main__":
    spirv = "--spirv" in sys.argv
    if spirv: sys.argv.remove("--spirv")
    if sys.argv[1] == "--sin-parejas":
        sys.argv.append(sys.argv.pop(1))
    archivos = [arg for arg in sys.argv[2:] if arg != "--sin-parejas"]
    programa = "// Generado por a_hlsl.py. No editar." + AYUDAS
    if sys.argv[2] in ("--rayquery", "--contrastar", "--ser"):
        fuentes = [texto(r) for r in archivos[1:]]
        fuentes.insert(1, "#include_consulta")
        consulta = open("consulta.hlsl", encoding="utf8").read()
        if sys.argv[2] == "--contrastar":
            programa += f"#define FIRMA {FIRMA}\n#define COMPARAR\n"
        cuerpo = traduce("\n".join(fuentes)).replace("#include_consulta", consulta)
        programa += raygen(cuerpo) if sys.argv[2] == "--ser" else cuerpo
    else:
        programa += traduce("\n".join(texto(r) for r in archivos))
    if sys.argv[2] == "--rayquery":
        # En SPIR-V `mundo` ocupa el enlace 0; `ramas` queda sin uso pero DXC comprueba choques antes de podar.
        programa, veces_ramas = re.subn(
            r"StructuredBuffer<Rama> ramas : register\(t0\);",
            "#ifdef __spirv__\n[[vk::binding(15, 0)]] StructuredBuffer<Rama> ramas;\n#else\nStructuredBuffer<Rama> ramas : register(t0);\n#endif",
            programa,
            count=1,
        )
        assert veces_ramas == 1, "ramas debe estar una vez en register(t0)"
        # Las tarjetas con unidad de rayos multiplican 64 bits de una vez. Da los mismos números y las vetas cuestan casi la mitad.
        directo = "uint2 por64(uint2 a, uint2 b) { uint64_t p = (uint64_t(a.x) | (uint64_t(a.y) << 32)) * (uint64_t(b.x) | (uint64_t(b.y) << 32)); return uint2(uint(p), uint(p >> 32)); }"
        programa, veces = re.subn(r"uint2 por64\([^\n]*", lambda m: directo, programa)
        assert veces == 1, "por64 debe estar una vez y en una sola línea"
    if not spirv: programa = para_dxil(programa)
    open(sys.argv[1], "w", encoding="utf8", newline="\n").write(programa + "\n")
