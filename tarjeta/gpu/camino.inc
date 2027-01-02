// El camino de la luz completo en la tarjeta: rayo, material, lámpara, sombra y rebote, sin volver a la RAM entre pasos.
// Las mismas cuentas y los mismos números al azar que `Plato.exponer` y `Plato.camino` en `pantalla/trazador.blood`.
TEXTO(
struct Pintada { m: Hecha, color: vec3f, metal: f32, luz: vec3f, aspereza: f32 }
struct Marco { x: vec3f, n0: u32, y: vec3f, n1: u32, z: vec3f, n2: u32, o: vec3f, n3: u32, centro: vec3f, n4: u32 }
// Un panel lleva la mitad de su ancho y de su alto, y cuánto gira desde `ejes(hacia)`. En 0 es una bola o un sol.
struct Lampara { lugar: vec3f, radio: f32, hacia: vec3f, dentro: f32, tono: vec3f, fuera: f32, sol: u32, ancho: f32, alto: f32, vuelta: f32 }
struct Claro { hacia: vec3f, lejos: f32, tono: vec3f, cerca: f32 }
struct Ajustes {
  desde: vec3f, alza: f32, frente: vec3f, aspecto: f32, derecha: vec3f, boca: f32, arriba: vec3f, foco: f32,
  ancho: u32, alto: u32, van: u32, cuantas: u32, fila: u32, filas: u32, luces: u32, claros: u32,
  semilla: vec2u, rebotes: u32, sin_mezcla: u32, punto: f32, tope: f32, densidad: f32, @si estrellas: f32, @no n0: f32, @fin
  @si horizonte: vec3f, nebulosa: f32, cielo: vec3f, aires: u32, suelo: vec3f, primer_aire: u32, niebla: vec3f, nitido: u32
  @no horizonte: vec3f, nebulosa: f32, cielo: vec3f, n2: f32, suelo: vec3f, n3: f32, niebla: vec3f, nitido: u32 @fin
}
@group(0) @binding(2) var<storage, read> normales: array<u32>;
fn normal_de(k: u32) -> vec3f { return vec3f(bitcast<f32>(normales[k]), bitcast<f32>(normales[k + 1u]), bitcast<f32>(normales[k + 2u])); }
@group(0) @binding(3) var<storage, read> pintadas: array<Pintada>;
@group(0) @binding(4) var<storage, read> marcos: array<Marco>;
@group(0) @binding(5) var<storage, read> lamparas: array<Lampara>;
@amplio
@group(0) @binding(6) var<storage, read> banco_luz: array<vec4u>;
@normal@group(0) @binding(6) var<storage, read> claros: array<Claro>;@finA
@group(0) @binding(7) var<storage, read_write> suma: array<f32>;
@group(0) @binding(8) var<uniform> aj: Ajustes;
@si
const VIDRIO: u32 = 20u; const VIDRIOS: u32 = 16u;
@fin
const PI: f32 = 3.141592653589793;
struct Ejes { a: vec3f, b: vec3f }
fn ejes(n: vec3f) -> Ejes { let a = normalize(cross(select(vec3f(1.0, 0.0, 0.0), vec3f(0.0, 1.0, 0.0), abs(n.x) > 0.7), n)); return Ejes(a, cross(n, a)); }
fn disco(p: vec2f) -> vec2f { let g = 2.0 * PI * p.y; return sqrt(p.x) * vec2f(cos(g), sin(g)); }
fn brillo(c: vec3f) -> f32 { return dot(c, vec3f(0.2126, 0.7152, 0.0722)); }
fn margen(p: vec3f) -> f32 { return 0.0004 + 0.000002 * (abs(p.x) + abs(p.y) + abs(p.z)); }
fn smith(c: f32, alfa2: f32) -> f32 { return 2.0 * c / (c + sqrt(alfa2 + (1.0 - alfa2) * c * c)); }

struct Llega { mira: vec3f, largo: f32, tono: vec3f }
// El panel visto desde un punto, como `Visto` en `trazo/lampara.blood`.
struct Panel { a: vec3f, x0: f32, b: vec3f, x1: f32, y0: f32, y1: f32, z: f32, n0: f32 }
fn panel_visto(b: Lampara, p: vec3f) -> Panel {
  let e = ejes(b.hacia); let c = cos(b.vuelta); let s = sin(b.vuelta);
  let u = e.a * c + e.b * s; let v = e.b * c - e.a * s; let va = b.lugar - p; let x = dot(va, u); let y = dot(va, v);
  return Panel(u, x - b.ancho, v, x + b.ancho, y - b.alto, y + b.alto, -dot(va, b.hacia), 0.0);
}
fn tapa_panel(a: vec3f, b: vec3f, c: vec3f, caja: f32) -> f32 {
  let x = length(a); let y = length(b); let z = length(c);
  return 2.0 * atan2(caja / x / y / z, 1.0 + dot(a, b) / x / y + dot(a, c) / x / z + dot(b, c) / y / z);
}
fn cielo_panel(v: Panel) -> f32 {
  if (v.z <= 0.0) { return 0.0; }
  let p = vec3f(v.x0, v.y0, v.z); let r = vec3f(v.x1, v.y1, v.z); let caja = v.z * (v.x1 - v.x0) * (v.y1 - v.y0);
  return tapa_panel(p, vec3f(v.x1, v.y0, v.z), r, caja) + tapa_panel(p, r, vec3f(v.x0, v.y1, v.z), caja);
}
fn esquina_panel(a: f32, b: f32, z: f32) -> f32 {
  let u = a * a + z * z; let v = b * b + z * z;
  return atan2(sqrt(z * z / u + a * a / u * (z * z / v)), -(a / sqrt(u)) * (b / sqrt(v)));
}
// Adaptado de Ureña, Fajardo y King (2013), An Area-Preserving Parametrization for Spherical Rectangles.
fn elegir_panel(v: Panel, cielo: f32, azar: vec2f) -> vec3f {
  if (cielo < 0.05) {
    let x = v.x0 + (v.x1 - v.x0) * azar.x; let y = v.y0 + (v.y1 - v.y0) * azar.y; let t2 = x * x + y * y + v.z * v.z;
    return vec3f(x, y, v.z / sqrt(t2) * ((v.x1 - v.x0) * (v.y1 - v.y0) / t2) / cielo);
  }
  let b0 = -v.y0 / sqrt(v.z * v.z + v.y0 * v.y0); let b1 = v.y1 / sqrt(v.z * v.z + v.y1 * v.y1);
  let au = azar.x * cielo + 2.0 * PI - esquina_panel(v.y1, -v.x0, v.z) - esquina_panel(-v.x0, -v.y0, v.z);
  let s = sin(au); let fu = (cos(au) * b0 - b1) / select(s, 0.0000001, abs(s) < 0.0000001);
  let cu = clamp(select(-1.0, 1.0, fu > 0.0) / sqrt(fu * fu + b0 * b0), -1.0, 1.0);
  let x = clamp(cu * v.z / max(sqrt(max(0.0, 1.0 - cu * cu)), 0.0000001), v.x0, v.x1);
  let d = sqrt(x * x + v.z * v.z); let h0 = v.y0 / sqrt(d * d + v.y0 * v.y0); let h1 = v.y1 / sqrt(d * d + v.y1 * v.y1);
  let h = h0 + azar.y * (h1 - h0); var y = select(v.y1, v.y0, h < 0.0);
  if (h * h < 0.999999) { y = clamp(h * d / sqrt(1.0 - h * h), v.y0, v.y1); }
  return vec3f(x, y, 1.0);
}
fn ancho_luz(b: Lampara, p: vec3f, lejos: f32) -> f32 {
  if (b.radio <= 0.0) { return 0.0; }
  if (b.ancho > 0.0) { return cielo_panel(panel_visto(b, p)) / (2.0 * PI); }
  if (b.sol == 0u && lejos < b.radio) { return 2.0; }
  let r2 = b.radio * b.radio;
  var sen2 = r2 / (1.0 + r2);
  if (b.sol == 0u) { sen2 = r2 / (lejos * lejos); }
  return sen2 / (1.0 + sqrt(max(0.0, 1.0 - sen2)));
}
fn manda_luz(b: Lampara, mira: vec3f, lejos: f32, ancho: f32) -> vec3f {
  if (b.sol != 0u) { return b.tono * (2.0 / (2.0 - ancho)); }
  let cerca = max(max(lejos, b.radio), 1.0);
  var cae = 10000.0 / (cerca * cerca);
  if (b.ancho > 0.0) { cae = 10000.0 * 2.0 * PI * ancho / (4.0 * b.ancho * b.alto); } else if (ancho == 2.0) { cae *= 4.0; } else { cae *= 2.0 / (2.0 - ancho); }
  if (b.dentro > -1.5) {
    let eje = -dot(mira, b.hacia);
    if (b.dentro > b.fuera) { cae *= escalar(b.fuera, b.dentro, eje); } else if (eje < b.fuera) { cae = 0.0; }
  }
  return b.tono * cae;
}
fn tramo(b: Lampara, lejos: f32, k: f32, resto: f32) -> f32 {
  let a = (lejos - b.radio) * (lejos + b.radio);
  if (lejos < b.radio) {
    let h = sqrt(k * k - a);
    if (k >= 0.0) { return k + h; }
    return a / (k - h);
  }
  if (lejos == b.radio) { return 0.0; }
  return a / (k + sqrt(max(0.0, resto)));
}
fn desde_luz(b: Lampara, p: vec3f, azar: vec2f) -> Llega {
  var lejos = 1.0e30;
  var eje = b.hacia;
  if (b.sol == 0u) {
    let va = b.lugar - p;
    lejos = length(va);
    if (lejos > 0.0) { eje = va / lejos; } else { eje = vec3f(0.0, 0.0, 1.0); }
  }
  if (b.radio <= 0.0) {
    if (lejos == 0.0) { return Llega(eje, 0.0, vec3f(0.0)); }
    return Llega(eje, lejos, manda_luz(b, eje, lejos, 0.0));
  }
  let ancho = ancho_luz(b, p, lejos);
  if (b.ancho > 0.0) {
    if (ancho <= 0.0) { return Llega(eje, lejos, vec3f(0.0)); }
    let f = panel_visto(b, p); let x = elegir_panel(f, ancho * 2.0 * PI, vec2f(select(azar.x - 0.5, azar.x + 0.5, azar.x < 0.5), select(azar.y - 0.5, azar.y + 0.5, azar.y < 0.5)));
    let va = f.a * x.x + f.b * x.y - b.hacia * f.z; let t = length(va);
    return Llega(va / t, t, manda_luz(b, va / t, lejos, ancho) * x.z);
  }
  let t = azar.x * ancho;
  let q = disco(vec2f(t * (2.0 - t), azar.y));
  let e = ejes(eje);
  let mira = normalize(eje * (1.0 - t) + e.a * q.x + e.b * q.y);
  var hasta = lejos;
  if (b.sol == 0u) {
    let resto = b.radio * b.radio - lejos * lejos * t * (2.0 - t);
    hasta = tramo(b, lejos, lejos * (1.0 - t), resto);
  }
  return Llega(mira, hasta, manda_luz(b, mira, lejos, ancho));
}
// Menos que 0 si el rayo no la cruza.
fn cruza(b: Lampara, p: vec3f, d: vec3f) -> f32 {
  if (b.radio <= 0.0) { return -1.0; }
  if (b.sol != 0u) {
    let k = dot(d, b.hacia); if (k <= 0.0) { return -1.0; }
    let q = d / k - b.hacia; return select(-1.0, 1.0e30, dot(q, q) <= b.radio * b.radio);
  }
  let va = b.lugar - p;
  if (b.ancho > 0.0) {
    let frente = dot(d, b.hacia); let plano = dot(va, b.hacia); if (frente >= 0.0 || plano >= 0.0) { return -1.0; }
    let f = panel_visto(b, p); let t = plano / frente; let x = dot(d, f.a) * t; let y = dot(d, f.b) * t;
    return select(-1.0, t, x >= f.x0 && x <= f.x1 && y >= f.y0 && y <= f.y1);
  }
  let k = dot(d, va);
  let q = cross(va, d); let resto = b.radio * b.radio - dot(q, q);
  let lejos = length(va);
  if (lejos >= b.radio && (k <= 0.0 || resto < 0.0)) { return -1.0; }
  return tramo(b, lejos, k, resto);
}
fn densidad_luz(b: Lampara, p: vec3f) -> f32 {
  let ancho = ancho_luz(b, p, length(b.lugar - p));
  if (ancho > 0.0) { return 1.0 / (2.0 * PI * ancho); }
  return 0.0;
}
// Los interruptores del muestreo viajan en `sin_mezcla` desde el bit 8. Ver MUESTREO.md.
fn pide_muestreo(bit: u32) -> bool { return ((aj.sin_mezcla >> 8u) & bit) != 0u; }
fn peso_lampara(l: Lampara, p: vec3f, seguido: f32, mate: bool, cruce: bool) -> f32 {
  let luz = densidad_luz(l, p);
  if (!(luz > 0.0)) { return 1.0; }
  let rebote = seguido / PI;
  let potencia = pide_muestreo(512u);
  if (potencia && rebote > luz) {
    let t = luz / rebote;
    return select(t * t, t, cruce) / (1.0 + t * t);
  }
  if (potencia || (mate && rebote < luz)) {
    let va = l.lugar - p;
    if (potencia || l.sol != 0u || l.radio * l.radio <= dot(va, va)) {
      let t = rebote / luz;
      return select(1.0, t, cruce) / (1.0 + t * t);
    }
  }
  return luz / (luz + rebote);
}

struct Superficie { n: vec3f, nv: f32, v: vec3f, alfa2: f32, difusa: vec3f, sale: f32, f0: vec3f, cota: f32, falta: f32 }
struct Manda { mate: vec3f, seguido: f32, reflejo: vec3f }
// Eto y Tokuyoshi (SIGGRAPH Asia 2023), ec. 5 y 8: factor k y razón (nv+t)/(k*nv+t).
fn factor_acotado(nv: f32, alfa2: f32) -> f32 {
  if (nv <= 0.0) { return 1.0; }
  let a2 = min(alfa2, 1.0);
  let s = 1.0 + sqrt(max(1.0 - nv * nv, 0.0));
  let s2 = s * s;
  return (1.0 - a2) * s2 / (s2 + a2 * nv * nv);
}
fn cota_acotada(nv: f32, alfa2: f32) -> f32 {
  let k = factor_acotado(nv, alfa2);
  let t = sqrt(alfa2 + (1.0 - alfa2) * nv * nv);
  return (nv + t) / (k * nv + t);
}
// Heitz (JCGT 2014), ec. 99: sombra y ocultación correlacionadas en altura para GGX.
fn smith_g2_correlada(nv: f32, nl: f32, alfa2: f32) -> f32 {
  let tv = sqrt(alfa2 + (1.0 - alfa2) * nv * nv);
  let tl = sqrt(alfa2 + (1.0 - alfa2) * nl * nl);
  return 2.0 * nv * nl / (nl * tv + nv * tl);
}
// Lo que pierde un reflejo de una sola vuelta entre las caras. Las cuentas están en `pantalla/muestreo.blood`.
fn perdida(alfa: f32, nv: f32, correlada: bool) -> f32 {
  let r = sqrt(alfa); let t = alfa / (alfa + nv);
  var suma = r * (-0.1944 + t * (6.7894 - 6.5225 * t) + r * (-0.8187 + t * (-22.6249 + 23.5703 * t) + r * (3.2316 + t * (28.2624 - 31.5291 * t) + r * (-1.1523 + t * (-13.2807 + 14.6717 * t)))));
  if (correlada) { suma = r * (-0.1676 + t * (6.6437 - 6.8978 * t) + r * (-1.1464 + t * (-20.5623 + 23.1447 * t) + r * (4.4379 + t * (22.4973 - 28.824 * t) + r * (-2.5548 + t * (-7.5941 + 11.0733 * t))))); }
  return clamp(suma, 0.0, 0.9);
}
fn falta_de(pierde: f32, cuida: f32) -> f32 { return max(1.0 / (cuida * (1.0 - pierde)) - 1.0, 0.0); }
// Lo que devuelve el reflejo ya no sale por el mate. Las cuentas están en `pantalla/muestreo.blood`.
fn fila_vuelta() -> u32 { return select(0u, 16u, pide_muestreo(4u)); }
fn devuelve(f0: vec3f, alfa: f32, m: f32) -> vec3f { let e = vuelta_ggx(alfa, m, fila_vuelta()); return clamp(f0 * e.x + vec3f(e.y), vec3f(0.0), vec3f(1.0)); }
fn emparejar(s: Superficie) -> vec3f {
  if (s.f0.x + s.f0.y + s.f0.z <= 0.0) { return s.difusa; }
  let alfa = sqrt(s.alfa2); let e = vuelta_media(alfa, fila_vuelta());
  var arriba = devuelve(s.f0, alfa, s.nv);
  if (s.falta > 0.0) { arriba = min(arriba + arriba * s.f0 * s.falta, vec3f(1.0)); }
  return s.difusa * (1.0 - arriba) / max(1.0 - (s.f0 * e.x + vec3f(e.y)), vec3f(0.01));
}
fn manda(s: Superficie, hacia: vec3f, parte: f32) -> Manda {
  let nl = dot(s.n, hacia);
  if (nl <= 0.0) { return Manda(vec3f(0.0), 0.0, vec3f(0.0)); }
  let h = normalize(s.v + hacia);
  let t = 1.0 - clamp(dot(s.v, h), 0.0, 1.0);
  let fresnel = s.f0 + (1.0 - s.f0) * (t * t * t * t * t);
  // Con el seno se pierden menos cifras que con 1 menos el coseno: importa en lo muy pulido.
  let c = cross(s.n, h); let sen2 = clamp(dot(c, c), 0.0, 1.0);
  let d = s.alfa2 + (1.0 - s.alfa2) * sen2;
  let ndf = s.alfa2 / (d * d);
  let visto = ndf * s.sale / (4.0 * s.nv);
  var pdf_reflejo = visto;
  if (pide_muestreo(1u)) { pdf_reflejo = visto * s.cota; }
  var reflejo = fresnel * (visto * smith(nl, s.alfa2));
  if (pide_muestreo(4u)) { reflejo = fresnel * (ndf * smith_g2_correlada(s.nv, nl, s.alfa2) / (4.0 * s.nv)); }
  if (s.falta > 0.0) { reflejo += reflejo * s.f0 * s.falta; }
  var pasa = 1.0 - fresnel;
  if (pide_muestreo(2048u) && s.f0.x + s.f0.y + s.f0.z > 0.0) { pasa = 1.0 - devuelve(s.f0, sqrt(s.alfa2), nl); }
  return Manda(s.difusa * pasa * nl, parte * pdf_reflejo + (1.0 - parte) * nl, reflejo);
}
fn cara_vista(v: vec3f, alfa: f32, p: vec2f) -> vec3f {
  let e = normalize(vec3f(v.xy * alfa, v.z));
  let z = (1.0 - p.x) * (1.0 + e.z) - e.z;
  let r = sqrt(max(1.0 - z * z, 0.0)); let g = 2.0 * PI * p.y;
  return normalize(vec3f((r * cos(g) + e.x) * alfa, (r * sin(g) + e.y) * alfa, max(z + e.z, 0.0)));
}
fn cara_vista_acotada(v: vec3f, alfa: f32, p: vec2f) -> vec3f {
  let e = normalize(vec3f(v.xy * alfa, v.z));
  let a = min(alfa, 1.0);
  let a2 = a * a;
  let s = 1.0 + length(v.xy);
  let s2 = s * s;
  let k = select(1.0, (1.0 - a2) * s2 / (s2 + a2 * v.z * v.z), v.z > 0.0);
  let b = k * e.z;
  let z = (1.0 - p.x) * (1.0 + b) - b;
  let r = sqrt(max(1.0 - z * z, 0.0)); let g = 2.0 * PI * p.y;
  return normalize(vec3f((r * cos(g) + e.x) * alfa, (r * sin(g) + e.y) * alfa, max(z + e.z, 0.0)));
}@amplio
const BUSCA_CIELO: u32 = 2300u;
fn palabra_banco(i: u32) -> u32 { return banco_luz[i >> 2u][i & 3u]; }
fn claro_de(inicio: u32, i: u32) -> Claro {
  let a = bitcast<vec4f>(banco_luz[inicio + 2u * i]);
  let b = bitcast<vec4f>(banco_luz[inicio + 2u * i + 1u]);
  return Claro(a.xyz, a.w, b.xyz, b.w);
}
struct Entorno { mapa: vec4u, datos: vec4u }
fn entorno_de() -> Entorno {
  let inicio = banco_luz[0].z;
  return Entorno(banco_luz[inicio], banco_luz[inicio + 1u]);
}
fn columna_hdr(d: vec3f, ancho: u32, giro: f32) -> u32 {
  var a = 0.0;
  if (d.x != 0.0 || d.y != 0.0) { a = atan2(d.y, d.x); }
  let u = 0.5 + a / (2.0 * PI) - giro;
  return u32((u - floor(u)) * f32(ancho)) % ancho;
}
fn fila_hdr(d: vec3f, alto: u32) -> u32 {
  return min(u32(acos(clamp(d.z, -1.0, 1.0)) / PI * f32(alto)), alto - 1u);
}
fn color_mapa(d: vec3f, m: Entorno) -> vec3f {
  let x = columna_hdr(d, m.mapa.x, bitcast<f32>(m.mapa.z));
  let y = fila_hdr(d, m.mapa.y);
  let p = palabra_banco(m.datos.y + y * m.mapa.x + x);
  let e = min(p >> 24u, 178u);
  if (e == 0u) { return vec3f(0.0); }
  // 2^(e-136). Con e bajo escalamos los canales antes de llegar al rango subnormal.
  let escala = bitcast<f32>((max(e, 10u) - 9u) << 23u) * bitcast<f32>(m.mapa.w);
  let ajuste = bitcast<f32>((127u + min(e, 10u) - 10u) << 23u);
  return vec3f(f32(p & 255u), f32((p >> 8u) & 255u), f32((p >> 16u) & 255u)) * ajuste * escala;
}
struct TramoCielo { cual: u32, resto: f32 }
fn intervalo_cielo(inicio: u32, vueltas: u32, u: u32) -> TramoCielo {
  var a = 0u;
  let n = 1u << vueltas;
  var b = n;
  for (var i = 0u; i < vueltas; i++) {
    let m = (a + b) >> 1u;
    if (u < palabra_banco(inicio + m)) { b = m; } else { a = m; }
  }
  let antes = palabra_banco(inicio + a);
  var largo = f32(0xffffffffu - antes) + 1.0;
  if (b < n) { largo = f32(palabra_banco(inicio + b) - antes); }
  return TramoCielo(a, clamp(f32(u - antes) / largo, 1.0e-10, 1.0 - 1.0e-10));
}
struct SorteoCielo { mira: vec3f, pdf: f32 }
// En f32, cual + resto puede redondear a cual + 1. 1 - 2^-14 cabe en todas las columnas.
fn resto_en_celda(cual: u32, resto: f32) -> f32 {
  if (f32(cual) + resto < f32(cual + 1u)) { return resto; }
  return 0.99993896484375;
}
fn rumbo_sorteo(y: u32, dy: f32, x: u32, dx: f32) -> vec3f {
  // Interpolar 1 - |z| desde el polo más cercano equivale a interpolar z.
  // Así se conserva la longitud incluso si z redondea a 1 o a -1.
  let sur = y >= 128u;
  let banda = select(y, 255u - y, sur);
  let u = sin(PI * f32(banda) / 512.0);
  let v = sin(PI * f32(banda + 1u) / 512.0);
  let h = 2.0 * (u * u + select(dy, 1.0 - dy, sur) * (v * v - u * u));
  let z = select(1.0 - h, h - 1.0, sur);
  let a = ((f32(x) + dx) / 512.0 - 0.5) * (2.0 * PI);
  let r = sqrt(h * (2.0 - h));
  return vec3f(r * cos(a), r * sin(a), z);
}
fn sortear_cielo(par_uv: vec2u) -> SorteoCielo {
  let t = entorno_de().datos;
  let y = intervalo_cielo(t.z, 8u, par_uv.x);
  let x = intervalo_cielo(t.w + y.cual * 512u, 9u, par_uv.y);
  let dy = resto_en_celda(y.cual, y.resto);
  let dx = resto_en_celda(x.cual, x.resto);
  var mira = rumbo_sorteo(y.cual, dy, x.cual, dx);
  // En el polo la dirección no guarda la columna. Si el redondeo sale de la celda, se mira al centro.
  if (fila_hdr(mira, 256u) != y.cual || ((mira.x != 0.0 || mira.y != 0.0) && columna_hdr(mira, 512u, 0.0) != x.cual)) {
    mira = rumbo_sorteo(y.cual, 0.5, x.cual, 0.5);
  }
  let pdf = bitcast<f32>(palabra_banco(t.w + 256u * 512u + y.cual * 512u + x.cual));
  return SorteoCielo(mira, pdf);
}
fn densidad_cielo(d: vec3f) -> f32 {
  let i = fila_hdr(d, 256u) * 512u + columna_hdr(d, 512u, 0.0);
  return bitcast<f32>(palabra_banco(entorno_de().datos.w + 256u * 512u + i));
}
fn peso_cielo(propia: f32, otra: f32) -> f32 {
  return propia * propia / (propia * propia + otra * otra);
}
// Con cientos de muestras HDR puede llenarse el indicador de ruido.
// Comprobar el espacio antes de multiplicar y sumar en f32.
fn sumar_duda(suma_previa: f32, bien: f32, divisor: f32) -> f32 {
  if (pide_muestreo(16384u) && bien > 100000000000000.0) {
    let limite = bitcast<f32>(0x7f7fffffu);
    if (bien >= sqrt(limite) || bien >= ((limite - suma_previa) / bien) * divisor) { return limite; }
  }
  return suma_previa + bien * bien / divisor;
}
fn luz_del_entorno(d: vec3f, camara: bool) -> vec3f {
  var c = aj.horizonte + (select(aj.suelo, aj.cielo, d.z > 0.0) - aj.horizonte) * sqrt(abs(d.z));
  var inicio = 0u;
  var n = aj.claros;
)
#ifdef IMAGEN
TEXTO(
  // Con imágenes el banco siempre está, aunque no haya entorno.
  if (true) {
)
#else
TEXTO(
  if (pide_muestreo(49152u)) {
)
#endif
TEXTO(
    inicio = banco_luz[0].x;
    n = banco_luz[0].y;
    if (pide_muestreo(16384u)) {
      let m = entorno_de();
      if ((camara && (m.datos.x & 1u) != 0u) || (!camara && (m.datos.x & 2u) == 0u)) { c = color_mapa(d, m); }
    }
  }
  for (var i = 0u; i < n; i++) { let x = claro_de(inicio, i); c += x.tono * escalar(x.lejos, x.cerca, dot(d, x.hacia)); }
  return c;
}
@finA
fn fondo(d: vec3f) -> vec3f {
@amplio
  return luz_del_entorno(d, false);
@normal  var c = aj.horizonte + (select(aj.suelo, aj.cielo, d.z > 0.0) - aj.horizonte) * sqrt(abs(d.z));
  for (var i = 0u; i < aj.claros; i++) { let x = claros[i]; c += x.tono * escalar(x.lejos, x.cerca, dot(d, x.hacia)); }
  return c;@finA
}
)
#ifdef CONTAR
TEXTO(
var<private> conteo: array<u32, 8>;
)
#endif
TEXTO(
fn libre(p: vec3f, hacia: vec3f, largo: f32) -> bool {
  let e = margen(p);
  if (largo <= 2.0 * e) { return true; }
)
#ifdef CONTAR
TEXTO(
  let libre_de_sombra = !tapa(Rayo(p, e, hacia, min(largo - e, 1.0e30)));
  conteo[2]++;
  if (!libre_de_sombra) { conteo[7]++; }
  return libre_de_sombra;
)
#else
TEXTO(
  return !tapa(Rayo(p, e, hacia, min(largo - e, 1.0e30)));
)
#endif
TEXTO(
}

@si
// Lo que refleja una placa de vidrio según de qué lado se mira. Solo choca la cara por donde entra la luz, así que 0.08 junta las dos.
// En un vidrio, `escala` es el reflejo, `polvo` la capa y `desgaste` la suciedad.
fn vidrio_refleja(k: u32, d: vec3f) -> f32 {
  let f = triangulos[k]; let lado = 1.0 - clamp(-dot(normalize(cross(f.u, f.v)), d), 0.0, 1.0);
  let cara = min(0.08 * pintadas[f.x].m.escala, 0.5);
  return cara + (0.92 - (cara - 0.08)) * (lado * lado * lado * lado * lado);
}
// Dónde se mide el dibujo en ese punto. Una pieza con piel lo lee en su lugar en reposo, y así no se resbala al doblarse.
// Desde el bit 8 de `n2` va dónde empieza su reposo en `pintadas`, y 0 es que no lleva. Antes del primero, `n1` dice cuál es su primer triángulo.
// En cada registro, `u`, `v` y `w` son las puntas y `otro`, `color` y `luz` sus normales.
fn en_reposo(f: Triangulo, p: vec3f) -> Marco {
  var m = marcos[f.y]; let piel = m.n2 >> 8u; m.n2 &= 255u;
  if (piel == 0u) { return m; }
  let g = cross(f.u, f.v); let gg = dot(g, g);
  if (!(gg > 0.0)) { return m; }
  let r = pintadas[piel + f.id - pintadas[piel - 1u].m.n1]; let ap = p - f.p;
  var wb = clamp(dot(cross(ap, f.v), g) / gg, 0.0, 1.0); var wc = clamp(dot(cross(f.u, ap), g) / gg, 0.0, 1.0); let suma = wb + wc;
  // Un choque apenas afuera de la orilla se lee en la orilla: los tres pesos siempre suman 1.
  if (suma > 1.0) { wb = wb / suma; wc = 1.0 - wb; }
  let wa = 1.0 - wb - wc;
  let q = r.m.u * wa + r.m.v * wb + r.m.w * wc; let quieta = r.m.otro * wa + r.color * wb + r.luz * wc;
  let grupo = normales[f.id >> 8u]; let junto = normales[grupo + (f.id & 255u)]; let valores = grupo + 256u + ((junto >> 30u) << 8u);
  let ahora = normal_de(valores + (junto & 1023u) * 3u) * wa + normal_de(valores + ((junto >> 10u) & 1023u) * 3u) * wb + normal_de(valores + ((junto >> 20u) & 1023u) * 3u) * wc;
  if (!(length(quieta) > 1.0e-9) || !(length(ahora) > 1.0e-9)) { return m; }
  // Los mismos ejes en reposo y doblada: hacia afuera y a lo largo de una orilla.
  let c0 = normalize(quieta); let c1 = normalize(ahora); let orilla = r.m.v - r.m.u;
  let x0 = orilla - c0 * dot(orilla, c0); let x1 = f.u - c1 * dot(f.u, c1);
  if (!(length(x0) > 1.0e-9) || !(length(x1) > 1.0e-9)) { return m; }
  let a0 = normalize(x0); let a1 = normalize(x1); let b0 = cross(c0, a0); let b1 = cross(c1, a1);
  m.x = a1 * a0.x + b1 * b0.x + c1 * c0.x; m.y = a1 * a0.y + b1 * b0.y + c1 * c0.y; m.z = a1 * a0.z + b1 * b0.z + c1 * c0.z;
  m.o = p - (m.x * q.x + m.y * q.y + m.z * q.z);
  return m;
}
// Lo que deja pasar en ese punto. El velo de polvo, las motas y las marcas de limpieza van pegados a la pieza.
fn vidrio_deja(k: u32, p: vec3f) -> f32 {
  let f = triangulos[k]; let m = pintadas[f.x].m;
  if (m.desgaste == 0.0) { return m.relieve; }
  let marco = en_reposo(f, p); let r = p - marco.o; let q = vec3f(dot(r, marco.x), dot(r, marco.y), dot(r, marco.z));
  let velo = escalar(0.3, 0.7, nubes(q / 190.0, 3u, 9101u)); let mota = escalar(0.74, 0.92, ruido(q / 3.5, 9201u));
  // Las del paño son vetas largas que aparecen a ratos.
  let marca = velo * escalar(0.5, 0.95, ruido(vec3f((q.z + 0.37 * q.x) / 5.0, q.y / 260.0, (q.x - 0.37 * q.z) / 260.0), 9301u));
  return m.relieve * (1.0 - 0.35 * m.desgaste * min(0.2 + 0.4 * velo + 0.3 * mota + 0.4 * marca, 1.0));
}
// La capa contra reflejos: azul de frente y ámbar de lado.
fn vidrio_capa(m: Hecha, nv: f32) -> vec3f { return mix(vec3f(1.0), mix(vec3f(1.0, 0.72, 0.42), vec3f(0.36, 0.62, 1.0), nv), m.polvo); }
fn con_vidrio() -> bool { return (aj.sin_mezcla & 262144u) != 0u; }
// La piel lleva dos caras opuestas, ambas con las normales exteriores.
fn pesos_agua(k: u32, p: vec3f) -> vec2f {
  let f = triangulos[k]; let g = cross(f.u, f.v); let ap = p - f.p;
  let w = vec2f(dot(cross(ap, f.v), g), dot(cross(f.u, ap), g)) / dot(g, g);
  return w;
}
fn velocidad_agua(i: u32) -> vec3f {
  let id = i / 3u;
  let grupo = normales[id >> 8u];
  let sitio = grupo + (id & 255u);
  let a = select(0u, normales[sitio + 256u * (1u + i % 3u)], i % 3u < (normales[sitio] >> 30u));
  let v = vec3f(f32(a & 1023u), f32((a >> 10u) & 1023u), f32((a >> 20u) & 1023u)) - vec3f(512.0);
  return v * abs(v) * 0.0625;
}
fn normal_agua(k: u32, p: vec3f) -> vec3f {
  let w = pesos_agua(k,p);
  let id = triangulos[k].id;
  let grupo = normales[id >> 8u]; let junto = normales[grupo + (id & 255u)];
  let v = grupo + 256u + ((junto >> 30u) << 8u);
  return normalize(normal_de(v + (junto & 1023u)*3u) * (1.0 - w.x - w.y) + normal_de(v + ((junto >> 10u) & 1023u)*3u) * w.x + normal_de(v + ((junto >> 20u) & 1023u)*3u) * w.y);
}
// Fresnel sin polarizar, con r = índice inicial / índice final.
fn refleja_agua(c: f32, r: f32) -> f32 {
  let t = 1.0 - r * r * (1.0 - c * c);
  if (t <= 0.0) { return 1.0; }
  let b = sqrt(t);
  let x = (r*c-b)/(r*c+b); let y = (c-r*b)/(c+r*b);
  return 0.5 * (x*x + y*y);
}
fn absorbe_agua(color: vec3f, mm: f32, referencia: f32) -> vec3f {
  return exp(log(clamp(color, vec3f(1.0e-12), vec3f(1.0))) * (mm / referencia));
}
// Pila de cuatro medios en 16 bits. El cero es aire. El de más prioridad va primero.
fn lugar_pila(m: vec2u, i: u32) -> u32 {
  let w = select(m.x, m.y, i >= 2u);
  return select(w & 65535u, w >> 16u, (i & 1u) != 0u);
}
fn con_lugar(m: vec2u, i: u32, id: u32) -> vec2u {
  let bajo = (i & 1u) == 0u;
  let mascara = select(65535u, 0xffff0000u, bajo);
  let puesto = select((id & 65535u) << 16u, id & 65535u, bajo);
  if (i < 2u) { return vec2u((m.x & mascara) | puesto, m.y); }
  return vec2u(m.x, (m.y & mascara) | puesto);
}
fn pila_tiene(m: vec2u, id: u32) -> bool {
  for (var i = 0u; i < 4u; i++) { if (lugar_pila(m, i) == id) { return true; } }
  return false;
}
// El medio de una cara es el registro de su pieza, y ese es su número en la pila. 0 si la malla no cierra.
// Los registros van juntos y en orden de pieza: `semilla` de la pintura dice dónde empiezan y la del registro, cuántos son.
fn medio_de_cara(k: u32) -> u32 {
  let f = triangulos[k]; let base = pintadas[f.x].m.semilla;
  if (base == 0u) { return 0u; }
  let n = pintadas[base].m.semilla; var a = 0u; var b = n;
  for (var vuelta = 0u; vuelta < 17u; vuelta++) {
    if (a >= b) { break; }
    let c = (a + b) / 2u;
    if (pintadas[base + c].m.n0 < f.y) { a = c + 1u; } else { b = c; }
  }
  if (a >= n) { return 0u; }
  return select(0u, base + a, pintadas[base + a].m.n0 == f.y);
}
// En empate manda la pieza de número más alto, entre como entre el rayo.
fn manda_medio(a: u32, b: u32) -> bool {
  if (a == 0u) { return false; }
  if (b == 0u) { return true; }
  let pa = pintadas[a].aspereza; let pb = pintadas[b].aspereza;
  if (pa != pb) { return pa > pb; }
  return a > b;
}
fn meter_pila(m: vec2u, id: u32) -> vec2u {
  if (id == 0u || pila_tiene(m, id)) { return m; }
  var sale = m;
  for (var i = 0u; i < 4u; i++) {
    let hay = lugar_pila(sale, i);
    if (hay == 0u || manda_medio(id, hay)) {
      for (var k = 0u; k < 3u; k++) {
        let j = 3u - k;
        if (j > i) { sale = con_lugar(sale, j, lugar_pila(sale, j - 1u)); }
      }
      return con_lugar(sale, i, id);
    }
  }
  return m;
}
fn sacar_pila(m: vec2u, id: u32) -> vec2u {
  var sale = vec2u(0u); var n = 0u;
  for (var i = 0u; i < 4u; i++) {
    let hay = lugar_pila(m, i);
    if (hay == 0u || hay == id) { continue; }
    sale = con_lugar(sale, n, hay); n += 1u;
  }
  return sale;
}
fn indice_medio(m: vec2u) -> f32 {
  let id = lugar_pila(m, 0u);
  if (id == 0u) { return 1.0; }
  return pintadas[id].m.escala;
}
fn absorbe_medio(m: vec2u, mm: f32) -> vec3f {
  let id = lugar_pila(m, 0u);
  if (id == 0u || !(mm > 0.0)) { return vec3f(1.0); }
  if (!(pintadas[id].m.relieve > 0.0)) { return vec3f(1.0); }
  return absorbe_agua(pintadas[id].color, mm, pintadas[id].m.relieve);
}
// Choques por mm del medio activo.
fn densidad_medio(m: vec2u) -> f32 {
  let id = lugar_pila(m, 0u);
  if (id == 0u) { return 0.0; }
  return pintadas[id].m.desgaste * 0.001;
}
// El vidrio, la piel de un líquido y, estando dentro de uno, su espuma. En `n1` de un medio, 1 es piel y 2 burbuja.
fn es_medio(k: u32, dentro: bool) -> bool {
  let m = pintadas[triangulos[k].x].m;
  if (m.clase == VIDRIO || m.clase == 21u) { return true; }
  if (!dentro || m.clase != 0u || m.semilla == 0u) { return false; }
  let id = medio_de_cara(k);
  return id != 0u && (pintadas[id].m.n1 & 2u) != 0u;
}
// Una cara de espaldas que no es de la piel ni de un medio de la pila.
fn dorso_ajeno(g: Golpe, d: vec3f, m: vec2u) -> bool {
  if (g.id == NADA) { return false; }
  let f = triangulos[g.k];
  if (!(dot(cross(f.u, f.v), d) > 0.0)) { return false; }
  let id = medio_de_cara(g.k);
  if (id == 0u) { return true; }
  return (pintadas[id].m.n1 & 1u) == 0u && !pila_tiene(m, id);
}
// De los sólidos de la pila también cuenta el dorso, y solo el suyo; la piel ya trae sus dos caras.
// El recorrido se escribe una sola vez y `va` dice para qué: el compilador lo copia en cada llamada y con varios no cabe en SPIR-V.
fn buscar_medio(r: Rayo, m: vec2u) -> Golpe {
  var dorso = false;
  for (var i = 0u; i < 4u; i++) {
    let id = lugar_pila(m, i);
    if (id == 0u) { break; }
    if ((pintadas[id].m.n1 & 1u) == 0u) { dorso = true; }
  }
  // 0: la primera cara. 1: la de frente más cercana. 2: el dorso que sí cuenta, antes de ella. 3: lo opaco pegado a un vidrio.
  var va = 0u; var rayo = r; var g = Golpe(NADA, LEJOS, 0u); var frente = g;
  for (var vuelta = 0u; vuelta < 35u; vuelta++) {
    reverso_agua = dorso && va != 1u && va != 3u;
    let x = elegir(rayo);
    reverso_agua = false;
    if (!dorso) { return x; }
    if (va == 3u) {
      if (x.id == NADA) { return g; }
      if (es_medio(x.k, true)) { return g; }
      return x;
    }
    if (va == 1u) {
      // Topó con el dorso de otra pieza, que no se ve: se sigue desde ahí.
      frente = x; va = 2u;
    } else {
      if (x.id == NADA) { if (va == 0u) { return x; } return frente; }
      g = x;
      if (!dorso_ajeno(g, r.d, m)) {
        // Un vidrio apoyado justo sobre algo opaco no deja aire en medio: ahí manda lo opaco.
        let f = triangulos[g.k];
        if (!(dot(cross(f.u, f.v), r.d) > 0.0) || pintadas[f.x].m.clase != VIDRIO) { return g; }
        let e = margen(r.o + r.d * g.t);
        rayo = Rayo(r.o, max(r.near, g.t - e), r.d, min(r.far, g.t + e)); va = 3u;
        continue;
      }
      if (va == 0u) { rayo = r; va = 1u; continue; }
      if (vuelta >= 33u) { return frente; }
    }
    rayo = Rayo(r.o, g.t + margen(r.o + r.d * g.t), r.d, select(r.far, frente.t, frente.id != NADA));
  }
  return frente;
}
fn dispersar_medio(g: f32, d: vec3f, azar: vec2f) -> vec3f {
  let a = 1.0 - g + 2.0 * g * azar.x;
  let c = clamp(2.0 * azar.x * (1.0 + g) * (1.0 + g) * (1.0 - g + g * azar.x) / (a * a) - 1.0, -1.0, 1.0);
  let s = sqrt(1.0 - c * c); let angulo = 2.0 * PI * azar.y; let e = ejes(d);
  return normalize(d * c + e.a * (s * cos(angulo)) + e.b * (s * sin(angulo)));
}
struct AndaMedio { o: vec3f, d: vec3f, filtro: vec3f, choques: u32, golpe: Golpe }
// Camina hasta la próxima cara: absorbe y, con turbidez, choca como en la niebla. Un choque solo cambia el rumbo.
// Tras 256 choques sigue derecho y la luz no se pierde. Si la malla no cerró y sale al infinito, no absorbe.
fn andar_medio(m: vec2u, desde: vec3f, hacia: vec3f, primero: Golpe, van: u32, h: vec2u, k: u32, toca: u32) -> AndaMedio {
  var x = AndaMedio(desde, hacia, vec3f(1.0), van, primero);
  let densidad = densidad_medio(m);
  for (var vuelta = 0u; vuelta < 257u; vuelta++) {
    if (x.golpe.id == NADA) { break; }
    if (!(densidad > 0.0) || x.choques >= 256u) { break; }
    let dado = par(h, k, toca + 2u * x.choques);
    let t = -log(max(dado.x, 2.98023223876953125e-8)) / densidad;
    if (t >= x.golpe.t) { break; }
    x.filtro *= absorbe_medio(m, t);
    x.o = x.o + x.d * t;
    x.d = dispersar_medio(pintadas[lugar_pila(m, 0u)].m.polvo, x.d, par(h, k, toca + 2u * x.choques + 1u));
    x.choques += 1u;
    x.golpe = buscar_medio(Rayo(x.o, 0.0, x.d, LEJOS), m);
  }
  if (x.golpe.id != NADA) { x.filtro *= absorbe_medio(m, x.golpe.t); }
  return x;
}
struct Frontera { medios: vec2u, n: vec3f, razon: f32, reflejo: f32, filtro: vec3f }
// La misma cuenta de `Plato.frontera_medio`. `recta`: una sombra que nace dentro; como sigue derecha, no cuenta la reflexión total.
fn frontera(m: vec2u, k: u32, p: vec3f, d: vec3f, recta: bool) -> Frontera {
  let f = triangulos[k];
  let tinta = pintadas[f.x];
  var n = normalize(cross(f.u, f.v));
  let id = medio_de_cara(k);
  if (id == 0u) {
    // Una malla abierta no se llena: por su cara es la placa fina de siempre y por el dorso no está.
    if (dot(n, d) > 0.0) { return Frontera(m, -n, 1.0, 0.0, vec3f(1.0)); }
    return Frontera(m, n, 1.0, vidrio_refleja(k, d), tinta.color * vidrio_deja(k, p));
  }
  let piel = (pintadas[id].m.n1 & 1u) != 0u; let liso = pintadas[id].m.n1 != 0u;
  var suave = normal_agua(k, p);
  // Las dos copias de la piel comparten normales hacia afuera: con ellas se sabe de qué lado está cada una.
  if (piel && dot(n, suave) < 0.0) { n = -n; }
  let entra = dot(n, d) < 0.0;
  if (!liso && dot(n, suave) < 0.0) { suave = -suave; }
  // Suavizar el cilindro sin redondear sus aristas.
  if (select(dot(suave, d), -dot(suave, d), entra) > 0.001 && (liso || dot(suave, n) > 0.95)) { n = suave; }
  if (dot(n, d) > 0.0) { n = -n; }
  var sigue = m;
  if (entra) { sigue = meter_pila(m, id); } else { sigue = sacar_pila(m, id); }
  // Entrar a un medio que no manda es un cruce falso: el rayo sigue derecho.
  if (lugar_pila(m, 0u) == lugar_pila(sigue, 0u)) { return Frontera(sigue, n, 1.0, 0.0, vec3f(1.0)); }
  let razon = indice_medio(m) / indice_medio(sigue);
  var reflejo = 0.0;
  if (razon != 1.0) { reflejo = refleja_agua(clamp(-dot(d, n), 0.0, 1.0), select(razon, 1.0 / razon, recta && razon > 1.0)); }
  var filtro = vec3f(1.0);
  // Con distancia el color va por el camino. Si no, tiñe al entrar, como siempre.
  if (entra && !liso) { filtro = vidrio_deja(k, p) * select(clamp(tinta.color, vec3f(0.0), vec3f(1.0)), vec3f(1.0), pintadas[id].m.relieve > 0.0); }
  return Frontera(sigue, n, razon, reflejo, filtro);
}
// La pila de `b` si se sabe la de `a`: la misma cuenta de `Plato.pila_hasta`.
fn pila_hasta(m: vec2u, a: vec3f, b: vec3f) -> vec2u {
  let largo = length(b - a);
  if (!(largo > 0.0)) { return m; }
  let d = (b - a) / largo; var sale = m; var cerca = 0.0;
  for (var vuelta = 0u; vuelta < 32u; vuelta++) {
    let g = buscar_medio(Rayo(a, cerca, d, largo), sale);
    if (g.id == NADA) { break; }
    let q = a + d * g.t;
    if (es_medio(g.k, lugar_pila(sale, 0u) != 0u)) { sale = frontera(sale, g.k, q, d, true).medios; }
    cerca = g.t + margen(q);
  }
  return sale;
}
// El rumbo tras la cara. En la reflexión total rebota.
fn dobla_medio(c: Frontera, d: vec3f) -> vec3f {
  if (c.razon == 1.0) { return d; }
  let c_a = clamp(-dot(d, c.n), 0.0, 1.0); let t = 1.0 - c.razon * c.razon * (1.0 - c_a * c_a);
  if (c.reflejo >= 1.0 || t <= 0.0) { return normalize(d + c.n * (2.0 * c_a)); }
  return normalize(d * c.razon + c.n * (c.razon * c_a - sqrt(t)));
}
)
#ifdef IMAGEN
TEXTO(
// Las imágenes todavía no van con líquidos ni vidrio lleno: aquí esa parte no se compila.
fn con_agua() -> bool { return false; }
)
#else
TEXTO(
fn con_agua() -> bool { return (aj.sin_mezcla & 2097152u) != 0u; }
)
#endif
TEXTO(
// Cuánta luz llega: 1 si no hay nada, 0 si algo la tapa y, si cruza vidrios, lo que dejan pasar.
// Mismo filtro trilineal y espesor de tres celdas que Causticas.irradiancia.
fn flujo_agua(k: u32) -> vec3f {
  let m = marcos[aj.primer_aire + aj.aires + 1u + k / 4u];
  if ((k & 3u) == 0u) { return m.x; }
  if ((k & 3u) == 1u) { return m.y; }
  if ((k & 3u) == 2u) { return m.z; }
  return m.o;
}
fn luz_agua(q: vec3f, n: vec3f) -> vec3f {
  let a = abs(n);
  let paso = select(select(1u,64u,a.y >= a.x),4096u,a.z >= max(a.x,a.y));
  let d = q - floor(q);
  var suma = vec3f(0.0);
  for (var i = 0u; i < 8u; i++) {
    let x = i & 1u; let y = (i >> 1u) & 1u; let z = i >> 2u;
    let j = u32(q.x) + x + 64u * (u32(q.y) + y + 64u * (u32(q.z) + z));
    let w = select(1.0-d.x,d.x,x==1u) * select(1.0-d.y,d.y,y==1u) * select(1.0-d.z,d.z,z==1u);
    suma += (flujo_agua(j) + flujo_agua(j-paso) + flujo_agua(j+paso)) * w;
  }
  return suma * max(a.x,max(a.y,a.z));
}
// Los medios del punto de donde sale la sombra. Los deja `camino` antes de alumbrar.
var<private> medios_luz: vec2u;
fn llega_foco(p: vec3f, hacia: vec3f, largo: f32, enfocar: bool) -> vec3f {
  let dentro = con_agua() && lugar_pila(medios_luz, 0u) != 0u;
  if (!dentro && libre(p, hacia, largo)) { return vec3f(1.0); }
  if (!con_vidrio()) { return vec3f(0.0); }
  let e = margen(p); var cerca = e; var queda = vec3f(1.0);
)
#ifdef IMAGEN
#else
TEXTO(
  if (con_agua()) {
    let tope = min(largo - e, 1.0e30); var medios = medios_luz; var antes = 0.0;
    for (var vuelta = 0u; vuelta < 32u; vuelta++) {
      let golpe = buscar_medio(Rayo(p, cerca, hacia, tope), medios);
      let t = select(tope, golpe.t, golpe.id != NADA);
      if (golpe.id != NADA || tope < 1.0e29) { queda *= absorbe_medio(medios, t - antes) * exp(-densidad_medio(medios) * (t - antes)); }
      if (golpe.id == NADA) { return select(queda, queda * 0.5, enfocar && vuelta > 0u); }
      if (!es_medio(golpe.k, lugar_pila(medios, 0u) != 0u)) { return vec3f(0.0); }
      let q = p + hacia * t;
      let cr = frontera(medios, golpe.k, q, hacia, dentro);
      queda *= cr.filtro * (1.0 - cr.reflejo);
      if (brillo(queda) <= 0.0) { return vec3f(0.0); }
      medios = cr.medios; antes = t;
      cerca = t + margen(q);
    }
    return vec3f(0.0);
  }
)
#endif
TEXTO(
  for (var i = 0u; i < VIDRIOS; i++) {
    let golpe = elegir(Rayo(p, cerca, hacia, min(largo - e, 1.0e30)));
    if (golpe.id == NADA) { return queda; }
    let tinta = pintadas[triangulos[golpe.k].x];
    if (tinta.m.clase != VIDRIO) { return vec3f(0.0); }
    queda *= tinta.color * ((1.0 - vidrio_refleja(golpe.k, hacia)) * vidrio_deja(golpe.k, p + hacia * golpe.t));
    cerca = golpe.t + margen(p + hacia * golpe.t);
  }
  return vec3f(0.0);
}
// Con medios, si entre un punto y una cara que alumbra no hay nada que doble la luz. Desde dentro de un vidrio también cuenta su dorso.
fn despejada(p: vec3f, hacia: vec3f, largo: f32) -> bool {
  if (!con_agua()) { return true; }
  if (lugar_pila(medios_luz, 0u) == 0u) { return libre(p, hacia, largo); }
  let e = margen(p);
  if (largo <= 2.0 * e) { return true; }
  return buscar_medio(Rayo(p, e, hacia, largo - e), medios_luz).id == NADA;
}
fn llega_luz(p: vec3f, hacia: vec3f, largo: f32) -> vec3f { return llega_foco(p,hacia,largo,false); }

// La receta de un material con historia también va al final de `pintadas`: primero el material sin tocar, con cuántos pasos lleva en `semilla`,
// y luego los pasos: `clase` es el tipo, `u` el eje, `v` la tinta, `escala` el ancho, `desgaste` la fuerza, `relieve` la profundidad y `semilla` la sal.
fn paso_en(i: u32) -> Paso { let m = pintadas[i].m; return Paso(m.u, m.clase, m.v, m.escala, m.desgaste, m.relieve, m.semilla); }
fn de_fabrica(receta: u32) -> Estado {
  let x = pintadas[receta]; let t = limitar(Toca(x.color, x.metal, x.aspereza, 0.0));
  return Estado(t, t, 0.0, 0.0, 0.0, 0u);
}
// Reconstruye el metal descubierto cuesta arriba.
fn escurrir(receta: u32, l: Lugar, fin: u32, e: Estado) -> f32 {
  let cuesta = l.arriba - l.n * dot(l.n, l.arriba); let paso = paso_en(fin);
  if (length(cuesta) < 0.001 || !desnudo(e) || dosis(l, paso) == 0.0) { return 0.0; }
  var gotas: array<f32, 6>;
  var ultimo = 0u;
  let direccion = normalize(cuesta);
  for (var i = 0u; i < 6u; i++) {
    let k = f32(i + 1u);
    var q = l;
    q.p = l.p + direccion * (paso.ancho * k * 0.5);
    gotas[i] = curva((intensidad(q, paso) - 0.42) * 2.0) * (1.0 - k / 7.0);
    if (gotas[i] > gotas[ultimo]) { ultimo = i; }
  }
  if (gotas[ultimo] == 0.0) { return 0.0; }
  var inicio = receta + 1u;
  var espesor = 0.0;
  var completa = false;
  for (var j = receta + 1u; j < fin; j++) {
    let t = paso_en(j);
    if (t.tipo == 11u || t.tipo == 12u) { completa = true; }
    if (t.tipo == 5u || t.tipo == 6u) {
      let d = max(0.0, t.profundidad) * dosis(l, t);
      if (d > 0.0) { inicio = j + 1u; espesor = d; }
    }
  }
  var aporte = 0.0;
  for (var i = 0u; i <= ultimo; i++) {
    var q = l;
    q.p = l.p + direccion * (paso.ancho * f32(i + 1u) * 0.5);
    if (completa) {
      var origen = de_fabrica(receta);
      for (var j = receta + 1u; j < fin; j++) { origen = aplicar(origen, q, paso_en(j), 0.0); }
      if (!desnudo(origen)) { break; }
    } else if (espesor > 0.0) {
      var fondo = espesor * 0.25;
      var cubierta = espesor - fondo;
      for (var j = inicio; j < fin; j++) {
        let t = paso_en(j);
        if (t.tipo >= 13u || t.tipo == 5u || t.tipo == 6u) { continue; }
        let f = dosis(q, t);
        if (f == 0.0 || t.profundidad <= 0.0) { continue; }
        let d = f * intensidad(q, t) * t.profundidad;
        fondo = max(0.0, fondo - max(0.0, d - cubierta));
        cubierta = max(0.0, cubierta - d);
        if (cubierta == 0.0 && fondo == 0.0) { break; }
      }
      if (cubierta > 0.0 || fondo > 0.0) { break; }
    }
    aporte = max(aporte, gotas[i]);
  }
  return aporte * length(cuesta);
}
@dib
// El canto que da la luz de las esquinas o, si la cara es un filo o un rincón plano, el suyo.
fn con_bisel(canto: f32, bisel: f32) -> f32 {
  if (bisel == 0.0) { return canto; }
  return select(bisel, max(canto, bisel), bisel > 0.0);
}
@si
fn historia(m: Hecha, q: vec3f, n: vec3f, arriba: vec3f, canto: f32, ancho: f32, lejano: bool, pixel: f32) -> Toca {
  let k = m.escala / 50.0;
  let dibujo = select(0u, pintadas[m.n1].m.n0 >> 1u, (aj.sin_mezcla & 128u) != 0u);
  let l = Lugar(q / k, clamp(canto, 0.0, 1.0), n, clamp(-canto, 0.0, 1.0), arriba, dibujo, ancho / k, pixel);
  var e = de_fabrica(m.n1);
  let fin = m.n1 + 1u + pintadas[m.n1].m.semilla;
  let filtra = (pintadas[m.n1].m.n0 & 1u) != 0u && ancho > 0.0;
  let x = l.saliente * 8.0;
  let j = min(7u, u32(x));
  let cuesta = length(cross(n, arriba));
  var a = e.visible;
  var varianza = 0.0;
  // El estado exacto decide qué corta el paso que sigue. Del último que no es polvo en adelante solo cuenta lo que se ve.
  var ultimo = m.n1;
  if (filtra) { for (var i = m.n1 + 1u; i < fin; i++) { if (pintadas[i].m.clase != 12u) { ultimo = i; } } }
  for (var i = m.n1 + 1u; i < fin; i++) {
    let paso = paso_en(i);
    let fuerza = dosis(l, paso);
    if (fuerza == 0.0) { continue; }
    let antes = e;
    var v = 1.0;
    var ancho_paso = paso.ancho;
    if (filtra && ancho_paso == 0.0 && i > m.n1 + 1u) { ancho_paso = paso_en(i - 1u).ancho; }
    if (filtra && ancho_paso > 0.0) {
      v = 1.0 - curva((l.huella / ancho_paso - 0.5) / 0.6);
      if (paso.tipo == 12u) {
        let h = clamp(dot(n, arriba), 0.0, 1.0) * (0.25 + 0.75 * l.hundido);
        let propia = intensidad(l, paso);
        if (i < ultimo) {
          let pone = fuerza * propia;
          e.altura += pone * max(0.0, paso.profundidad); e.visible = mezclar(e.visible, paso.tinta, 0.0, 0.91, pone);
        }
        let f = fuerza * mix(h * 0.8, propia, v);
        let alto = a.alto + f * paso.profundidad;
        a = mezclar(limitar(a), paso.tinta, 0.0, 0.91, f);
        a.alto = alto;
        let d = h * 0.2 * fuerza * paso.profundidad / paso.ancho;
        varianza += (1.0 - v * v) * 0.4415 * d * d;
        continue;
      }
    }
    var aporte = 0.0;
    let oxido = paso.tipo == 11u;
    var expuesta = 1.0;
    if (oxido && e.base.metal > 0.5) { expuesta = clamp(a.metal / e.base.metal, 0.0, 1.0); }
    if (filtra && oxido && !desnudo(e)) { v = 0.0; }
    if (v > 0.0 || i < ultimo) {
      if (oxido) { aporte = escurrir(m.n1, l, i, e); }
      e = aplicar(e, l, paso, aporte);
    }
    if (!filtra) { continue; }
    a.color += (e.visible.color - antes.visible.color) * (v * expuesta);
    a.metal += (e.visible.metal - antes.visible.metal) * (v * expuesta);
    a.aspereza += (e.visible.aspereza - antes.visible.aspereza) * (v * expuesta);
    a.alto += (e.altura - antes.altura) * (v * expuesta);
    if (v == 1.0) { continue; }
    var escala = 1.0;
    if (pixel > 0.0) {
      var limpio = l;
      limpio.pixel = 0.0;
      escala = fuerza / dosis(limpio, paso);
    }
    for (var b = 0u; b < 2u; b++) {
      let media = pintadas[fin + (j + b) * (fin - m.n1 - 1u) + (i - m.n1 - 1u)];
      let h = select(1.0 - (x - f32(j)), x - f32(j), b == 1u);
      var peso = h * (1.0 - v) * escala;
      if (oxido) { peso *= expuesta / max(media.luz.y, 0.000001); }
      a.color += peso * (media.color + cuesta * media.m.u);
      a.metal += peso * (media.metal + cuesta * media.m.desgaste);
      a.aspereza += peso * (media.aspereza + cuesta * media.m.polvo);
      a.alto += peso * (media.m.escala + cuesta * media.m.relieve);
      varianza += h * (1.0 - v * v) * 0.4415 * media.luz.x * escala * escala;
    }
  }
  if (filtra) {
    e.altura = a.alto;
    a = limitar(a);
    let b = a.aspereza * a.aspereza;
    if (!lejano) { a.aspereza = sqrt(sqrt(b * b + 2.0 * min(0.0225, varianza * m.relieve * m.relieve))); }
    e.visible = limitar(a);
  }
  return Toca(e.visible.color, e.visible.metal, e.visible.aspereza, e.altura * k * m.relieve);
}

// El relieve que no cabe en un punto de la imagen: su pendiente media y cuánto varía ahí dentro. Ver `Zona.pendientes`.
const FINO: f32 = 0.015;
struct Varia { media: vec2f, xx: f32, xy: f32, yy: f32 }
fn proyectar(rayo: vec3f, paso: vec3f) -> vec2f { return paso.xy - rayo.xy * (paso.z / rayo.z); }
// La aspereza que da el mismo reflejo con esa variación; `v` ya lleva la fuerza.
fn ensanchar(base: f32, v: vec3f) -> f32 {
  if (v.x == 0.0 && v.y == 0.0 && v.z == 0.0) { return base; }
  let a = base * base * base * base;
  let xx = a + 2.0 * v.x; let yy = a + 2.0 * v.z; let xy = 2.0 * v.y;
  let mitad = (xx - yy) * 0.5; let largo = sqrt(mitad * mitad + xy * xy); let medio = (xx + yy) * 0.5;
  return sqrt(sqrt((clamp(medio + largo, 0.0, 1.0) + clamp(medio - largo, 0.0, 1.0)) * 0.5));
}
// La aspereza sobre una dirección después de sumarle lo que varía la pendiente hacia allá.
fn abierta(r: f32, v: vec3f, x: f32, y: f32) -> f32 {
  let suma = v.x * x * x + 2.0 * v.y * x * y + v.z * y * y;
  if (suma <= 0.0) { return r; }
  return min(sqrt(sqrt(r * r * r * r + 2.0 * suma)), 1.0);
}
@fin

@si
// El cielo lejano. Con `aj.nebulosa` negativa, ahí empieza en `pintadas`: el gas y luego sus `n0` objetos. `marcos[0].n0` es el segundo.
fn firmamento(d: vec3f) -> vec3f {
  let en = u32(-aj.nebulosa) - 1u; let c = pintadas[en]; let t = bitcast<f32>(marcos[0].n0) * c.metal;
  var luz = vec3f(0.0); var pasa = 1.0; var e = d;
  for (var vuelta = 0u; vuelta < c.m.n0; vuelta++) {
    let x = pintadas[en + 1u + vuelta].m;
    let a = Lejano(x.u, x.v, x.w, x.otro, x.clase, x.semilla, x.escala, x.relieve, x.desgaste, x.polvo, pintadas[en + 1u + vuelta].metal);
    let y = lejano_en(e, a, aj.punto, t);
    luz += y.luz * pasa; pasa *= y.pasa; e = y.sigue;
  }
  if (c.m.clase != 0u) {
    let y = cosmos_en(e, Boveda(c.m.u, c.m.v, c.m.w, c.m.otro, c.m.clase, c.m.semilla, c.m.escala, c.m.relieve, c.m.desgaste, c.m.polvo, t), aj.punto);
    luz += y.xyz * pasa; pasa *= y.w;
  }
  if (c.aspereza > 0.0) { luz += chispas_en(e, c.aspereza, c.luz.x, vec4f(c.color, c.luz.z), c.m.semilla, aj.punto) * (c.luz.y * pasa); }
  if (aj.estrellas > 0.0) { luz += estrellas(e, aj.punto) * (aj.estrellas * pasa); }
  return luz;
}
// Un mundo son tres registros de `pintadas`; los llena `orbe_plano` en `pantalla/tarjeta.blood`.
fn orbe_en(i: u32, segundo: f32) -> Orbe {
  let a = pintadas[i]; let b = pintadas[i + 1u]; let c = pintadas[i + 2u].m;
  return Orbe(a.m.u, a.m.v, a.m.w, a.m.otro, a.color, a.luz, b.m.u, b.m.v, a.m.clase, a.m.semilla,
    a.m.escala, a.m.relieve, a.m.desgaste, a.m.polvo, a.metal, a.aspereza, b.m.escala, b.m.relieve,
    b.m.desgaste, b.m.polvo, b.metal, b.aspereza, c.u.x, c.u.y, c.u.z, c.v.x, segundo * c.escala, b.m.w, c.v.y, c.v.z);
}
fn fondo_de_camara(d: vec3f) -> vec3f {
@amplio
  var c = luz_del_entorno(d, true);
@normal  var c = fondo(d);@finA
  if (aj.nebulosa < 0.0) { return c + firmamento(d); }
  if (aj.nebulosa > 0.0) { c += nebulosa(d) * aj.nebulosa; }
  if (aj.estrellas > 0.0) { c += estrellas(d, aj.punto) * aj.estrellas; }
  return c;
}
@fin

struct Choque { p: vec3f, cara: vec3f, n: vec3f, t: Toca, luz: vec3f @si , clase: u32, pieza: u32, gana: f32, varia: vec3f, eu: vec3f, ev: vec3f @fin }
fn gira(m: Marco, v: vec3f) -> vec3f { return m.x * v.x + m.y * v.y + m.z * v.z; }
fn vuelve(m: Marco, v: vec3f) -> vec3f { return vec3f(dot(v, m.x), dot(v, m.y), dot(v, m.z)); }
@si
fn astro_de(m: Marco, desde_centro: vec3f, n: vec3f, d: vec3f, lejos: f32) -> Astro {
  var sol = vec3f(0.0);
  for (var i = 0u; i < aj.luces; i++) { if (lamparas[i].sol != 0u) { sol = normalize(vuelve(m, lamparas[i].hacia)); break; } }
  let frente = -dot(n, d);
  return Astro(sol, lejos * aj.punto / (max(0.05, abs(frente)) * max(0.000001, length(desde_centro))), frente);
}
// El aire de los planetas que cruza la mirada. Cada uno va al final de `marcos`: `o` es su centro, `x` su radio y su grueso, `y` su color, `centro`
// lo que cambia de noche, `z` su eje, `n0` su pieza y `n1` dónde está su mundo.
fn aire(o: vec3f, d: vec3f, t: f32) -> vec3f {
  var luz = vec3f(0.0);
  for (var i = 0u; i < aj.aires; i++) {
    let a = marcos[aj.primer_aire + i]; let radio = a.x.x; let grueso = a.x.y;
    let hasta = a.o - o; let va = dot(hasta, d);
    if (va <= 0.0 || t < va - radio * 1.05) { continue; }
    let pasa = d * va - hasta; let alto = length(pasa) - radio;
    if (a.n1 != 0u && alto > 0.0) {
      let w = pintadas[a.n1].m;
      if (w.clase == 2u) {
        let suyo = marcos[a.n0]; let instante = bitcast<f32>(suyo.n4) * pintadas[a.n1 + 2u].m.escala;
        luz += corona_de(normalize(vuelve(suyo, pasa)), alto / radio, w.u, w.semilla, instante, va * aj.punto / radio);
      }
    }
    if (grueso <= 0.0 || aj.luces == 0u) { continue; }
    var espesor = 0.0; var donde = vec3f(0.0);
    if (alto > 0.0 || t > va) { espesor = exp(-max(alto, 0.0) / grueso); donde = normalize(pasa); }
    else {
      let entra = va - sqrt(max(radio * radio - (alto + radio) * (alto + radio), 0.0));
      donde = normalize(d * entra - hasta);
      espesor = min(1.0, 0.06 + pow(1.0 - clamp(-dot(donde, d), 0.0, 1.0), 3.2));
    }
    // Algo que se cruza antes solo deja delante el aire que hay hasta él.
    if (t < va) { espesor *= exp(-max(length(d * t - hasta) - radio - max(alto, 0.0), 0.0) / grueso); }
    if (espesor < 0.0005) { continue; }
    let x = desde_luz(lamparas[0], a.o + donde * radio, vec2f(0.0, 0.0));
    let sol = dot(donde, x.mira);
    let tarde = escalar(0.25, -0.1, sol);
    var color = vec3f(0.16 + 0.35 * tarde, 0.4 + 0.05 * tarde, 1.0 - 0.45 * tarde);
    if (a.n1 != 0u) { color = a.y + a.centro * tarde; }
    luz += color * x.tono * (espesor * escalar(-0.22, 0.5, sol) * 0.42);
  }
  return luz;
}
// Los anillos que cruza la mirada antes de llegar a `t`: la luz que mandan en `xyz` y cuánto dejan pasar en `w`.
fn anillos(o: vec3f, d: vec3f, t: f32) -> vec4f {
  var luz = vec3f(0.0); var pasa = 1.0;
  if (aj.luces == 0u) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  for (var i = 0u; i < aj.aires; i++) {
    let a = marcos[aj.primer_aire + i]; if (a.n1 == 0u) { continue; }
    let w = pintadas[a.n1].m; let anillo = pintadas[a.n1 + 1u].m.w; if (anillo.z <= 0.0) { continue; }
    let x = desde_luz(lamparas[0], a.o, vec2f(0.0, 0.0));
    let y = anillo_visto(o, d, t, a.o, a.z, a.x.x, anillo, w.w, w.semilla, x.mira, x.tono, aj.punto);
    luz = luz * (1.0 - y.w) + y.xyz; pasa *= 1.0 - y.w;
  }
  return vec4f(luz.x, luz.y, luz.z, pasa);
}
@fin
@dib
fn filo_de(grupo: u32, id: u32, junto: u32) -> f32 {
  if ((junto >> 30u) == 0u) { return 0.0; }
  return bitcast<f32>(normales[grupo + 256u + (id & 255u)]);
}
@fin
)
#ifdef IMAGEN
#include "imagen.inc"
#include "receta.inc"
TEXTO(
// Con la tinta que se pida: la de la superficie o la de una de sus capas.
fn vestir(k: u32, o: vec3f, d: vec3f, lejos: f32, veta: bool, relieve: bool, h: vec2u, dado: u32, tinta: u32) -> Choque {
  var f = triangulos[k]; let suya = f.x; f.x = tinta;
)
#else
TEXTO(
fn chocar(k: u32, o: vec3f, d: vec3f, lejos: f32, veta: bool, relieve: bool @si , h: vec2u, dado: u32 @fin ) -> Choque {
  let f = triangulos[k];
)
#endif
TEXTO(
  let g = cross(f.u, f.v); let cara = normalize(g);
  var ap = o - f.p + d * lejos;
  ap -= cara * dot(ap, cara);
  let gg = dot(g, g);
  let wb = clamp(dot(cross(ap, f.v), g) / gg, 0.0, 1.0);
  let wc = clamp(dot(cross(f.u, ap), g) / gg, 0.0, 1.0);
  // Cómo van guardadas lo cuenta `normales.inc`.
  let grupo = normales[f.id >> 8u]; let junto = normales[grupo + (f.id & 255u)]; let valores = grupo + 256u + ((junto >> 30u) << 8u);
  let na = normal_de(valores + (junto & 1023u) * 3u); let nb = normal_de(valores + ((junto >> 10u) & 1023u) * 3u); let nc = normal_de(valores + ((junto >> 20u) & 1023u) * 3u);
  var n = normalize(na * (1.0 - wb - wc) + nb * wb + nc * wc);
  let p = f.p + ap;
)
#if ESCENA < 3
TEXTO(
  @amplio
  var pinta = pintadas[f.x];
  base_sal = vec2u(pinta.m.semilla, 0u);
  if (pinta.m.clase == 14u) { base_sal.y = pintadas[pinta.m.n1].m.n1; }
  if ((pinta.m.clase & 0x80000000u) != 0u) {
    let lados = select(0u, 32u, (pinta.m.clase & 0x40000000u) != 0u);
    let limpio = select(0u, 8u, (pinta.m.clase & 0x20000000u) != 0u);
    pinta.m.clase &= 0x1fffffffu;
    base_sal.y = pinta.m.n1;
    pinta.m.n1 = ((aj.sin_mezcla >> 3u) & 7u) | lados | limpio;
  }
  @normal
  let pinta = pintadas[f.x];
  @finA
  let base = Toca(pinta.color, pinta.metal, pinta.aspereza, 0.0);
  var t = base;
  @si
  // `gana` es la aspereza que suma el relieve lejano; lo que varía la pendiente va en `varia` sobre `eu` y `ev`.
  var gana = 0.0; var varia = vec3f(0.0); var eu = cara; var ev = cara;
  var luz_propia = pinta.luz;
  if ((pinta.m.clase == 6u || pinta.m.clase == 15u || pinta.m.clase == 16u) && veta) {
    let marco = en_reposo(f, p);
    let q = vuelve(marco, p - marco.o) - marco.centro; let local = vuelve(marco, n); let e = ejes(local);
    let paso = select(0.0, max(lejos * aj.punto * 0.8, 0.015), relieve && pinta.m.relieve > 0.0);
    var orbe: Orbe; var radio = 1.0;
    if (pinta.m.clase == 16u) { orbe = orbe_en(pinta.m.n1, bitcast<f32>(marco.n4)); radio = bitcast<f32>(marco.n1); }
    let g = globo(pinta.m, orbe, base, q, radio, e.a, e.b, paso, astro_de(marco, q, n, d, lejos));
    t = g.t;
    if (pinta.m.clase == 16u) { luz_propia += g.luz * pinta.m.desgaste; }
    if (paso > 0.0) { n = gira(marco, normalize(local - e.a * clamp((g.hu - t.alto) / paso, -1.5, 1.5) - e.b * clamp((g.hv - t.alto) / paso, -1.5, 1.5))); }
  } else
  @fin
  if (pinta.m.clase != 0u@si && pinta.m.clase != VIDRIO @fin && veta) {
    @si let marco = en_reposo(f, p); @no let marco = marcos[f.y]; @fin
    var q = vuelve(marco, p - marco.o);
    let canto =@dib con_bisel( @fin clamp((1.0 - max(dot(n, na), max(dot(n, nb), dot(n, nc)))) * 9.0, 0.0, 1.0)@dib , filo_de(grupo, f.id, junto)) @fin;
    let local = vuelve(marco, n);
    if (pinta.m.clase == 9u @si || pinta.m.clase == 7u || pinta.m.clase == 14u @fin) { q -= marco.centro; }
    @si
    // El material se mira en una sola vuelta: primero el punto y luego lo que hace falta para su pendiente. Así el programa lleva
    // una copia de cada material y se prepara antes. `n2` y `n3` de cada pieza son los puntos y la fuerza del relieve lejano.
    let e = ejes(local); let arriba = vuelve(marco, vec3f(0.0, 0.0, 1.0)); let hay = relieve && pinta.m.relieve > 0.0;
    let ancho = lejos * aj.punto; var pasa = 0.0; var paso = max(ancho * 0.8, FINO); var veces = select(1u, 3u, hay);
    var dx = vec2f(0.0, 0.0); var dy = vec2f(0.0, 0.0); var giro = 0.0;
    if (hay && marco.n2 != 0u) { pasa = bitcast<f32>(marco.n3) * escalar(0.02, 0.08, ancho); }
)
#ifdef RAPIDA
TEXTO(
    // Con relieve lejano la vuelta cero solo pinta. Cada punto de la
    // huella aporta una pendiente, calculada en una o tres vueltas.
    let juntas = hay && deriva(pinta.m);
    let por_punto = select(3u, 1u, juntas);
    if (juntas) { veces = 1u; }
    if (pasa > 0.0) {
      paso = FINO; veces = 1u + marco.n2 * por_punto; giro = par(h, dado, 1100u).x;
      let va = vuelve(marco, d); let mira = ejes(va);
      var rayo = vec3f(dot(va, e.a), dot(va, e.b), dot(va, local));
      if (abs(rayo.z) < 0.08) { rayo.z = select(0.08, -0.08, rayo.z < 0.0); }
      dx = proyectar(rayo, vec3f(dot(mira.a, e.a), dot(mira.a, e.b), dot(mira.a, local)) * ancho);
      dy = proyectar(rayo, vec3f(dot(mira.b, e.a), dot(mira.b, e.b), dot(mira.b, local)) * ancho);
    }
    var r = Varia(vec2f(0.0, 0.0), 0.0, 0.0, 0.0); var lugar = q; var alto = 0.0; var hu = 0.0;
    for (var vuelta = 0u; vuelta < veces; vuelta++) {
      var i = 0u; var cual = vuelta;
      if (pasa > 0.0 && vuelta > 0u) {
        i = (vuelta - 1u) / por_punto; cual = vuelta - 1u - i * por_punto;
        if (cual == 0u) {
          let sale = sqrt(-2.0 * log(max(1.0 - (f32(i) + par(h, dado, 1101u + i).x) / f32(marco.n2), 1.0e-9))) * 0.2886751345948129;
          let g = 2.0 * PI * (giro + f32(i) * 0.6180339887498949);
          let corre = (dx * cos(g) + dy * sin(g)) * sale;
          lugar = q + e.a * corre.x + e.b * corre.y;
        }
      }
)
#ifdef IMAGEN
TEXTO(
      // Una sola copia de la receta: da su color, su altura y, si va junta, su pendiente.
      var rg = TocaGrad(base, vec3f(0.0)); let receta = pinta.m.clase == 22u;
      if (receta) {
        var aqui = lugar;
        if (cual == 1u) { aqui += e.a * paso; }
        if (cual == 2u) { aqui += e.b * paso; }
        rg = receta_en(pinta.m, aqui, local, n.z, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, vuelta > 0u, juntas && (pasa == 0.0 || vuelta > 0u), e.a, e.b);
        rg.t = termina_materia(pinta.m, rg.t, aqui, n.z, canto, vuelta > 0u);
      }
      var va = vec2f(0.0);
      if (receta && juntas && (pasa == 0.0 || vuelta > 0u)) {
        if (vuelta == 0u) { t = rg.t; }
        va = clamp(rg.grad.xy * pinta.m.relieve, vec2f(-1.5), vec2f(1.5));
      } else if (juntas && (pasa == 0.0 || vuelta > 0u)) {
)
#else
TEXTO(
      var va = vec2f(0.0);
      if (juntas && (pasa == 0.0 || vuelta > 0u)) {
)
#endif
TEXTO(
        let tg = en_grad(pinta.m, base, lugar, local, n.z, canto, vuelta > 0u);
        if (vuelta == 0u) { t = tg.t; }
        va = vec2f(clamp(dot(tg.grad, e.a), -1.5, 1.5), clamp(dot(tg.grad, e.b), -1.5, 1.5));
      } else {
        var aqui = lugar;
        if (cual == 1u) { aqui += e.a * paso; }
        if (cual == 2u) { aqui += e.b * paso; }
        var x = base;
        if (pinta.m.clase == 14u) { x = historia(pinta.m, aqui, local, arriba, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, 0.0); }
)
#ifdef IMAGEN
TEXTO(
        else if (receta) { x = rg.t; }
)
#endif
TEXTO(
        else if (pinta.m.clase == 18u || pinta.m.clase == 19u) {
          let suelo_base = suelo(pinta.m, aqui, local, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0);
          x = termina_materia(pinta.m, suelo_base, aqui, n.z, canto, vuelta > 0u);
        } else if ((pinta.m.clase == 1u || pinta.m.clase == 5u) && (pinta.m.n1 & 16u) != 0u) {
          x = dibujo_en(pinta.m, base, aqui, local, n.z, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, vuelta > 0u);
        } else { x = en_ancho(pinta.m, base, aqui, local, n.z, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, vuelta > 0u); }
        if (vuelta == 0u) { t = x; }
        if (cual == 0u) { alto = x.alto; continue; }
        if (cual == 1u) { hu = clamp((x.alto - alto) / paso, -1.5, 1.5); continue; }
        va = vec2f(hu, clamp((x.alto - alto) / paso, -1.5, 1.5));
      }
      let antes = va - r.media; r.media += antes / f32(i + 1u);
      let queda = va - r.media;
      r.xx += antes.x * queda.x; r.xy += antes.x * queda.y; r.yy += antes.y * queda.y;
    }
)
#else
TEXTO(
    if (pasa > 0.0) {
      paso = FINO; veces = 1u + marco.n2 * 3u; giro = par(h, dado, 1100u).x;
      let va = vuelve(marco, d); let mira = ejes(va);
      var rayo = vec3f(dot(va, e.a), dot(va, e.b), dot(va, local));
      if (abs(rayo.z) < 0.08) { rayo.z = select(0.08, -0.08, rayo.z < 0.0); }
      dx = proyectar(rayo, vec3f(dot(mira.a, e.a), dot(mira.a, e.b), dot(mira.a, local)) * ancho);
      dy = proyectar(rayo, vec3f(dot(mira.b, e.a), dot(mira.b, e.b), dot(mira.b, local)) * ancho);
    }
    var r = Varia(vec2f(0.0, 0.0), 0.0, 0.0, 0.0); var lugar = q; var alto = 0.0; var hu = 0.0;
    for (var vuelta = 0u; vuelta < veces; vuelta++) {
      var i = 0u; var cual = vuelta;
      if (pasa > 0.0 && vuelta > 0u) {
        i = (vuelta - 1u) / 3u; cual = vuelta - 1u - i * 3u;
        if (cual == 0u) {
          let sale = sqrt(-2.0 * log(max(1.0 - (f32(i) + par(h, dado, 1101u + i).x) / f32(marco.n2), 1.0e-9))) * 0.2886751345948129;
          let g = 2.0 * PI * (giro + f32(i) * 0.6180339887498949);
          let corre = (dx * cos(g) + dy * sin(g)) * sale;
          lugar = q + e.a * corre.x + e.b * corre.y;
        }
      }
      var aqui = lugar;
      if (cual == 1u) { aqui += e.a * paso; }
      if (cual == 2u) { aqui += e.b * paso; }
      var x = base;
      if (pinta.m.clase == 14u) { x = historia(pinta.m, aqui, local, arriba, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, 0.0); }
      else if (pinta.m.clase == 18u || pinta.m.clase == 19u) {
        let suelo_base = suelo(pinta.m, aqui, local, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0);
        x = termina_materia(pinta.m, suelo_base, aqui, n.z, canto, vuelta > 0u);
      } else if ((pinta.m.clase == 1u || pinta.m.clase == 5u) && (pinta.m.n1 & 16u) != 0u) {
        x = dibujo_en(pinta.m, base, aqui, local, n.z, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, vuelta > 0u);
      } else { x = en_ancho(pinta.m, base, aqui, local, n.z, canto, select(ancho, 0.0, pasa > 0.0 && vuelta > 0u), pasa > 0.0, vuelta > 0u); }
      if (vuelta == 0u) { t = x; }
      if (cual == 0u) { alto = x.alto; }
      if (cual == 1u) { hu = clamp((x.alto - alto) / paso, -1.5, 1.5); }
      if (cual == 2u) {
        let va = vec2f(hu, clamp((x.alto - alto) / paso, -1.5, 1.5));
        let antes = va - r.media; r.media += antes / f32(i + 1u);
        let queda = va - r.media;
        r.xx += antes.x * queda.x; r.xy += antes.x * queda.y; r.yy += antes.y * queda.y;
      }
    }
)
#endif
TEXTO(
    if (hay) { n = gira(marco, normalize(local - e.a * r.media.x - e.b * r.media.y)); }
    if (pasa > 0.0) {
      varia = vec3f(r.xx, r.xy, r.yy) * (pasa / f32(marco.n2)); eu = gira(marco, e.a); ev = gira(marco, e.b);
      let propia = max(t.aspereza, 0.045);
      t.aspereza = ensanchar(propia, varia); gana = t.aspereza - propia;
    }
    @medio
    let ancho = lejos * aj.punto;
    let paso = max(ancho * 0.8, 0.015);
    let e = ejes(local);
    let hay = relieve && pinta.m.relieve > 0.0;
    let nuevo = (pinta.m.clase == 1u || pinta.m.clase == 5u) && (pinta.m.n1 & 16u) != 0u;
    var hu = 0.0;
    // Una sola copia de cada material para el punto y las dos alturas.
    for (var vuelta = 0u; vuelta < select(1u, 3u, hay); vuelta++) {
      var aqui = q;
      if (vuelta == 1u) { aqui += e.a * paso; }
      if (vuelta == 2u) { aqui += e.b * paso; }
      var x = base;
      if (nuevo) { x = dibujo_en(pinta.m, base, aqui, local, n.z, canto, ancho, false, vuelta > 0u); }
      else { x = en_ancho(pinta.m, base, aqui, local, n.z, canto, ancho, false, vuelta > 0u); }
      if (vuelta == 0u) { t = x; }
      if (vuelta == 1u) { hu = clamp((x.alto - t.alto) / paso, -1.5, 1.5); }
      if (vuelta == 2u) {
        let hv = clamp((x.alto - t.alto) / paso, -1.5, 1.5);
        n = gira(marco, normalize(local - e.a * hu - e.b * hv));
      }
    }
    @base
    t = en_ancho(pinta.m, base, q, local, n.z, canto, lejos * aj.punto, false, false);
)
#if ESCENA < 2
TEXTO(
    if (relieve && pinta.m.relieve > 0.0) {
      let paso = max(lejos * aj.punto * 0.8, 0.015);
      let e = ejes(local);
      let hu = en_ancho(pinta.m, base, q + e.a * paso, local, n.z, canto, lejos * aj.punto, false, true).alto;
      let hv = en_ancho(pinta.m, base, q + e.b * paso, local, n.z, canto, lejos * aj.punto, false, true).alto;
      let du = clamp((hu - t.alto) / paso, -1.5, 1.5); let dv = clamp((hv - t.alto) / paso, -1.5, 1.5);
      n = gira(marco, normalize(local - e.a * du - e.b * dv));
    }
)
#endif
TEXTO(
    @fin
  }
)
#else
TEXTO(
  // Sólo los últimos 32 bytes de Pintada. La tabla conserva su paso de 112.
  let t = Toca(pintadas[f.x].color, pintadas[f.x].metal, pintadas[f.x].aspereza, 0.0);
)
#endif
#ifdef IMAGEN
TEXTO(
  // La aspereza y el metal por imagen mandan sobre el material; el relieve se suma y el color tiñe. Igual que `Plato.vestir`.
  let original = normalize(na * (1.0 - wb - wc) + nb * wb + nc * wc);
  let dice = im_lectura(f, p, original, suya, tinta, relieve);
  if (dice.metal >= 0.0) { t.metal = dice.metal; }
  if (dice.aspereza >= 0.0) {
    if (gana > 0.0) { let de_imagen = max(dice.aspereza, 0.045); t.aspereza = ensanchar(de_imagen, varia); gana = t.aspereza - de_imagen; }
    else { t.aspereza = dice.aspereza; }
  }
  if (dice.hay && relieve) {
    if (dot(dice.normal, dice.normal) > 0.0) { n = im_reorientar(original, n, dice); }
    let sobre = dot(n, cara);
    if (sobre < 0.02) { n = normalize(n + cara * (0.02 - sobre)); }
    if (dice.largo < 1.0) {
      let perdida_imagen = 1.0 - dice.largo; let antes = max(t.aspereza, 0.045);
      t.aspereza = ensanchar(antes, vec3f(perdida_imagen, 0.0, perdida_imagen)); gana += t.aspereza - antes;
      if (varia.x + varia.z == 0.0) { let lados = ejes(original); eu = lados.a; ev = lados.b; }
      varia += vec3f(perdida_imagen, 0.0, perdida_imagen);
    }
  }
  if (dice.hay) {
    t.color *= dice.color; luz_propia *= dice.color;
    if (dice.con_color) { t.color = clamp(t.color, vec3f(0.0), vec3f(1.0)); }
  }
)
#endif
TEXTO(
  let de_frente = -dot(n, d);
  if (de_frente < 0.02) { n = normalize(n - d * (0.02 - de_frente)); }
)
#if ESCENA < 3
TEXTO(
  @amplio
  // El cielo y la niebla usan sus propias sales.
  base_sal = vec2u(0u);
  @finA
  return Choque(p, cara, n, t, @si luz_propia, pinta.m.clase, f.y, gana, varia, eu, ev @no pinta.luz @fin );
)
#else
TEXTO(
  return Choque(p, cara, n, t, pintadas[f.x].luz);
)
#endif
TEXTO(
}
)
#ifdef IMAGEN
#include "capas.inc"
#endif
TEXTO(

@si
// El brillo de una pieza va al final de `pintadas`, con otros nombres: `clase` es cuál (1 cepillado, 2 raso, 3 tela, 4 cera), `u` el eje,
// `v` el tono, `otro.x` el tinte de la pelusa, `w` el alcance, `escala` el hilo, `semilla` si da vuelta, `relieve` la fuerza, `desgaste` la parte y `polvo` el barniz.
fn lustre_de(m: Hecha, marco: Marco, c: Choque) -> Lustre {
  let n = c.n; let p = c.p; let t = c.t;
  var hilo = m.u;
  if (m.semilla != 0u) { hilo = cross(m.u, vuelve(marco, p - marco.o) - marco.centro); }
  hilo = gira(marco, hilo);
  var x = hilo - n * dot(hilo, n);
  if (length(x) > 0.0001) { x = normalize(x); } else { x = ejes(n).a; }
  let r = max(t.aspereza - c.gana, 0.045); let k = sqrt(sqrt(1.0 - 0.96 * m.escala)); let y = cross(n, x);
  let rx = abierta(r * k, c.varia, dot(x, c.eu), dot(x, c.ev)); let ry = abierta(min(r / k, 1.0), c.varia, dot(y, c.eu), dot(y, c.ev));
  let color = clamp(t.color, vec3f(0.0), vec3f(1.0));
  var b = Lustre(x, m.relieve, y, m.desgaste, m.v, 0.0, color, m.polvo, vec3f(0.0), 0u, anchos_de(rx, ry), select(0u, 1u, pide_muestreo(4096u)));
  // Donde asoma pintura u óxido no hay metal que cepillar.
  if (m.clase == 1u) { b.con = m.relieve * clamp(t.metal, 0.0, 1.0); b.parte = 1.0; b.f0 = color; b.color = vec3f(0.0); b.espejo = 1u; }
  if (m.clase == 3u) {
    b.parte = 0.0; b.pelo = m.desgaste; b.tono = m.v;
    if (m.otro.x > 0.0) {
      let mayor = max(t.color.x, max(t.color.y, t.color.z));
      if (mayor > 0.0) { b.tono = mix(m.v, m.v * (t.color / mayor), m.otro.x); }
    }
  }
  return b;
}
fn dentro_de(b: Lustre, n: vec3f, d: vec3f) -> vec3f { return vec3f(dot(d, b.x), dot(d, b.y), dot(d, n)); }
fn manda_piel(b: Lustre, s: Superficie, hacia: vec3f, parte: f32) -> Manda {
  if (b.con == 0.0) { return manda(s, hacia, parte); }
  if (dot(s.n, hacia) <= 0.0) { return Manda(vec3f(0.0), 0.0, vec3f(0.0)); }
  let suyo = lustre_manda(b, dentro_de(b, s.n, s.v), dentro_de(b, s.n, hacia));
  var luz = suyo.luz;
  if (b.espejo != 0u && b.barniz < 0.0 && pide_muestreo(32u)) {
    luz += luz * b.f0 * falta_de((perdida(b.anchos.x, s.nv, false) + perdida(b.anchos.y, s.nv, false)) * 0.5, 1.05);
  }
  var m = Manda(vec3f(0.0), 0.0, vec3f(0.0));
  if (b.con < 1.0) { m = manda(s, hacia, parte); }
  let resto = 1.0 - b.con;
  m = Manda(m.mate * resto, m.seguido * resto + suyo.seguido * b.con, m.reflejo * resto);
  if (b.espejo != 0u) { m.reflejo += luz * b.con; } else { m.mate += luz * b.con; }
  return m;
}
@fin

struct Prueba { mira: vec3f, hasta: f32, tono: vec3f, peso: f32 }
struct Camino { luz: vec3f, lejos: f32, color: vec3f, mira: vec3f, pieza: u32, reflejada: u32, objeto: vec3f }
)
#ifdef BREVE
TEXTO(
// aj.n0 es el umbral de la ruleta. Ocupa el lugar de las estrellas, que solo lleva el programa completo. La compensación va después del tope
// y antes de sumar. Los múltiplos de 1/256 son exactos en los 24 bits de par.
fn sombra(p: vec3f, x: Prueba, aporte: vec3f, h: vec2u, k: u32, indice: u32, principal: bool) -> vec3f {
  var prob = 1.0;
  if (aj.n0 > 0.0) {
    let pico = max(abs(aporte.x), max(abs(aporte.y), abs(aporte.z)));
    if (pico == 0.0) { return vec3f(0.0); }
    if (pico < aj.n0) {
      prob = max(1.0, ceil(256.0 * pico / aj.n0)) / 256.0;
      let azar = par(h, k, indice + 4u);
      // La principal sólo se prueba en b=0, donde no se usa azar.x para terminar.
      if (select(azar.y, azar.x, principal) >= prob) {
)
#ifdef CONTAR
TEXTO(
        conteo[3]++;
)
#endif
TEXTO(
        return vec3f(0.0);
      }
    }
  }
  if (!libre(p, x.mira, x.hasta)) { return vec3f(0.0); }
  return aporte / prob;
}
// Recalcular sólo si sale otra que la última candidata. El orden de las restas importa.
fn probar(i: u32, p: vec3f, azar: vec2f, c: Choque, sup: Superficie, parte: f32, paso: vec3f, mezcla: bool, mate: bool) -> Prueba {
)
#ifdef CONTAR
TEXTO(
  conteo[4]++;
)
#endif
TEXTO(
  let l = lamparas[i];
  let x = desde_luz(l, p, azar);
  if (dot(c.n, x.mira) <= 0.0 || dot(c.cara, x.mira) <= 0.0 || brillo(x.tono) <= 0.0) {
    return Prueba(x.mira, x.largo, vec3f(0.0), 0.0);
  }
  let sale = manda(sup, x.mira, parte);
  var llega = paso * (sale.mate + sale.reflejo) * x.tono;
  if (mezcla) { llega *= peso_lampara(l, p, sale.seguido, mate, false); }
  return Prueba(x.mira, x.largo, llega, brillo(llega));
}
)
#else
TEXTO(
@amplio
// Se prueban los cruces al conocer el siguiente choque.
struct Reflejo { tono: vec3f, seguido: f32, sigue: f32, mate: bool }
// Las muchas lámparas y las caras que alumbran: la cuenta es la de `trazo/cercana.blood` y la lista la arma `cercanas_planas`.
// En `lamparas[aj.luces]` va dónde empiezan los nudos, dónde las caras, cuántas caras y, en `radio`, cuántas lámparas.
struct Cercana { mira: vec3f, hasta: f32, tono: vec3f, densidad: f32, cara: bool, cual: u32 }
var<private> pila_luz: array<u32, 32>;
var<private> tocadas: array<u32, 16>;
fn hay_cercanas() -> bool { return (aj.sin_mezcla & 67108864u) != 0u; }
fn caras_luz() -> u32 { return u32(lamparas[aj.luces].lugar.z); }
fn eje_junto(k: u32) -> vec3f {
  let x = f32(k & 4095u) / 2047.0 - 1.0; let y = f32(k >> 12u) / 2047.0 - 1.0; let z = 1.0 - abs(x) - abs(y);
  if (z < 0.0) { return normalize(vec3f((1.0 - abs(y)) * select(1.0, -1.0, x < 0.0), (1.0 - abs(x)) * select(1.0, -1.0, y < 0.0), z)); }
  return normalize(vec3f(x, y, z));
}
fn seno_luz(c: f32) -> f32 { return sqrt(max(0.0, 1.0 - c * c)); }
fn cos_menos(ca: f32, sa: f32, cb: f32, sb: f32) -> f32 { if (ca >= cb) { return 1.0; } return ca * cb + sa * sb; }
fn aporte_foco(centro: vec3f, radio: f32, eje: u32, abre: f32, fuerza: f32, p: vec3f, n: vec3f) -> f32 {
  if (!(fuerza > 0.0)) { return 0.0; }
  if (radio < 0.0) {
    if (!(dot(n, n) > 0.0)) { return fuerza; }
    let c = clamp(dot(n, eje_junto(eje)), -1.0, 1.0);
    return fuerza * max(0.0, cos_menos(c, seno_luz(c), abre, seno_luz(abre)));
  }
  let va = centro - p; let d2 = dot(va, va); let r2 = max(radio * radio, 0.000001);
  if (d2 <= r2) { return fuerza / r2; }
  let mira = va / sqrt(d2); let cu = sqrt(1.0 - r2 / d2); let su = sqrt(r2 / d2);
  var recibe = 1.0;
  if (dot(n, n) > 0.0) {
    let c = clamp(dot(n, mira), -1.0, 1.0);
    recibe = cos_menos(c, seno_luz(c), cu, su);
    if (recibe <= 0.0) { return 0.0; }
  }
  var manda_foco = 1.0;
  if (abre > -1.0) {
    let c = clamp(-dot(eje_junto(eje), mira), -1.0, 1.0);
    let fuera = cos_menos(c, seno_luz(c), abre, seno_luz(abre));
    manda_foco = max(0.1, cos_menos(fuera, seno_luz(fuera), cu, su));
  }
  return fuerza * manda_foco * recibe / d2;
}
fn aportes_nudo(x: Lampara, p: vec3f, n: vec3f) -> vec2f {
  return vec2f(aporte_foco(x.lugar, x.radio, x.sol, x.hacia.x, x.hacia.y, p, n), aporte_foco(x.tono, x.fuera, u32(x.ancho), x.hacia.z, x.dentro, p, n));
}
// Una luz y un punto de ella. Con `densidad` cero no hay ninguna. Con `rama` 1 o 2, solo de ese lado de la primera división.
fn cercana(p: vec3f, n: vec3f, elige: f32, azar: vec2f, rama: u32) -> Cercana {
  var s = Cercana(vec3f(0.0), 0.0, vec3f(0.0), 0.0, false, 0u);
  let va_en = lamparas[aj.luces]; var k = 0u; var u = elige; var sale = 1.0; var luz = NADA;
  for (var i = 0u; i < 32u; i++) {
    let x = lamparas[u32(va_en.lugar.x) + k]; var a = aportes_nudo(x, p, n);
    if (i == 0u && rama == 1u) { a.y = 0.0; }
    if (i == 0u && rama == 2u) { a.x = 0.0; }
    let total = a.x + a.y;
    if (!(total > 0.0)) { return s; }
    let parte = a.x / total; var sigue = x.alto;
    if (u < parte) { u = u / parte; sale *= parte; } else { u = min((u - parte) / (1.0 - parte), 0.99999994); sale *= 1.0 - parte; sigue = x.vuelta; }
    if (sigue < 0.0) { luz = u32(-1.0 - sigue); break; }
    k = u32(sigue);
  }
  if (luz == NADA || !(sale > 0.0)) { return s; }
  let cuantas = u32(va_en.lugar.z);
  if (luz >= cuantas) {
    s.cual = aj.luces + 1u + luz - cuantas;
    let x = desde_luz(lamparas[s.cual], p, azar);
    s.mira = x.mira; s.hasta = x.largo; s.tono = x.tono / sale; s.densidad = 1.0;
    return s;
  }
  let c = lamparas[u32(va_en.lugar.y) + luz];
  let r = sqrt(azar.x); let va = c.lugar - p + c.hacia * (r * (1.0 - azar.y)) + c.tono * (r * azar.y);
  let hasta = length(va);
  if (!(hasta > 0.0)) { return s; }
  s.mira = va / hasta; s.hasta = hasta; s.cara = true; s.cual = u32(va_en.lugar.y) + luz;
  let visto = abs(dot(cross(c.hacia, c.tono), s.mira));
  if (!(visto > 0.0)) { return s; }
  s.densidad = sale * 2.0 * hasta * hasta / visto;
  s.tono = vec3f(c.radio, c.dentro, c.fuera) / (PI * s.densidad);
  return s;
}
)
#ifdef IMAGEN
TEXTO(
// La luz de una cara con imagen o capas se lee en el punto elegido. El rayo corto dice en qué lugar quedó esa cara.
fn luz_de_cara(x: Cercana, p: vec3f, ancho: f32) -> vec3f {
  let c = lamparas[x.cual];
  if (!x.cara || c.vuelta == 0.0) { return vec3f(1.0); }
  let e = 4.0 * margen(p + x.mira * x.hasta);
  let golpe = elegir(Rayo(p, max(0.0, x.hasta - e), x.mira, x.hasta + e));
  if (golpe.id != u32(c.ancho) + u32(c.alto) * 1048576u) { return vec3f(0.0); }
  let antes = huella; huella = ancho;
  let luz = luz_en(golpe.k, p, x.mira, golpe.t);
  huella = antes;
  return luz;
}
)
#endif
TEXTO(
// El lugar de la cara `id` entre las que alumbran.
fn lugar_cara(id: u32) -> u32 {
  let primera = u32(lamparas[aj.luces].lugar.y); var desde = 0u; var hasta = caras_luz();
  for (var i = 0u; i < 32u; i++) {
    if (desde >= hasta) { break; }
    let m = (desde + hasta) / 2u; let c = lamparas[primera + m]; let t = u32(c.ancho) + u32(c.alto) * 1048576u;
    if (t == id) { return primera + m; }
    if (t < id) { desde = m + 1u; } else { hasta = m; }
  }
  return NADA;
}
// Con qué densidad `cercana` habría salido hacia ese punto de la cara.
fn densidad_cara(cual: u32, p: vec3f, n: vec3f, d: vec3f, lejos: f32, partida: bool) -> f32 {
  let c = lamparas[cual]; let visto = abs(dot(cross(c.hacia, c.tono), d)); var huella = c.sol;
  if (!(visto > 0.0)) { return 0.0; }
  let nudos = u32(lamparas[aj.luces].lugar.x); var k = 0u; var sale = 1.0;
  for (var i = 0u; i < 32u; i++) {
    let x = lamparas[nudos + k]; let a = aportes_nudo(x, p, n);
    var suya = a.x; var sigue = x.alto;
    if ((huella & 1u) != 0u) { suya = a.y; sigue = x.vuelta; }
    if (!(suya > 0.0)) { return 0.0; }
    if (i > 0u || !partida) { sale *= suya / (a.x + a.y); }
    if (sigue < 0.0) { break; }
    huella = huella >> 1u; k = u32(sigue);
  }
  return sale * 2.0 * lejos * lejos / visto;
}
fn toca_foco(centro: vec3f, radio: f32, eje: u32, abre: f32, fuerza: f32, p: vec3f, d: vec3f) -> bool {
  if (!(fuerza > 0.0)) { return false; }
  if (radio < 0.0) { return dot(d, eje_junto(eje)) >= abre; }
  let va = centro - p; let d2 = dot(va, va); let r2 = radio * radio * 1.00001 + 0.000001; let k = dot(va, d);
  return d2 <= r2 || (k > 0.0 && d2 - k * k <= r2);
}
// Las lámparas del árbol cuya bola cruza el rayo, hasta 16.
fn juntar_cruces(p: vec3f, d: vec3f) -> u32 {
  let va_en = lamparas[aj.luces];
  if (!(va_en.radio > 0.0)) { return 0u; }
  var van = 0u; var alto = 1u; pila_luz[0] = 0u;
  for (var i = 0u; i < 65536u; i++) {
    if (alto == 0u || van >= 16u) { break; }
    alto--;
    let x = lamparas[u32(va_en.lugar.x) + pila_luz[alto]];
    for (var lado = 0u; lado < 2u; lado++) {
      var si = false; var sigue = x.alto;
      if (lado == 0u) { si = toca_foco(x.lugar, x.radio, x.sol, x.hacia.x, x.hacia.y, p, d); } else { si = toca_foco(x.tono, x.fuera, u32(x.ancho), x.hacia.z, x.dentro, p, d); sigue = x.vuelta; }
      if (!si) { continue; }
      if (sigue >= 0.0) { if (alto < 32u) { pila_luz[alto] = u32(sigue); alto++; } }
      else {
        let luz = -1.0 - sigue;
        if (luz >= va_en.lugar.z && van < 16u) { tocadas[van] = aj.luces + 1u + u32(luz - va_en.lugar.z); van++; }
      }
    }
  }
  return van;
}
@normal
var<private> pruebas: array<Prueba, 8>;
var<private> cruzadas: array<Prueba, 8>;
@finA
)
#endif
TEXTO(
fn topar(c: vec3f) -> vec3f { let m = max(c.x, max(c.y, c.z)); if (m > aj.tope) { return c * (aj.tope / m); } return c; }
fn aporta(c: vec3f, b: u32) -> vec3f { if (b == 0u) { return c; } return topar(c); }
)
#ifndef SIN_PAREJAS
TEXTO(
// Misma permutación que pareja en trazador.blood. Las pruebas tapadas también cuentan.
fn pareja(q: vec2f) -> vec2f {
  return vec2f(select(1.0 - q.x, 0.0, q.x == 0.0), select(q.y - 0.5, q.y + 0.5, q.y < 0.5));
}
fn otra_luz(l: Lampara, p: vec3f, cara: vec3f, sup: Superficie, paso: vec3f, azar: vec2f) -> vec3f {
  let x = desde_luz(l, p, pareja(azar));
  if (dot(sup.n, x.mira) <= 0.0 || dot(cara, x.mira) <= 0.0 || brillo(x.tono) <= 0.0 @si @no || !libre(p, x.mira, x.largo) @fin ) { return vec3f(0.0); }
  @si
  let pasa = llega_luz(p, x.mira, x.largo);
  if (brillo(pasa) <= 0.0) { return vec3f(0.0); }
  @fin
  let sale = manda(sup, x.mira, 1.0);
  return topar(paso * (sale.mate + sale.reflejo) * x.tono * peso_lampara(l, p, sale.seguido, false, false) @si * pasa @fin );
}
fn otro_cruce(l: Lampara, p: vec3f, cara: vec3f, sup: Superficie, paso: vec3f, rumbo: vec3f, corta: f32) -> vec3f {
  if (dot(sup.n, rumbo) <= 0.0 || dot(cara, rumbo) <= 0.0) { return vec3f(0.0); }
  let distancia = cruza(l, p, rumbo);
  if (distancia < 0.0) { return vec3f(0.0); }
  let sale = manda(sup, rumbo, 1.0);
  if (!(sale.seguido > 0.0)) { return vec3f(0.0); }
  let factor = paso * (sale.mate + sale.reflejo);
  let peso = factor / sale.seguido;
  let sigue = clamp(4.0 * max(peso.x, max(peso.y, peso.z)), 0.05, 1.0);
  if (corta > sigue @si @no || !libre(p, rumbo, distancia) @fin ) { return vec3f(0.0); }
  @si
  let pasa = llega_luz(p, rumbo, distancia);
  if (brillo(pasa) <= 0.0) { return vec3f(0.0); }
  @fin
  let centro = length(l.lugar - p);
  let tono = factor * manda_luz(l, rumbo, centro, ancho_luz(l, p, centro)) * peso_lampara(l, p, sale.seguido, false, true);
  return topar(tono / sigue @si * pasa @fin );
}
)
#endif
TEXTO(
fn par_azul(punto: vec2u, muestra: u32, cual: u32, tabla_par: vec2u) -> vec2f {
  @amplio
  if (suelto) { return par(punto, muestra, cual); }
  @finA
  var m = muestra;
  if (cual < 8u) {
    let w = select(tabla_par.y, tabla_par.x, cual < 4u);
    m = muestra ^ ((w >> ((cual & 3u) * 8u)) & 255u);
  }
  return par(punto, m, cual);
}

)
#ifdef HUMO
TEXTO(
// `t` es la distancia al primer choque, o -1. `queda` es la fracción que pasa.
struct Cruce { t: f32, queda: f32 }
// Woodcock. Con `razon` nada choca: cada intento quita su parte de la luz.
fn cruzar(m: Medio, o: vec3f, d: vec3f, hasta: f32, azar: vec2u, razon: bool) -> Cruce {
  let r = recorte(m, o, d, hasta);
  if (r.a >= r.b) { return Cruce(-1.0, 1.0); }
  var h = azar; var t = r.a; var queda = 1.0;
  for (var vuelta = 0u; vuelta < 256u; vuelta++) {
    h = sigue_azar(h); let u = dos(h);
    t += vuelo_libre(u.x) / m.tope;
    if (t >= r.b) { return Cruce(-1.0, queda); }
    let x = espesura(m, o + d * t);
    if (razon) {
      queda *= max(0.0, 1.0 - x / m.tope);
      if (queda < 0.1) {
        if (u.y * 0.1 >= queda) { return Cruce(t, 0.0); }
        queda = 0.1;
      }
    } else if (u.y * m.tope < x) { return Cruce(t, 0.0); }
  }
  // Si hubo muchos intentos vacíos, lo que falta se recorre paso a paso.
  let donde = alcanza(m, o, d, t, r.b, vuelo_libre(dos(sigue_azar(h)).x));
  if (donde < r.b) { return Cruce(donde, 0.0); }
  return Cruce(-1.0, queda);
}
// Tras el aire de los planetas, dos o tres marcos por volumen. Los escribe `medios_planos`.
fn primer_medio() -> u32 { return aj.primer_aire + aj.aires; }
fn cuantos_medios() -> u32 { return marcos[primer_medio() + 1u].n4; }
fn medio_de(i: u32) -> Medio {
  let tres = (marcos[primer_medio()].n0 & 1024u) != 0u;
  let k = primer_medio() + i * select(2u, 3u, tres);
  let a = marcos[k]; let b = marcos[k + 1u];
  var m = Medio(a.x, a.y, a.z, a.o, a.centro, a.n0 & 3u, (a.n0 >> 2u) & 7u, (a.n0 >> 5u) & 15u, vec2u(a.n1, a.n2),
    bitcast<f32>(a.n3), bitcast<f32>(a.n4), bitcast<f32>(b.n1), bitcast<f32>(b.n3), bitcast<f32>(b.n2), b.centro.x, b.z, b.o, b.x, b.y, bitcast<f32>(b.n0),
    vec3f(0.0), vec3f(0.0), vec3f(0.0), vec2f(0.0));
  if (tres) {
    let c = marcos[k + 2u];
    m.denso = c.x; m.luz_densa = c.y; m.curva = c.z; m.ventana = c.o.xy;
  }
  return m;
}
// Un azar propio de este tramo: sale de dónde empieza y hacia dónde va, así que no gasta los números de los demás.
fn de_rayo(p: vec3f, d: vec3f, sal: u32) -> vec2u {
  var h = revolver(vec2u(bitcast<u32>(p.x), bitcast<u32>(p.y)) ^ sal_de(sal));
  h = revolver(h ^ vec2u(bitcast<u32>(p.z), bitcast<u32>(d.x)));
  return revolver(h ^ vec2u(bitcast<u32>(d.y), bitcast<u32>(d.z)));
}
// Lo primero que toca el rayo en el aire; `t` es menor que 0 si nada.
struct EnAire { t: f32, cual: u32 }
fn choca_en_aire(o: vec3f, d: vec3f, lejos: f32) -> EnAire {
  var sale = EnAire(-1.0, 0u); var hasta = lejos;
  let n = cuantos_medios();
  for (var vuelta = 0u; vuelta < n; vuelta++) {
    let t = cruzar(medio_de(vuelta), o, d, hasta, de_rayo(o, d, vuelta + 1u), false).t;
    if (t >= 0.0) { hasta = t; sale = EnAire(t, vuelta); }
  }
  return sale;
}
// Qué parte de la luz de una lámpara llega a `p`. Sin el bit 9 cada volumen deja pasar todo o nada, como en el procesador.
fn deja(p: vec3f, hacia: vec3f, largo: f32) -> vec3f {
  var queda = llega_luz(p, hacia, largo);
  if (brillo(queda) <= 0.0) { return vec3f(0.0); }
  let n = cuantos_medios(); let razon = (marcos[primer_medio()].n0 & 512u) != 0u;
  for (var vuelta = 0u; vuelta < n; vuelta++) {
    queda *= cruzar(medio_de(vuelta), p, hacia, largo, de_rayo(p, hacia, vuelta + 7919u), razon).queda;
    if (brillo(queda) <= 0.0) { break; }
  }
  return queda;
}
// Fracción que pasa, en 12 tramos y sin azar: solo guía al limpiador.
fn velo_de_humo(o: vec3f, d: vec3f, hasta: f32) -> f32 {
  var suma = 0.0;
  let n = cuantos_medios();
  for (var vuelta = 0u; vuelta < n; vuelta++) {
    let m = medio_de(vuelta); let r = recorte(m, o, d, hasta);
    if (r.a >= r.b) { continue; }
    let paso = (r.b - r.a) / 12.0;
    for (var i = 0u; i < 12u; i++) { suma += espesura(m, o + d * (r.a + (f32(i) + 0.5) * paso)) * paso; }
  }
  return exp(-suma);
}
// La luz que recibe un punto del aire, ya multiplicada por `paso`.
fn dispersa(tono: vec3f, hacia: f32, p: vec3f, d: vec3f, paso: vec3f, azar: vec2f, elige_luz: f32, b: u32, h: vec2u, k: u32) -> vec3f {
  var luz_arbol = vec3f(0.0);
  if (hay_cercanas()) {
    let x = cercana(p, vec3f(0.0), par(h, k, 2400u + b).x, par(h, k, 2420u + b), 0u);
    if (x.densidad > 0.0 && brillo(x.tono) > 0.0 && (!x.cara || (b < (aj.rebotes & 31u) && despejada(p, x.mira, x.hasta)))) {
      let f = fase(hacia, dot(d, x.mira)); var pesa = 1.0;
      if (x.cara) { pesa = peso_cielo(x.densidad, f / PI); }
      luz_arbol = aporta(paso * tono * x.tono * (f * pesa), b) * deja(p, x.mira, x.hasta);
    }
  }
  // La segunda vuelta elige con el mismo número y en el mismo orden.
  var total = 0.0; var cae = 0.0; var elegida = Prueba(vec3f(0.0), 0.0, vec3f(0.0), 0.0);
  for (var vuelta = 0u; vuelta < 2u; vuelta++) {
    if (vuelta == 1u) {
      if (total <= 0.0000001) { return luz_arbol; }
      cae = elige_luz * total;
    }
    for (var i = 0u; i < aj.luces; i++) {
      let x = desde_luz(lamparas[i], p, azar);
      let llega = paso * tono * x.tono * fase(hacia, dot(d, x.mira)); let peso = brillo(llega);
      if (vuelta == 0u) { total += peso; }
      else if (peso > 0.0) {
        elegida = Prueba(x.mira, x.largo, llega, peso); cae -= peso;
        if (cae <= 0.0) { break; }
      }
    }
  }
  return luz_arbol + aporta(elegida.tono * (total / elegida.peso), b) * deja(p, elegida.mira, elegida.hasta);
}
fn rumbo_en_aire(g: f32, d: vec3f, azar: vec2f) -> vec3f {
  let a = 1.0 - g + 2.0 * g * azar.x;
  let c = clamp(2.0 * azar.x * (1.0 + g) * (1.0 + g) * (1.0 - g + g * azar.x) / (a * a) - 1.0, -1.0, 1.0);
  let s = sqrt(1.0 - c * c); let angulo = 2.0 * PI * azar.y; let e = ejes(d);
  return normalize(d * c + e.a * (s * cos(angulo)) + e.b * (s * sin(angulo)));
}
)
#endif
TEXTO(
fn camino(desde: vec3f, hacia: vec3f, h: vec2u, k: u32, azul_par: vec2u) -> Camino {
  var o = desde; var d = hacia; var luz = vec3f(0.0); var directa_lente = vec3f(0.0);
  var s = Camino(vec3f(0.0), 0.0, vec3f(1.0), -hacia, 0u, 0u, vec3f(0.0));
  var sigue_reflejo = false;
  // Los medios que llenan el punto donde va el camino. Al empezar son los de la cámara, que llegan tras el aire de los planetas.
  @si var medios = vec2u(0u); if (con_agua()) { let ojo = marcos[aj.primer_aire + aj.aires]; medios = vec2u(ojo.n0, ojo.n1); if (ojo.z.x > 0.0) { medios = pila_hasta(medios, aj.desde, desde); } } @fin
)
#ifdef IMAGEN
TEXTO(
  cono_ancho = 0.0; cono_abre = aj.punto;
)
#endif
#ifndef SIN_PAREJAS
TEXTO(
  var doble_cruce = false;
)
#endif
#ifdef BREVE
TEXTO(
  var paso = vec3f(1.0); var luce = vec3f(1.0); var espejo = true;
  var factor = vec3f(0.0); var dens = 0.0; var compensa = 1.0; var directo_antes = false;
)
#else
TEXTO(
  var paso = vec3f(1.0); var luce = vec3f(1.0); var espejo = true;
  @amplio
  var pdf_anterior = 0.0;
  var reflejo = Reflejo(vec3f(0.0), 0.0, 1.0, false);
  var pdf_cara = 0.0; var n_cara = vec3f(0.0); var recto = true; var partida = false;
  @normal
  var cuantas_cruza = 0u;
  @finA
)
#endif
TEXTO(
  let n = aj.luces;
  for (var b = 0u; b <= (aj.rebotes & 31u); b++) {
)
#ifdef CONTAR
TEXTO(
    conteo[0]++;
)
#endif
TEXTO(
   @si
    var golpe = buscar_medio(Rayo(o, select(margen(o), 0.001, b == 0u), d, LEJOS), medios);
    // Un vidrio se refleja o se cruza, al azar. Cruzarlo no gasta un rebote ni cambia el rumbo.
    // `cruce` es lo que pesa lo que sigue; `velo`, lo que pesa el aire y las lámparas de todo el tramo.
    var cruce = vec3f(1.0); var velo = vec3f(1.0); var guiada = false; var choques = 0u; var reflejo_medio = -1.0;
    // Lo que se ve a través y desde dónde. En un medio lo deja listo el cruce, con lo que anduvo y su color.
    var tras = golpe; var guia_medio = false; var go = o; var gd = d; var antes = 0.0; var filtro_g = vec3f(1.0);
    @amplio recto = true; @finA
    if (con_vidrio()) {
      for (var i = 0u; i < select(VIDRIOS, 32u, con_agua()); i++) {
        if (golpe.id == NADA) { break; }
        let tinta = pintadas[triangulos[golpe.k].x];
)
#ifdef IMAGEN
#else
TEXTO(
        if (con_agua()) {
          let dentro = lugar_pila(medios, 0u) != 0u;
)
#ifndef HUMO
TEXTO(
          // La guía no lleva azar: cruza cada cara lisa doblando igual que la luz. El agua en vídeo guía con su propia piel.
          if (b == 0u && !guiada && (dentro || es_medio(golpe.k, false)) && (tinta.m.clase != 21u || ((aj.sin_mezcla >> 1u) & 3u) == 0u)) {
            guiada = true; tras = golpe; go = o; gd = d;
            guia_medio = true;
            var gm = medios;
            for (var vuelta = 0u; vuelta < 32u; vuelta++) {
              if (tras.id == NADA) { break; }
              filtro_g *= absorbe_medio(gm, tras.t);
              if (!es_medio(tras.k, lugar_pila(gm, 0u) != 0u)) { break; }
              go = go + gd * tras.t; antes += tras.t;
              let cg = frontera(gm, tras.k, go, gd, false);
              gd = dobla_medio(cg, gd);
              if (cg.reflejo < 1.0) { gm = cg.medios; filtro_g *= cg.filtro; }
              tras = buscar_medio(Rayo(go, margen(go), gd, LEJOS), gm);
            }
          }
)
#endif
TEXTO(
          // Desde el aire, un vidrio que no se llena sigue siendo la placa fina de abajo.
          if (dentro || tinta.m.clase != VIDRIO || medio_de_cara(golpe.k) != 0u) {
          if (dentro) {
            // Cada tramo saca sus propios números: el que no chocó no puede servir otra vez en el siguiente.
            let anda = andar_medio(medios, o, d, golpe, choques, h, k, 100000u + (b * 32u + i) * 600u);
            @amplio if (anda.choques != choques) { recto = false; } @finA
            o = anda.o; d = anda.d; choques = anda.choques; golpe = anda.golpe;
            cruce *= anda.filtro; velo *= anda.filtro;
            if (golpe.id == NADA) { medios = vec2u(0u); break; }
          }
          if (!es_medio(golpe.k, dentro)) { break; }
          // Con medios, una cara se busca directo solo con la línea despejada: lo que cruza o rebota aquí cuenta entero.
          @amplio recto = false; @finA
          let toca = pintadas[triangulos[golpe.k].x];
          let q = o + d * golpe.t;
          let cr = frontera(medios, golpe.k, q, d, false);
          if (b == 0u && !guiada && toca.m.clase == 21u) {
            guiada = true;
            s.color = toca.color; s.mira = cr.n; s.lejos = length(q - desde);
            if (k == 0u) {
              let j = golpe.id * 3u;
              let w = pesos_agua(golpe.k,q);
              s.pieza = triangulos[golpe.k].y + 1u;
              s.reflejada = 16777215u;
              s.objeto = velocidad_agua(j) * (1.0-w.x-w.y) + velocidad_agua(j+1u) * w.x + velocidad_agua(j+2u) * w.y;
            }
          }
          if (!dentro) {
            // Desde el aire el reflejo es de la superficie, con su aspereza. Se elige más seguido de lo que pesa, como en el procesador.
            let queda = select(clamp(sqrt(cr.reflejo), 0.025, 0.98), 0.0, cr.reflejo == 0.0);
            let pasa = cr.filtro * (1.0 - cr.reflejo);
            if (par(h, k, 3000u + b * 32u + i).x < queda) { cruce /= queda; velo *= (vec3f(1.0) - pasa) / queda; reflejo_medio = cr.reflejo; guiada = b == 0u; break; }
            medios = cr.medios;
            cruce *= pasa / (1.0 - queda); velo *= pasa / (1.0 - queda);
            d = dobla_medio(cr, d);
          } else if (cr.reflejo >= 1.0 || par(h, k, 3000u + b * 32u + i).x < cr.reflejo) {
            d = normalize(d + cr.n * (2.0 * clamp(-dot(d,cr.n), 0.0, 1.0)));
          } else {
            medios = cr.medios;
            cruce *= cr.filtro; velo *= cr.filtro;
            d = dobla_medio(cr, d);
          }
          o = q;
          golpe = buscar_medio(Rayo(o, margen(o), d, LEJOS), medios);
          continue;
          }
        }
)
#endif
TEXTO(
        if (tinta.m.clase != VIDRIO) { break; }
        let cruza_vidrio = (1.0 - vidrio_refleja(golpe.k, d)) * vidrio_deja(golpe.k, o + d * golpe.t);
        let pasa = tinta.color * cruza_vidrio;
        let queda = clamp(1.0 - cruza_vidrio, select(0.1, 0.15, b == 0u), 0.9);
        if (par(h, k, select(3584u, 2000u, i < VIDRIOS) + b * VIDRIOS + i).x < queda) { cruce /= queda; velo *= (vec3f(1.0) - pasa) / queda; guiada = b == 0u; break; }
        cruce *= pasa / (1.0 - queda); velo *= pasa / (1.0 - queda);
        @amplio if (con_agua()) { recto = false; } @finA
        golpe = elegir(Rayo(o, golpe.t + margen(o + d * golpe.t), d, LEJOS));
      }
    }
    // Se refleje o no, al limpiador lo guía lo que se ve a través: si cambiara en cada muestra, dejaría puntos.
    if (!guia_medio) { tras = golpe; go = o; gd = d; }
    if (guiada && (guia_medio || !con_agua())) {
      if (guia_medio) { s.color = filtro_g; }
      for (var i = 0u; i < VIDRIOS; i++) {
        if (guia_medio) { break; }
        tras = elegir(Rayo(o, tras.t + margen(o + d * tras.t), d, LEJOS));
        if (tras.id == NADA) { break; }
        if (pintadas[triangulos[tras.k].x].m.clase != VIDRIO) { break; }
      }
)
#ifndef HUMO
TEXTO(
      if (tras.id != NADA) {
)
#ifdef IMAGEN
TEXTO(
        huella = tras.t * aj.punto;
)
#endif
TEXTO(
        let x = chocar(tras.k, go, gd, tras.t, true, true, h, k);
        s.color = select(vec3f(0.04 * (1.0 - x.t.metal)) + x.t.color, vec3f(1.0), brillo(x.luz) > 0.0) * filtro_g; s.mira = x.n; s.lejos = antes + tras.t;
        if (((aj.sin_mezcla >> 1u) & 3u) != 0u && k == 0u) { s.pieza = triangulos[tras.k].y + 1u; }
      }
)
#endif
TEXTO(
    }
    medios_luz = medios;
@no let golpe = elegir(Rayo(o, select(margen(o), 0.001, b == 0u), d, LEJOS));@fin
    let hay = golpe.id != NADA;
)
#ifdef HUMO
TEXTO(
    let lejos_pieza = select(1.0e30, golpe.t, hay);
    var lejos = lejos_pieza;
    let en_aire = choca_en_aire(o, d, lejos_pieza); let choca = en_aire.t >= 0.0;
    if (choca) { lejos = en_aire.t; }
)
#else
TEXTO(
    let lejos = select(1.0e30, golpe.t, hay);
)
#endif
TEXTO(
)
#if ESCENA < 1
TEXTO(
    if (b == 0u && aj.densidad > 0.0) {
      // Desde el bit 1 de `nitido` va el alcance en centímetros; 0 es el corte de siempre. El bit 31 es la luz propia.
      let corte = (aj.nitido & 0x7fffffffu) >> 1u; let largo = min(lejos, select(3000.0, f32(corte) * 10.0, corte != 0u));
      let azar = par_azul(h, k, 2u, azul_par); let queda = exp(-aj.densidad * largo);
      var va = azar.x * largo; var parte = aj.densidad * largo; var cae = exp(-aj.densidad * va);
      if (corte != 0u && aj.densidad * largo > 0.01) { parte = 1.0 - queda; va = min(-log(1.0 - azar.x * parte) / aj.densidad, largo); cae = 1.0; }
      let p = o + d * va;
      if (n > 0u) {
        let cual = min(u32(azar.y * f32(n)), n - 1u);
        let x = desde_luz(lamparas[cual], p, par_azul(h, k, 3u, azul_par));
)
#ifdef HUMO
TEXTO(
        if (brillo(x.tono) > 0.0) {
          let motas = 1.0 + 0.8 * nubes(p * 0.035, 3u, 400u);
          luz += velo * deja(p, x.mira, x.largo) * aj.niebla * x.tono * (parte * motas * cae * 0.3 * f32(n));
)
#else
TEXTO(
        @si
        var pasa = vec3f(0.0); if (brillo(x.tono) > 0.0) { pasa = velo * llega_luz(p, x.mira, x.largo); }
        if (brillo(pasa) > 0.0) {
        @no
        if (brillo(x.tono) > 0.0 && libre(p, x.mira, x.largo)) {
        @fin
          let motas = 1.0 + 0.8 * nubes(p * 0.035, 3u, 400u);
          luz += @si pasa * @fin aj.niebla * x.tono * (parte * motas * cae * 0.3 * f32(n));
)
#endif
TEXTO(
        }
      }
      @amplio
      if (hay_cercanas()) {
        let x = cercana(p, vec3f(0.0), par(h, k, 2440u).x, par(h, k, 2441u), 0u);
        var pasa = vec3f(0.0);
        if (x.densidad > 0.0 && brillo(x.tono) > 0.0) {
)
#ifdef HUMO
TEXTO(
          pasa = deja(p, x.mira, x.hasta);
)
#else
TEXTO(
          pasa = llega_luz(p, x.mira, x.hasta);
)
#endif
TEXTO(
        }
)
#ifdef IMAGEN
TEXTO(
        if (brillo(pasa) > 0.0) { pasa *= luz_de_cara(x, p, 0.0); }
)
#endif
TEXTO(
        if (brillo(pasa) > 0.0) { luz += velo * pasa * aj.niebla * x.tono * (parte * (1.0 + 0.8 * nubes(p * 0.035, 3u, 400u)) * cae * 0.3); }
      }
      @finA
      paso *= queda;
    }
)
#endif
TEXTO(
    @si
    if (b == 0u && aj.aires > 0u) {
      var cielo = aire(o, d, lejos);
      if (marcos[aj.primer_aire].x.z > 0.0) {
        let x = anillos(o, d, lejos); cielo = cielo * x.w + x.xyz; paso *= x.w;
      }
      luz += velo * cielo;
    }
)
#ifdef HUMO
TEXTO(
    // El aire que toca queda detrás de los vidrios ya cruzados, como las lámparas del tramo.
    if (choca) { cruce = velo; }
)
#else
TEXTO(
)
#endif
TEXTO(
    paso *= cruce; luce *= cruce;
    @fin
    var es_foco = false;
)
#ifdef BREVE
TEXTO(
    // Sólo los caminos que sobrevivieron necesitan probar los cruces.
    if (dens > 0.0) {
      for (var i = 0u; i < n; i++) {
)
#ifdef CONTAR
TEXTO(
        conteo[5]++;
)
#endif
TEXTO(
        let l = lamparas[i]; let hasta = cruza(l, o, d);
        if (hasta < 0.0 || (hay && lejos <= hasta - margen(o))) { continue; }
        let centro = length(l.lugar - o);
        let tono = factor * manda_luz(l, d, centro, ancho_luz(l, o, centro)) * peso_lampara(l, o, dens, directo_antes, true);
        if (brillo(tono) > 0.0) {
)
#ifndef SIN_PAREJAS
TEXTO(
          luz += aporta(tono / compensa, b - 1u) * select(1.0, 0.5, doble_cruce);
)
#else
TEXTO(
          luz += aporta(tono / compensa, b - 1u);
)
#endif
TEXTO(
          if (lejos - hasta < l.radio * 2.0) { es_foco = true; }
        }
      }
    }
)
#else
TEXTO(
    @amplio
    if (reflejo.seguido > 0.0) {
      var mas = 0u;
      if (hay_cercanas()) { mas = juntar_cruces(o, d); }
      for (var i = 0u; i < n + mas; i++) {
        var esta = i;
        if (i >= n) { esta = tocadas[i - n]; }
        let l = lamparas[esta]; let hasta = cruza(l, o, d);
)
#ifdef HUMO
TEXTO(
        if (hasta < 0.0 || ((hay || choca) && lejos <= hasta - margen(o))) { continue; }
)
#else
TEXTO(
        if (hasta < 0.0 || (hay && lejos <= hasta - margen(o))) { continue; }
)
#endif
TEXTO(
        let centro = length(l.lugar - o);
        let tono = velo * reflejo.tono * manda_luz(l, d, centro, ancho_luz(l, o, centro)) * peso_lampara(l, o, reflejo.seguido, reflejo.mate, true);
        if (brillo(tono) > 0.0) {
          luz += aporta(tono / reflejo.sigue, b - 1u);
          if (lejos - hasta < l.radio * 2.0) { es_foco = true; }
        }
      }
    }
    @normal
    for (var i = 0u; i < cuantas_cruza; i++) {
      let x = cruzadas[i];
      if (hay && lejos <= x.hasta - margen(o)) { continue; }
)
#ifndef SIN_PAREJAS
TEXTO(
      luz += aporta(x.tono @si * velo @fin , b - 1u) * select(1.0, 0.5, doble_cruce);
)
#else
TEXTO(
      luz += aporta(x.tono @si * velo @fin , b - 1u);
)
#endif
TEXTO(
      if (lejos - x.hasta < x.peso) { es_foco = true; }
    }
    cuantas_cruza = 0u;
    @finA
)
#endif
#ifdef HUMO
TEXTO(
    // La cámara mira la pieza aunque el rayo choque antes en el aire: con ella se guía al limpiador, sin azar.
    var c: Choque;
    if (hay && (b == 0u || !choca)) { c = chocar(golpe.k, o, d, lejos_pieza, b == 0u || espejo, b == 0u, h, k); }
    if (b == 0u) {
      // Si se reflejó en un vidrio, guía lo que se ve a través.
      var g = c; var hasta = lejos_pieza; let ve = tras.id != NADA;
      if (guiada && !con_agua()) {
        hasta = select(1.0e30, tras.t, ve);
        if (ve) { g = chocar(tras.k, o, d, tras.t, true, true, h, k); }
      }
      if (ve) {
        let propia = g.t.color * (1.0 - g.t.metal) + vec3f(0.04 * (1.0 - g.t.metal)) + g.t.color * g.t.metal;
        s.color = select(propia, vec3f(1.0), brillo(g.luz) > 0.0);
        // En un mundo la lava empieza de a poco, como sin humo.
        if (g.clase == 16u) { s.color = min(propia + g.luz, vec3f(1.0)); }
        s.mira = g.n; s.lejos = hasta;
        if (((aj.sin_mezcla >> 1u) & 3u) != 0u && k == 0u) { s.pieza = triangulos[tras.k].y + 1u; }
      }
      let pasa = velo_de_humo(o, d, hasta);
      s.color = s.color * pasa + vec3f(0.8 * (1.0 - pasa));
      s.mira = normalize(s.mira * pasa - d * (1.0 - pasa));
    }
    if (choca) {
      let m = medio_de(en_aire.cual); let toca = 4u + b * 5u;
      o += d * en_aire.t;
      let tinta = en_choque(m, o);
      if (brillo(tinta.luz) > 0.0) { luz += aporta(paso * tinta.luz, b); }
      luz += dispersa(tinta.tono, m.hacia, o, d, paso, par_azul(h, k, toca + 1u, azul_par), par_azul(h, k, toca + 3u, azul_par).x, b, h, k);
      let antes = d; d = rumbo_en_aire(m.hacia, d, par_azul(h, k, toca + 2u, azul_par));
      paso *= tinta.tono; luce = vec3f(0.0); espejo = false;
      reflejo.seguido = 0.0;
      pdf_anterior = 0.0; pdf_cara = 0.0; n_cara = vec3f(0.0); partida = false;
      if (hay_cercanas()) { if (caras_luz() > 0u) { pdf_cara = fase(m.hacia, dot(antes, d)) / PI; } }
      continue;
    }
)
#endif
TEXTO(
    if (!hay) {
      @si
      if (b == 0u) { luz += paso * fondo_de_camara(d); break; }
      @fin
@amplio
      var f = paso * fondo(d);
      if (pdf_anterior > 0.0) {
        if ((aj.sin_mezcla & 1u) != 0u) { break; }
        f *= peso_cielo(pdf_anterior, densidad_cielo(d));
      }
      luz += aporta(f, b); break;
@normal      luz += aporta(paso * fondo(d), b); break;@finA
    }
)
#ifdef CONTAR
TEXTO(
    conteo[1]++;
)
#endif
TEXTO(
)
#ifdef IMAGEN
TEXTO(
    huella = cono_ancho + lejos * cono_abre;
)
#endif
#ifndef HUMO
TEXTO(
    var c = chocar(golpe.k, o, d, lejos, b == 0u || espejo, b == 0u @si , h, k @fin );
)
#endif
TEXTO(
    let brilla = brillo(c.luz) > 0.0;
    @amplio
    var cara_luz = NADA;
    if (brilla && pdf_cara > 0.0) { cara_luz = lugar_cara(golpe.id); }
    if (cara_luz != NADA) {
      // Esta cara también se buscó desde el choque anterior: entre las dos maneras cuentan una vez.
      var pesa = 1.0;
      if (recto) { pesa = peso_cielo(pdf_cara, densidad_cara(cara_luz, o, n_cara, d, lejos, partida)); }
      luz += aporta(paso * c.luz * pesa, b - 1u);
    } else
    @finA
    if (brilla && !es_foco) { luz += aporta(select(luce, paso, b == 0u || (aj.nitido & 0x80000000u) != 0u) * c.luz, b); }
    let v = -d; var nv = max(dot(c.n, v), 0.0001); let r = max(0.045, c.t.aspereza); let alfa2 = r * r * r * r;
    var f0 = vec3f(0.04 * (1.0 - c.t.metal)) + c.t.color * c.t.metal;
    let cota = select(1.0, cota_acotada(nv, alfa2), pide_muestreo(1u));
    var sup = Superficie(c.n, nv, v, alfa2, c.t.color * (1.0 - c.t.metal), smith(nv, alfa2), f0, cota, 0.0);
    if (pide_muestreo(32u)) { sup.falta = falta_de(perdida(r * r, nv, pide_muestreo(4u)), 1.026); }
    @si
    if (c.clase == VIDRIO) { let m = pintadas[triangulos[golpe.k].x].m; f0 = vidrio_capa(m, nv) * min(0.08 * m.escala, 0.5); sup.f0 = f0; sup.difusa = c.t.color * (1.0 - vidrio_deja(golpe.k, c.p)); }
    // El cruce ya contó Fresnel: se recupera la base para no sumar dos veces el brillo de lado.
    if (reflejo_medio >= 0.0) {
      let m = pintadas[triangulos[golpe.k].x].m; let u = 1.0 - min(nv, 1.0); let g = u * u * u * u * u;
      f0 = vidrio_capa(m, 1.0 - u) * clamp((reflejo_medio - g) / (1.0 - g), 0.0, 1.0);
      // La piel de un líquido no tapa nada al cruzarla, así que tampoco lleva parte mate.
      sup.f0 = f0; sup.difusa = select(c.t.color * (1.0 - vidrio_deja(golpe.k, c.p)), vec3f(0.0), m.clase == 21u);
    }
    @fin
)
#ifndef HUMO
TEXTO(
    if (b == 0u @si && !guiada @fin ) { s.color = select(sup.difusa + f0, vec3f(1.0), brilla); s.mira = c.n; s.lejos = lejos; }
)
#endif
TEXTO(
    if (((aj.sin_mezcla >> 1u) & 3u) != 0u && k == 0u) {
      if (b == 0u@si && !guiada@fin) { s.pieza = triangulos[golpe.k].y + 1u; }
      if (b == 1u && sigue_reflejo && s.reflejada != 16777215u) { s.reflejada = triangulos[golpe.k].y + 1u; s.objeto = c.p; }
    }
)
#ifndef HUMO
TEXTO(
    @si
    // En un mundo la lava empieza de a poco: un salto en este color dejaría una raya al limpiar el grano.
    if (b == 0u && c.clase == 16u) { s.color = min(sup.difusa + f0 + c.luz, vec3f(1.0)); }
    @fin
)
#endif
TEXTO(
    var p = c.p; let toca_par = 4u + b * 5u;
    let otras = par_azul(h, k, toca_par + 1u, azul_par); let decide = par_azul(h, k, toca_par + 3u, azul_par);
    @si
    var piel = sin_lustre(); var capa = 0.0;
    if (pintadas[triangulos[golpe.k].x].m.n0 != 0u) {
      let suyo = pintadas[pintadas[triangulos[golpe.k].x].m.n0].m;
      capa = par(h, k, toca_par + 4u).y;
      if (suyo.clase == 4u) {
        // Una parte de la luz entra, camina y sale por otro punto. Lo que se refleja encima no cambia.
        let roce = f0 + (1.0 - f0) * quinta(nv);
        let opaca = brillo(sup.difusa);
        var entra = 0.0;
        if (opaca > 0.0001) { entra = suyo.relieve * clamp(opaca / (opaca + brillo(roce)), 0.1, 0.9); }
        if (capa < entra) {
          let va = cera_camina(sup.difusa, suyo.w, capa / entra, par(h, k, 1000u + b));
          paso *= va.luz * (1.0 - roce) * (suyo.relieve / (va.densidad * entra));
          // Busca desde afuera hacia adentro la misma pieza. Si por ahí no hay, sale por donde entró.
          let lados = ejes(c.cara); let alza = length(va.punto) + 0.01; let baja = -c.cara;
          let alto = p + lados.a * va.punto.x + lados.b * va.punto.y + c.cara * alza;
          let pieza = triangulos[golpe.k].y;
          var cerca = 0.0;
          for (var i = 0u; i < 4u; i++) {
            let otro = elegir(Rayo(alto, cerca, baja, 2.0 * alza));
            if (otro.id == NADA) { break; }
            if (triangulos[otro.k].y == pieza) { c = chocar(otro.k, alto, baja, otro.t, false, false, h, k); p = c.p; break; }
            cerca = otro.t + margen(alto);
          }
          if (dot(c.n, c.cara) <= 0.02) { c.n = c.cara; }
          let e = ejes(c.n);
          piel.x = e.a; piel.y = e.b; piel.con = 1.0; piel.color = vec3f(1.0);
          sup = Superficie(c.n, 1.0, c.n, 1.0, vec3f(1.0), 1.0, vec3f(0.0), 1.0, 0.0);
          nv = 1.0; f0 = vec3f(0.0);
        } else {
          paso /= 1.0 - entra;
          sup.difusa *= 1.0 - suyo.relieve;
        }
      } else { piel = lustre_de(suyo, en_reposo(triangulos[golpe.k], c.p), c); }
    }
    @fin
    if (pide_muestreo(2048u)) { sup.difusa = emparejar(sup); }
    let lado = 1.0 - min(nv, 1.0);
    let borde = f0 + (1.0 - f0) * (lado * lado * lado * lado * lado * (1.0 - r * 0.7));
    let mate = brillo(sup.difusa);
    let piso = select(0.12, 0.02, pide_muestreo(2u));
    let parte = select(clamp(brillo(borde) / (brillo(borde) + mate), piso, 0.9), 1.0, mate <= 0.0001);
    @si
    var enfocar = false;
    if (b == 0u && mate > 0.0 && (aj.sin_mezcla & 16777216u) != 0u) {
      let mapa = marcos[aj.primer_aire + aj.aires];
      let q = (p - mapa.x) / mapa.y.x + vec3f(32.0);
      enfocar = min(q.x,min(q.y,q.z)) >= 2.0 && max(q.x,max(q.y,q.z)) < 61.0;
      if (enfocar) { luz += paso * sup.difusa * luz_agua(q,c.n) * (0.5 / PI); }
    }
    var con_aire = false; var alza = vec3f(0.0);
    for (var i = 0u; i < aj.aires; i++) { let a = marcos[aj.primer_aire + i]; if (a.n0 == c.pieza && a.x.y > 0.0) { con_aire = true; alza = normalize(p - a.o); break; } }
    // En el espacio algo chico no le hace sombra a un planeta lejano.
    let lejano = (aj.nitido & 1u) != 0u && (c.clase == 6u || c.clase == 15u || c.clase == 16u);
    @fin
    let mezcla = b < (aj.rebotes & 31u) && (aj.sin_mezcla & 1u) == 0u @si && !con_aire && !lejano @fin;
    let directo_mate = b == 0u && parte < 0.5;
    let previa_lente = luz;
    let primera_otra = select(0u, 1u, b == 0u);
)
#ifndef SIN_PAREJAS
TEXTO(
    var doble = false;
    if (pide_muestreo(192u) && b > 0u && mezcla && n == 1u && c.t.metal == 1.0 @si && pintadas[triangulos[golpe.k].x].m.n0 == 0u @fin) {
      let l = lamparas[0];
      doble = l.sol == 0u && l.radio > 0.0 && dot(c.n, l.lugar - p) > 0.0;
    }
    let doble_luz = doble && pide_muestreo(64u);
    doble_cruce = doble && pide_muestreo(128u);
    if (doble_luz) { luz += otra_luz(lamparas[0], p, c.cara, sup, paso, otras) * 0.5; }
)
#endif
#ifdef BREVE
TEXTO(
    if (b == 0u && n > 0u) {
      let x = probar(0u, p, par_azul(h, k, toca_par, azul_par), c, sup, parte, paso, mezcla, directo_mate);
      if (x.peso > 0.0) { luz += sombra(p, x, x.tono, h, k, toca_par, true); }
    }
    var pesos: array<f32, 8>;
    var total = 0.0; var ultima = n;
    var elegida = Prueba(vec3f(0.0), 0.0, vec3f(0.0), 0.0);
    for (var i = primera_otra; i < n; i++) {
      let x = probar(i, p, otras, c, sup, parte, paso, mezcla, directo_mate);
      pesos[i] = x.peso;
      total += x.peso;
      if (x.peso > 0.0) { ultima = i; elegida = x; }
    }
    if (total > 0.0 && ultima < n) {
      var cae = decide.x * total;
      for (var i = primera_otra; i < ultima; i++) {
        if (pesos[i] > 0.0) {
          cae -= pesos[i];
          if (cae <= 0.0) { elegida = probar(i, p, otras, c, sup, parte, paso, mezcla, directo_mate); break; }
        }
      }
)
#ifndef SIN_PAREJAS
TEXTO(
      luz += sombra(p, elegida, aporta(elegida.tono * (total / elegida.peso), b), h, k, toca_par, false) * select(1.0, 0.5, doble_luz);
)
#else
TEXTO(
      luz += sombra(p, elegida, aporta(elegida.tono * (total / elegida.peso), b), h, k, toca_par, false);
)
#endif
TEXTO(
    }
)
#else
TEXTO(
    var total = 0.0;
    @amplio
    // La segunda vuelta elige con el mismo número y en el mismo orden.
    var cae = 0.0; var elegida = Prueba(vec3f(0.0), 0.0, vec3f(0.0), 0.0); var cual = n;
    for (var vuelta = 0u; vuelta < 2u; vuelta++) {
      if (vuelta == 1u) {
        if (!(total > 0.0)) { break; }
        cae = decide.x * total;
      }
      for (var i = select(0u, primera_otra, vuelta == 1u); i < n; i++) {
    @normal
    for (var i = 0u; i < n; i++) {
    @finA
      var azar = otras;
      if (b == 0u && i == 0u) { azar = par_azul(h, k, toca_par, azul_par); }
)
#ifdef CONTAR
TEXTO(
      conteo[4]++;
)
#endif
TEXTO(
      @si
      var x = desde_luz(lamparas[i], p, azar);
      if (con_aire && lamparas[i].sol != 0u) { x.tono *= atardecer(dot(alza, x.mira)); }
      @no
      let x = desde_luz(lamparas[i], p, azar);
      @fin
      @amplio @normal pruebas[i].peso = 0.0; @finA
      if (dot(c.n, x.mira) <= 0.0 || dot(c.cara, x.mira) <= 0.0 || brillo(x.tono) <= 0.0) { continue; }
      let sale = @si manda_piel(piel, sup, x.mira, parte) @no manda(sup, x.mira, parte) @fin;
      var llega = paso * (sale.mate + sale.reflejo) * x.tono;
      if (mezcla) { llega *= peso_lampara(lamparas[i], p, sale.seguido, directo_mate, false); }
      let peso = brillo(llega);
      @amplio
        if (i < primera_otra) {
)
#ifdef HUMO
TEXTO(
          if (peso > 0.0) {
            if (lejano && lamparas[i].sol != 0u) { luz += llega; } else { luz += llega * deja(p, x.mira, x.largo); }
          }
)
#else
TEXTO(
          if (peso > 0.0) {
            if (lejano && lamparas[i].sol != 0u) { luz += llega; } else { luz += llega * llega_luz(p, x.mira, x.largo); }
          }
)
#endif
TEXTO(
        } else if (vuelta == 0u) { total += peso; }
        else if (peso > 0.0) {
          elegida = Prueba(x.mira, x.largo, llega, peso); cual = i; cae -= peso;
          if (cae <= 0.0) { break; }
        }
      }
    }
    if (cual < n) {
)
#ifdef HUMO
TEXTO(
      let llega = aporta(elegida.tono * (total / elegida.peso), b);
      if (lejano && lamparas[cual].sol != 0u) { luz += llega; } else { luz += llega * deja(p, elegida.mira, elegida.hasta); }
)
#else
TEXTO(
      var pasa = vec3f(1.0);
      if (!(lejano && lamparas[cual].sol != 0u)) { pasa = llega_foco(p, elegida.mira, elegida.hasta, enfocar); }
      if (brillo(pasa) > 0.0) { luz += aporta(elegida.tono * (total / elegida.peso) * pasa, b); }
)
#endif
TEXTO(
    }
    let busca_cielo = pide_muestreo(32768u) && !lejano && !con_aire && b < (aj.rebotes & 31u);
    if (busca_cielo) {
      let sorteo = sortear_cielo(par_entero(h, k, BUSCA_CIELO + b));
      let mira = sorteo.mira;
      if (dot(c.n, mira) > 0.0 && dot(c.cara, mira) > 0.0) {
        let tono = fondo(mira);
        if (brillo(tono) > 0.0) {
)
#ifdef HUMO
TEXTO(
          let pasa = deja(p, mira, 1.0e30);
)
#else
TEXTO(
          let pasa = llega_luz(p, mira, 1.0e30);
)
#endif
TEXTO(
          if (brillo(pasa) > 0.0) {
            let manda_cielo = manda_piel(piel, sup, mira, parte);
            let pdf = sorteo.pdf;
            let peso = select(1.0, peso_cielo(pdf, manda_cielo.seguido / PI), mezcla);
            let llega = paso * ((manda_cielo.mate + manda_cielo.reflejo) * (tono * pasa));
            luz += aporta(llega * (peso / (PI * pdf)), b + 1u);
          }
        }
      }
    }
    // Una luz de cada lado del árbol.
    var ramas = 0u;
    if (hay_cercanas()) { ramas = 2u; }
    for (var rama = 0u; rama < ramas; rama++) {
      let x = cercana(p, c.n, par(h, k, select(2400u + b, 2442u + 2u * b, rama == 1u)).x, par(h, k, select(2420u + b, 2443u + 2u * b, rama == 1u)), rama + 1u);
      if (x.densidad > 0.0 && dot(c.n, x.mira) > 0.0 && dot(c.cara, x.mira) > 0.0 && brillo(x.tono) > 0.0 && (!x.cara || b < (aj.rebotes & 31u))) {
        let sale = manda_piel(piel, sup, x.mira, parte);
        var pesa = 1.0;
        if (x.cara) { pesa = peso_cielo(x.densidad, sale.seguido / PI); } else if (mezcla) { pesa = peso_lampara(lamparas[x.cual], p, sale.seguido, directo_mate, false); }
        let llega = paso * (sale.mate + sale.reflejo) * x.tono * pesa;
        // Detrás del agua el camino se dobla: a una cara solo se llega así con la línea despejada.
        if (brillo(llega) > 0.0 && (!x.cara || despejada(p, x.mira, x.hasta))) {
)
#ifdef HUMO
TEXTO(
          let pasa = deja(p, x.mira, x.hasta);
)
#else
TEXTO(
          var pasa = vec3f(0.0);
          if (x.cara) { pasa = llega_luz(p, x.mira, x.hasta); } else { pasa = llega_foco(p, x.mira, x.hasta, enfocar); }
)
#endif
TEXTO(
)
#ifdef IMAGEN
TEXTO(
          if (brillo(pasa) > 0.0) { pasa *= luz_de_cara(x, p, huella); }
)
#endif
TEXTO(
          if (brillo(pasa) > 0.0) { luz += aporta(llega * pasa, b); }
        }
      }
    }
    @normal
      pruebas[i] = Prueba(x.mira, x.largo, llega, peso);
      if (i >= primera_otra) { total += peso; }
    }
    if (b == 0u && n > 0u && pruebas[0].peso > 0.0) {@si
      if (lejano && lamparas[0].sol != 0u) { luz += pruebas[0].tono; } else { luz += pruebas[0].tono * llega_foco(p, pruebas[0].mira, pruebas[0].hasta, enfocar); }
@no
      if (  libre(p, pruebas[0].mira, pruebas[0].hasta)) { luz += pruebas[0].tono; }@fin
    }
    if (total > 0.0) {
      var cae = decide.x * total; var cual = n;
      for (var i = primera_otra; i < n; i++) { let peso = pruebas[i].peso; if (peso > 0.0) { cual = i; cae -= peso; if (cae <= 0.0) { break; } } }
)
#ifndef SIN_PAREJAS
TEXTO(
      if (cual < n) { let x = pruebas[cual]; @si
        var pasa = vec3f(1.0); if (!(lejano && lamparas[cual].sol != 0u)) { pasa = llega_foco(p, x.mira, x.hasta, enfocar); }
        if (brillo(pasa) > 0.0) { luz += aporta(x.tono * (total / x.peso) * pasa, b) * select(1.0, 0.5, doble_luz); }
        @no if (libre(p, x.mira, x.hasta)) { luz += aporta(x.tono * (total / x.peso), b) * select(1.0, 0.5, doble_luz); } @fin }
)
#else
TEXTO(
      if (cual < n) { let x = pruebas[cual]; @si
        var pasa = vec3f(1.0); if (!(lejano && lamparas[cual].sol != 0u)) { pasa = llega_foco(p, x.mira, x.hasta, enfocar); }
        if (brillo(pasa) > 0.0) { luz += aporta(x.tono * (total / x.peso) * pasa, b); }
        @no if (libre(p, x.mira, x.hasta)) { luz += aporta(x.tono * (total / x.peso), b); } @fin }
)
#endif
TEXTO(
    }
    @finA
)
#endif
TEXTO(
    if (b == 0u) { directa_lente = luz - previa_lente; }
    if (b == (aj.rebotes & 31u)) { break; }
    var azar = par_azul(h, k, toca_par + 2u, azul_par); let e = ejes(c.n);
    let corte = 1.0 - parte;
    espejo = azar.x >= corte;
    if (espejo) { azar.x = (azar.x - corte) / parte; } else { azar.x /= corte; }
    @si
    let propio = piel.con > 0.0 && decide.y < piel.con;
    @fin
    var rumbo: vec3f;
    @si
    if (propio) {
      espejo = piel.espejo != 0u;
      let q = lustre_rumbo(piel, dentro_de(piel, c.n, sup.v), capa, decide.y / piel.con, par_azul(h, k, toca_par + 2u, azul_par));
      rumbo = normalize(piel.x * q.x + piel.y * q.y + c.n * q.z);
    } else
    @fin
    if (espejo) {
      let ve = vec3f(dot(e.a, v), dot(e.b, v), nv);
)
#ifndef SIN_PAREJAS
TEXTO(
      if (doble_cruce) {
        var h2: vec3f;
        if (pide_muestreo(1u)) { h2 = cara_vista_acotada(ve, r * r, pareja(azar)); } else { h2 = cara_vista(ve, r * r, pareja(azar)); }
        let m2 = h2 * (2.0 * dot(ve, h2)) - ve;
        let otro = normalize(e.a * m2.x + e.b * m2.y + c.n * m2.z);
        luz += otro_cruce(lamparas[0], p, c.cara, sup, paso, otro, par(h, k, toca_par + 4u).x) * 0.5;
      }
)
#endif
TEXTO(
      var cara: vec3f;
      if (pide_muestreo(1u)) { cara = cara_vista_acotada(ve, r * r, azar); } else { cara = cara_vista(ve, r * r, azar); }
      let m = cara * (2.0 * dot(ve, cara)) - ve;
      rumbo = normalize(e.a * m.x + e.b * m.y + c.n * m.z);
    } else { let q = disco(azar); rumbo = normalize(e.a * q.x + e.b * q.y + c.n * sqrt(max(1.0 - azar.x, 0.0))); }
    if (dot(c.n, rumbo) <= 0.0 || dot(c.cara, rumbo) <= 0.0) { break; }
    let sale = @si manda_piel(piel, sup, rumbo, parte) @no manda(sup, rumbo, parte) @fin;
    if (!(sale.seguido > 0.0)) { break; }
)
#ifdef BREVE
TEXTO(
    factor = paso * (sale.mate + sale.reflejo);
    dens = select(0.0, sale.seguido, mezcla);
    directo_antes = directo_mate;
    compensa = 1.0;
)
#else
TEXTO(
    @amplio
    pdf_anterior = select(0.0, sale.seguido / PI, busca_cielo);
    pdf_cara = 0.0; n_cara = c.n; partida = ramas == 2u;
    if (hay_cercanas()) { if (caras_luz() > 0u) { pdf_cara = sale.seguido / PI; } }
    reflejo = Reflejo(paso * (sale.mate + sale.reflejo), select(0.0, sale.seguido, mezcla), 1.0, directo_mate);
    @normal
    if (mezcla) {
      for (var i = 0u; i < n; i++) {
)
#ifdef CONTAR
TEXTO(
        conteo[5]++;
)
#endif
TEXTO(
        let l = lamparas[i]; let hasta = cruza(l, p, rumbo);
        if (hasta < 0.0) { continue; }
        let centro = length(l.lugar - p);
        let tono = paso * (sale.mate + sale.reflejo) * manda_luz(l, rumbo, centro, ancho_luz(l, p, centro)) * peso_lampara(l, p, sale.seguido, directo_mate, true);
        if (brillo(tono) > 0.0) { cruzadas[cuantas_cruza] = Prueba(rumbo, hasta, tono, l.radio * 2.0); cuantas_cruza++; }
      }
    }
    @finA
)
#endif
TEXTO(
    luce = select(vec3f(0.0), paso * sale.reflejo / sale.seguido, r < 0.6);
)
#ifdef IMAGEN
TEXTO(
    // La imagen se lee más borrosa después de un rebote abierto.
    var abierto = select(1.0, r, espejo);
    if (propio && piel.barniz >= 0.0 && capa < 0.25) { abierto = piel.barniz; }
    cono_ancho = huella; let gira_cono = min(1.0, 2.0 * abierto * abierto);
    cono_abre = sqrt(cono_abre * cono_abre + gira_cono * gira_cono);
)
#endif
TEXTO(
    espejo = espejo && r < 0.6;
    if (b == 0u) { sigue_reflejo = espejo && parte >= 0.5; }
    paso = paso * (sale.mate + sale.reflejo) / sale.seguido;
    d = rumbo; o = p;
    let queda = max(paso.x, max(paso.y, paso.z));
    if (b >= 1u && queda < 0.25) {
      let sigue = max(queda * 4.0, 0.05);
      if (par(h, k, toca_par + 4u).x > sigue) {
)
#ifdef CONTAR
TEXTO(
        conteo[6]++;
)
#endif
TEXTO(
        break;
      }
      paso /= sigue; luce /= sigue;
)
#ifdef BREVE
TEXTO(
      compensa = sigue;
)
#else
TEXTO(
      @amplio
      reflejo.sigue = sigue;
      @normal
      for (var i = 0u; i < cuantas_cruza; i++) { cruzadas[i].tono /= sigue; }
      @finA
)
#endif
TEXTO(
    }
    if (!(queda > 0.0)) { break; }
  }
  if ((aj.rebotes >> 18u) != 0u) {
    let calor_sol = (f32((aj.rebotes >> 18u) & 127u) - 63.0) / 63.0;
    let calor_sombra = (f32(aj.rebotes >> 25u) - 63.0) / 63.0;
    luz += (directa_lente * calor_sol + (luz - directa_lente) * calor_sombra) * vec3f(0.22, 0.0, -0.28);
  }
  s.luz = luz;
  return s;
}
fn borde_de(x: f32) -> f32 { return select(1.0 - sqrt(max(2.0 - 2.0 * x, 0.0)), sqrt(2.0 * x) - 1.0, x < 0.5); }

@compute @workgroup_size(8, 8)
fn exponer(@builtin(global_invocation_id) id: vec3u) {
  let x = id.x; let fila = id.y + aj.fila;
  if (x >= aj.ancho || fila >= aj.alto || id.y >= aj.filas) { return; }
  @amplio
  suelto = (aj.sin_mezcla & 64u) != 0u;
  base_sal = vec2u(0u);
  @finA
  let lugar = fila * aj.ancho + x;
)
#ifdef CONTAR
TEXTO(
  for (var j = 0u; j < 8u; j++) { conteo[j] = 0u; }
)
#endif
TEXTO(
  var h = revolver(por64(vec2u(lugar, 0u), vec2u(0x7f4a7c15u, 0x9e3779b9u)) ^ aj.semilla);
  var azul_par = vec2u(0u, 0u);
  if (pide_muestreo(8u)) {
    // Cada bloque de 64x64, y cada cuadro salvo con el bit 16, corre la tabla distinto: igual que `lugar_azul` en el procesador.
    let del_cuadro = select(aj.semilla, vec2u(0u, 0u), pide_muestreo(16u));
    let corre_azul = revolver(por64(vec2u(x >> 6u, fila >> 6u), vec2u(0x7f4a7c15u, 0x9e3779b9u)) ^ del_cuadro).x;
    let celda_azul = ((fila + ((corre_azul >> 6u) & 63u)) & 63u) * 64u + ((x + (corre_azul & 63u)) & 63u);
    h = revolver(por64(vec2u(celda_azul, 0u), vec2u(0x7f4a7c15u, 0x9e3779b9u)));
    azul_par = vec2u(azul[celda_azul * 2u], azul[celda_azul * 2u + 1u]);
  }
  // Se sigue la suma que ya había: así el redondeo no depende de en cuántos envíos se repartan las muestras.
)
#ifdef BREVE
TEXTO(
  var v0 = suma[lugar * 13u + 0u];
  var v1 = suma[lugar * 13u + 1u];
  var v2 = suma[lugar * 13u + 2u];
  var v3 = suma[lugar * 13u + 3u];
  var v4 = suma[lugar * 13u + 4u];
  var v5 = suma[lugar * 13u + 5u];
  var v6 = suma[lugar * 13u + 6u];
  var v7 = suma[lugar * 13u + 7u];
  var v8 = suma[lugar * 13u + 8u];
  var v9 = suma[lugar * 13u + 9u];
  var v10 = suma[lugar * 13u + 10u];
  var v11 = suma[lugar * 13u + 11u];
  var v12 = suma[lugar * 13u + 12u];
)
#else
TEXTO(
  var va: array<f32, 13>;
  // 0 foto, 1 centro, 2 vecina. La primera tanda sobrescribe el cuadro anterior.
  let video = ((aj.sin_mezcla >> 1u) & 3u) != 0u;
  let inicio = select(0u, aj.ancho * aj.alto, ((aj.sin_mezcla >> 1u) & 3u) == 2u);
  let base = (lugar + inicio) * select(13u, 25u, video);
  var pares = vec3f(0.0);
  var impares = vec3f(0.0);
  if (video && aj.van == 0u) {
    for (var i = 19u; i < 24u; i++) { suma[base+i] = 0.0; }
  } else {
    if (video) {
      if (suma[base+24u] < 0.0) { return; }
      pares = vec3f(suma[base+13u], suma[base+14u], suma[base+15u]);
      impares = vec3f(suma[base+16u], suma[base+17u], suma[base+18u]);
    }
    for (var i = 0u; i < 13u; i++) { va[i] = suma[base+i]; }
  }
)
#endif
TEXTO(
  for (var k = aj.van; k < aj.van + aj.cuantas; k++) {
    let corre_borde = par_azul(h, k, 0u, azul_par);
    let px = ((f32(x) + 0.5 + borde_de(corre_borde.x) * 0.85) / f32(aj.ancho) * 2.0 - 1.0) * aj.aspecto * aj.alza;
    let py = (1.0 - (f32(fila) + 0.5 + borde_de(corre_borde.y) * 0.85) / f32(aj.alto) * 2.0) * aj.alza;
    var d = aj.frente + aj.derecha * px + aj.arriba * py;
    var o = aj.desde;
    if (aj.boca > 0.0) { let uv_lente = par_azul(h, k, 1u, azul_par);
      var q = disco(uv_lente) * aj.boca;
      let aspas = f32((aj.rebotes >> 5u) & 31u);
      if (aspas >= 3.0) {
        let sector = uv_lente.y * aspas;
        let angulo = 2.0 * PI / aspas;
        let a0 = floor(sector) * angulo;
        q = mix(vec2f(cos(a0), sin(a0)), vec2f(cos(a0 + angulo), sin(a0 + angulo)), sector - floor(sector)) * (sqrt(uv_lente.x) * aj.boca);
      }
      q.x /= 1.0 + f32((aj.rebotes >> 10u) & 255u) / 85.0; let sale = aj.derecha * q.x + aj.arriba * q.y; o += sale; d -= sale / aj.foco; }
    let r = camino(o, normalize(d), h, k, azul_par);
    let bien = brillo(r.luz);
    // Un infinito o algo que no es número no se suma, como en el procesador.
    if ((bitcast<u32>(bien) & 0x7fffffffu) >= 0x7149f2cau) { continue; }
    let cerca = select(0.0, 1.0 / max(r.lejos, 0.001), r.lejos > 0.0);
)
#ifdef BREVE
TEXTO(
    v0 += r.luz.x; v1 += r.luz.y; v2 += r.luz.z;
    v3 += r.color.x; v4 += r.color.y; v5 += r.color.z;
    v6 += r.mira.x; v7 += r.mira.y; v8 += r.mira.z;
    v9 += cerca; v10 += bien * bien / (brillo(r.color) + 0.02); v11 += cerca * cerca; v12 += abs(1.0 - aj.foco * cerca);
  }
  suma[lugar * 13u + 0u] = v0;
  suma[lugar * 13u + 1u] = v1;
  suma[lugar * 13u + 2u] = v2;
  suma[lugar * 13u + 3u] = v3;
  suma[lugar * 13u + 4u] = v4;
  suma[lugar * 13u + 5u] = v5;
  suma[lugar * 13u + 6u] = v6;
  suma[lugar * 13u + 7u] = v7;
  suma[lugar * 13u + 8u] = v8;
  suma[lugar * 13u + 9u] = v9;
  suma[lugar * 13u + 10u] = v10;
  suma[lugar * 13u + 11u] = v11;
  suma[lugar * 13u + 12u] = v12;
)
#else
TEXTO(
    va[0] += r.luz.x; va[1] += r.luz.y; va[2] += r.luz.z;
    va[3] += r.color.x; va[4] += r.color.y; va[5] += r.color.z;
    va[6] += r.mira.x; va[7] += r.mira.y; va[8] += r.mira.z;
@amplio
    va[9] += cerca; va[10] = sumar_duda(va[10], bien, brillo(r.color) + 0.02);
@normal    va[9] += cerca; va[10] += bien * bien / (brillo(r.color) + 0.02);@finA va[11] += cerca * cerca; va[12] += abs(1.0 - aj.foco * cerca);
    if (video) {
      if (k % 2u == 0u) { pares += r.luz; } else { impares += r.luz; }
      if (k == 0u) {
        suma[base+19u] = f32(r.pieza);
        suma[base+20u] = f32(r.reflejada);
        suma[base+21u] = r.objeto.x; suma[base+22u] = r.objeto.y; suma[base+23u] = r.objeto.z;
      }
    }
  }
  for (var i = 0u; i < 13u; i++) { suma[base+i] = va[i]; }
  if (video) {
    suma[base+13u] = pares.x; suma[base+14u] = pares.y; suma[base+15u] = pares.z;
    suma[base+16u] = impares.x; suma[base+17u] = impares.y; suma[base+18u] = impares.z;
    suma[base+24u] = f32(aj.van + aj.cuantas);
  }
)
#endif
#ifdef CONTAR
TEXTO(
  let cuentas = aj.ancho * aj.alto * 13u + lugar * 8u;
  for (var j = 0u; j < 8u; j++) { suma[cuentas + j] += f32(conteo[j]); }
)
#endif
TEXTO(
}
)
