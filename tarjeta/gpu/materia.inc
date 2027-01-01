// Los materiales y los números al azar en la tarjeta. Las mismas cuentas que `pantalla/materia.blood` y `pantalla/reparto.blood`.
static const char *const MATERIA = TEXTO(
struct Hecha { u: vec3f, clase: u32, v: vec3f, escala: f32, w: vec3f, semilla: u32, otro: vec3f, relieve: f32, desgaste: f32, polvo: f32, n0: u32, n1: u32 }
struct Toca { color: vec3f, metal: f32, aspereza: f32, alto: f32 }

// Enteros de 64 bits en dos de 32: primero la mitad baja.
fn por32(a: u32, b: u32) -> vec2u {
  let al = a & 0xffffu; let ah = a >> 16u; let bl = b & 0xffffu; let bh = b >> 16u;
  let m = ah * bl + ((al * bl) >> 16u);
  let n = al * bh + (m & 0xffffu);
  return vec2u(a * b, ah * bh + (m >> 16u) + (n >> 16u));
}
fn por64(a: vec2u, b: vec2u) -> vec2u { let p = por32(a.x, b.x); return vec2u(p.x, p.y + a.x * b.y + a.y * b.x); }
fn corre(a: vec2u, n: u32) -> vec2u { return vec2u((a.x >> n) | (a.y << (32u - n)), a.y >> n); }
fn revolver(x: vec2u) -> vec2u {
  var h = por64(x ^ corre(x, 30u), vec2u(0x1ce4e5b9u, 0xbf58476du));
  h = por64(h ^ corre(h, 27u), vec2u(0x133111ebu, 0x94d049bbu));
  return h ^ corre(h, 31u);
}
// Los 24 bits altos: así nunca se redondea a 1.
fn fraccion(h: vec2u) -> f32 { return f32(h.y >> 8u) * 5.9604644775390625e-8; }

fn por_niveles(x: u32, sal: u32) -> u32 {
  var v = x + sal;
  v = v ^ (v * 0x5b3c1d66u);
  v = v ^ (v * 0xa94f0c2au);
  v = v + ((sal >> 16u) | 1u);
  v = v ^ (v * 0xd17e8b34u);
  return v ^ (v * 0x72c9e45eu);
}
fn segunda(i: u32) -> u32 {
  var x = i ^ ((i >> 8u) & 0x00ffu);
  x = x ^ ((x >> 4u) & 0x0f0fu);
  x = x ^ ((x >> 2u) & 0x3333u);
  return x ^ ((x >> 1u) & 0x5555u);
}
@amplio
var<private> suelto: bool;
var<private> base_sal: vec2u;
// El material suma desplazamientos pequeños y cambia bits bajos con XOR.
// Si cae por debajo del bloque inicial de 16 bits, hubo acarreo.
fn extender(s: u32) -> vec2u {
  return vec2u(s, base_sal.y + select(0u, 1u, s < (base_sal.x & 0xffff0000u)));
}
@finA
fn par_entero(punto: vec2u, muestra: u32, cual: u32) -> vec2u {
  let a = revolver(punto ^ por64(vec2u(cual + 1u, 0u), vec2u(0x7f4a7c15u, 0x9e3779b9u)));
  @amplio
  if (suelto) {
    let h = revolver(a ^ vec2u(muestra, 0u));
    return vec2u(h.y, revolver(h).y);
  }
  @finA
  let b = revolver(a);
  let i = reverseBits(por_niveles(reverseBits(muestra), a.x)) & 65535u;
  return vec2u(reverseBits(por_niveles(i, a.y)), reverseBits(por_niveles(segunda(i), b.x)));
}
fn par(punto: vec2u, muestra: u32, cual: u32) -> vec2f { return vec2f(par_entero(punto, muestra, cual) >> vec2u(8u)) * 5.9604644775390625e-8; }

const ORIGEN: f32 = 1048576.0;
fn entera(x: f32) -> f32 { return floor(clamp(x, -ORIGEN, ORIGEN)); }
fn casilla(x: f32) -> u32 { return u32(min(x, ORIGEN) + ORIGEN); }
fn sal_de(s: u32) -> vec2u { return por64(@amplio extender(s) @normal vec2u(s, 0u) @finA , vec2u(0x7f4a7c15u, 0x9e3779b9u)); }
fn celda(x: u32, y: u32, z: u32, sal: vec2u) -> f32 { return fraccion(revolver(vec2u(x | (y << 21u), (y >> 11u) | (z << 10u)) ^ sal)); }
fn dado(x: f32, y: f32, z: f32, s: u32) -> f32 { return celda(u32(entera(x) + ORIGEN), u32(entera(y) + ORIGEN), u32(entera(z) + ORIGEN), sal_de(s)); }
fn suave01(t: f32) -> f32 { return t * t * (3.0 - 2.0 * t); }
fn escalar(a: f32, b: f32, x: f32) -> f32 { return suave01(clamp((x - a) / (b - a), 0.0, 1.0)); }

fn ruido(p: vec3f, s: u32) -> f32 {
  let c = floor(clamp(p, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g = clamp(p - c, vec3f(0.0), vec3f(1.0));
  let f = g * g * (3.0 - 2.0 * g);
  let sal = sal_de(s);
  let x0 = casilla(c.x); let x1 = casilla(c.x + 1.0);
  let y0 = casilla(c.y); let y1 = casilla(c.y + 1.0);
  let z0 = casilla(c.z); let z1 = casilla(c.z + 1.0);
  let a = mix(mix(celda(x0, y0, z0, sal), celda(x1, y0, z0, sal), f.x), mix(celda(x0, y1, z0, sal), celda(x1, y1, z0, sal), f.x), f.y);
  let b = mix(mix(celda(x0, y0, z1, sal), celda(x1, y0, z1, sal), f.x), mix(celda(x0, y1, z1, sal), celda(x1, y1, z1, sal), f.x), f.y);
  return mix(a, b, f.z) * 2.0 - 1.0;
}
fn nubes(p: vec3f, capas: u32, s: u32) -> f32 {
  var suma = 0.0; var peso = 0.5; var q = p;
  for (var i = 0u; i < capas; i++) {
    suma += ruido(q, s + i) * peso;
    peso *= 0.5;
    q = vec3f(q.x * 1.62 + q.y * 1.18 + 7.3, q.y * 1.62 - q.x * 1.18 + 3.1, q.z * 2.03 + 1.7);
  }
  return suma;
}

// El dibujo de fábrica de vetas y manchas: números de 32 bits (PCG-RXS-M-XS). Con `a32` falso sale el de antes, de 64 bits.
fn pcg32(v_in: u32) -> u32 {
  let st = v_in * 747796405u + 2891336453u;
  let w = ((st >> ((st >> 28u) + 4u)) ^ st) * 277803737u;
  return (w >> 22u) ^ w;
}
fn fraccion32(h: u32) -> f32 { return f32(h >> 8u) * 5.9604644775390625e-8; }
fn dado32(x: f32, y: f32, z: f32, s: u32) -> f32 {
  let a = u32(entera(x) + ORIGEN); let b = u32(entera(y) + ORIGEN); let c = u32(entera(z) + ORIGEN);
  return fraccion32(pcg32(a ^ pcg32(b ^ pcg32(c ^ pcg32(s)))));
}
fn ruido32(p: vec3f, s: u32) -> f32 {
  let c = floor(clamp(p, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g = clamp(p - c, vec3f(0.0), vec3f(1.0));
  let f = g * g * (3.0 - 2.0 * g);
  let x0 = casilla(c.x); let x1 = casilla(c.x + 1.0);
  let y0 = casilla(c.y); let y1 = casilla(c.y + 1.0);
  let z0 = casilla(c.z); let z1 = casilla(c.z + 1.0);
  let ss = pcg32(s); let hz0 = pcg32(z0 ^ ss); let hz1 = pcg32(z1 ^ ss);
  let hy00 = pcg32(y0 ^ hz0); let hy10 = pcg32(y1 ^ hz0); let hy01 = pcg32(y0 ^ hz1); let hy11 = pcg32(y1 ^ hz1);
  let a = mix(mix(fraccion32(pcg32(x0 ^ hy00)), fraccion32(pcg32(x1 ^ hy00)), f.x), mix(fraccion32(pcg32(x0 ^ hy10)), fraccion32(pcg32(x1 ^ hy10)), f.x), f.y);
  let b = mix(mix(fraccion32(pcg32(x0 ^ hy01)), fraccion32(pcg32(x1 ^ hy01)), f.x), mix(fraccion32(pcg32(x0 ^ hy11)), fraccion32(pcg32(x1 ^ hy11)), f.x), f.y);
  return mix(a, b, f.z) * 2.0 - 1.0;
}
fn dado_mat(x: f32, y: f32, z: f32, s: u32, a32: bool) -> f32 {
  if (a32) { return dado32(x, y, z, s); }
  return dado(x, y, z, s);
}
fn ruido_mat(p: vec3f, s: u32, a32: bool) -> f32 {
  if (a32) { return ruido32(p, s); }
  return ruido(p, s);
}
fn nubes_mat(p: vec3f, capas: u32, s: u32, a32: bool) -> f32 {
  var suma = 0.0; var peso = 0.5; var q = p;
  for (var i = 0u; i < capas; i++) {
    suma += ruido_mat(q, s + i, a32) * peso;
    peso *= 0.5;
    q = vec3f(q.x * 1.62 + q.y * 1.18 + 7.3, q.y * 1.62 - q.x * 1.18 + 3.1, q.z * 2.03 + 1.7);
  }
  return suma;
}

fn plano_de(m: Hecha, q: vec3f, n: vec3f) -> vec2f {
  let a = abs(dot(n, m.u)); let b = abs(dot(n, m.v)); let c = abs(dot(n, m.w));
  if (a >= b && a >= c) { return vec2f(dot(q, m.v), dot(q, m.w)); }
  if (b >= c) { return vec2f(dot(q, m.u), dot(q, m.w)); }
  return vec2f(dot(q, m.u), dot(q, m.v));
}
fn orilla(x: f32, a: f32) -> f32 { let t = x - floor(x / a) * a; return min(t, a - t); }
fn renglon(d: f32, ancho: f32) -> f32 { return 1.0 - escalar(ancho * 0.5, ancho * 1.2, abs(d)); }

fn rayones(ab: vec2f, gira: f32, e: f32, s: u32, a32: bool) -> f32 {
  let co = cos(gira); let se = sin(gira);
  let y = (ab.y * co - ab.x * se) / (e * 0.03); let franja = entera(y);
  let x = (ab.x * co + ab.y * se) / (e * 0.55) + dado_mat(franja, 1.0, 1.0, s, a32) * 7.0;
  let r = dado_mat(franja, entera(x), 2.0, s, a32);
  if (r < 0.86) { return 0.0; }
  let largo = 0.15 + 0.35 * dado_mat(franja, entera(x), 3.0, s, a32);
  let punta = 1.0 - escalar(largo * 0.6, largo, abs(x - floor(x) - 0.5));
  return (1.0 - escalar(0.03, 0.11, abs(y - floor(y) - 0.5))) * punta * (r - 0.86) * 7.0;
}

fn pesos_lados(m: Hecha, n: vec3f) -> vec3f {
  let a = abs(dot(n, m.u)); let b = abs(dot(n, m.v)); let c = abs(dot(n, m.w));
  let mayor = max(a, max(b, c)); let menor = min(a, min(b, c));
  if (mayor == 0.0) { return vec3f(1.0 / 3.0); }
  let corte = max(0.7 * mayor, min(menor, mayor - 0.08));
  let x = max(0.0, a - corte); let y = max(0.0, b - corte); let z = max(0.0, c - corte);
  let p = vec3f(x * x, y * y, z * z);
  return p / (p.x + p.y + p.z);
}

fn cabe_tabla(ciclos: f32) -> f32 {
  return 1.0 - escalar(0.5, 1.1, ciclos);
}

fn perdida_tabla(peso: f32, pendiente: f32) -> f32 {
  return 0.4415 * pendiente * pendiente * (1.0 - peso * peso);
}

@si
// Cráteres en una celda: hondo al centro y con borde levantado.
fn crateres(p: vec3f, s: u32, a32: bool) -> f32 {
  let celda_p = vec3f(entera(p.x), entera(p.y), entera(p.z));
  let antes = p - celda_p; let despues = celda_p + 1.0 - p;
  var suma = 0.0;
  for (var i = 0u; i < 27u; i++) {
    let ix = i % 3u; let iy = (i / 3u) % 3u; let iz = i / 9u;
    let falta = vec3f(select(select(despues.x, 0.0, ix == 1u), antes.x, ix == 0u), select(select(despues.y, 0.0, iy == 1u), antes.y, iy == 0u), select(select(despues.z, 0.0, iz == 1u), antes.z, iz == 0u));
    if (dot(falta, falta) > 0.4) { continue; }
    let c = celda_p + vec3f(f32(ix), f32(iy), f32(iz)) - 1.0;
    let r = 0.15 + 0.3 * dado_mat(c.x, c.y, c.z, s + 3u, a32);
    let medio = c + vec3f(dado_mat(c.x, c.y, c.z, s, a32), dado_mat(c.x, c.y, c.z, s + 1u, a32), dado_mat(c.x, c.y, c.z, s + 2u, a32));
    let d = length(p - medio) / r;
    if (d < 1.0) { suma += r * (d * d * 1.2 - 1.0); } else if (d < 1.4) { suma += r * 0.2 * (1.0 - (d - 1.0) / 0.4); }
  }
  return suma;
}

@dib
// Una clave por pieza. Los cuatro bytes eligen el centro, la inclinación y el tono.
fn clave_tabla(x: f32, y: f32, z: f32, s: u32) -> u32 {
  return pcg32(casilla(entera(x)) ^ pcg32(casilla(entera(y)) ^ pcg32(casilla(entera(z)) ^ pcg32(s))));
}
fn parte_tabla(h: u32, i: u32) -> f32 {
  return f32((h >> i) & 255u) / 255.0;
}
fn fibra_tabla(p: vec3f, s: u32, peso: f32) -> f32 {
  if (peso <= 0.0) { return 0.0; }
  return ruido32(p, s) * peso;
}
fn tabla_nueva(m: Hecha, base: Toca, u: f32, v: f32, w: f32, axial: f32, lateral: f32, ancho: f32, lejano: bool, solo: bool) -> Toca {
  var t = base;
  let s = m.semilla;
  let e = m.escala;
  let nudos = (m.n1 >> 7u) & 511u;
  let largo = f32(m.n1 >> 16u) / 64.0;
  let testa = escalar(0.65, 0.95, abs(axial));
  let fila = entera(v / e);
  var indice = 0.0;
  var ul = u;
  var junta = 1.0 - escalar(0.25, 1.1 + ancho * 0.5, orilla(v, e));
  if ((m.n1 & 8u) != 0u) { junta *= 1.0 - escalar(0.8, 0.97, abs(lateral)); }
  if (largo > 0.0) {
    let tramo = e * largo;
    let uu = u + dado32(fila, 5.0, 1.0, s) * tramo;
    indice = entera(uu / tramo);
    ul = uu - (indice + 0.5) * tramo;
    junta = max(junta, (1.0 - testa) * (1.0 - escalar(0.25, 1.0 + ancho * 0.5, orilla(uu, tramo))));
  }
  junta *= 1.0 - 0.8 * testa;
  let h = clave_tabla(fila, indice, 7.0, s + 2u);
  let b = pcg32(h);
  let tono = parte_tabla(h, 0u);
  let giro = parte_tabla(h, 16u) - 0.5;
  let vc = v - (fila + 0.5) * e;
  let dv = vc - (parte_tabla(h, 8u) - 0.5) * 1.5 * e - giro * 0.10 * ul;
  let dw = w + (0.35 + 1.5 * parte_tabla(h, 24u)) * e - (parte_tabla(b, 16u) - 0.5) * 0.16 * ul;
  let tu = nubes_mat(vec3f(u * 0.007 + tono * 61.0, v * 0.03, w * 0.03), 2u, s + 1u, true);
  var radio = sqrt(dv * dv + dw * dw + 4.0) + tu * e * 0.14;
  var vv = v + u * giro * 0.03;
  var nudo = 0.0;
  var borde = 0.0;
  if (nudos > 0u && testa < 1.0) {
    let paso = 3.4 * e;
    let pos = u + parte_tabla(b, 24u) * paso;
    let celda_n = entera(pos / paso);
    let k = clave_tabla(celda_n, fila, 9.0, s + 3u);
    if ((k & 255u) < nudos) {
      let r = e * (0.045 + 0.075 * parte_tabla(k, 24u));
      let du = (pos - (celda_n + 0.5 + (parte_tabla(k, 8u) - 0.5) * 0.35) * paso) / 1.45;
      let dn = vc - (parte_tabla(k, 16u) - 0.5) * 0.5 * e;
      let d = sqrt(du * du + dn * dn) / r;
      let empuje = max(0.0, 1.0 - d * d / 17.64);
      let curva = empuje * empuje * r * (1.0 - testa);
      radio += curva * 2.6;
      vv += curva * 1.6 * clamp(dn / r, -1.0, 1.0);
      nudo = (1.0 - escalar(0.75, 1.02, d)) * (1.0 - testa);
      borde = (1.0 - escalar(0.0, 0.22, abs(d - 1.0))) * (1.0 - testa);
    }
  }
  let periodo = 2.0 + 3.6 * parte_tabla(b, 0u);
  let va = cabe_tabla(ancho / periodo);
  var veta = 0.33;
  if (va > 0.0) {
    let fase = radio / periodo;
    let aro = floor(fase);
    let x = fase - aro;
    let tinte = 0.45 + 0.75 * dado32(aro, fila, indice, s + 4u);
    veta = mix(0.33, escalar(0.25, 0.90, x) * (1.0 - escalar(0.93, 1.0, x)) * tinte, va);
  }
  let vf = cabe_tabla(ancho * 1.9);
  let vm = cabe_tabla(ancho * 6.67);
  let vp = cabe_tabla(ancho * 4.2);
  let fibra = fibra_tabla(vec3f(u * 0.05 + tono * 31.0, vv * 1.9, w * 1.9), s + 5u, vf);
  let fina = fibra_tabla(vec3f(u * 0.32, vv * 6.67 + tono * 17.0, w * 6.67), s + 7u, vm);
  var poro = 0.0;
  if (vp > 0.0) {
    poro = vp * (1.0 - 0.45 * veta) * 0.55 * escalar(0.30, 0.86, ruido32(vec3f(u * 0.12, vv * 4.2 + tono * 11.0, w * 4.2), s + 6u));
  }
  var raya = 0.0;
  let vr = cabe_tabla(ancho * 3.0);
  if (vr > 0.0 && m.desgaste > 0.0 && testa < 1.0) {
    let a = u / 32.0;
    let c = v / 14.0;
    let g = clave_tabla(a, c, fila, s + 17u);
    if ((g & 255u) < 40u) {
      let dx = a - floor(a) - 0.35 - parte_tabla(g, 8u) * 0.3;
      let dy = c - floor(c) - 0.2 - parte_tabla(g, 16u) * 0.6;
      let dist = abs(dy + dx * (parte_tabla(g, 24u) - 0.5)) * 14.0;
      raya = vr * m.desgaste * (1.0 - testa) * (1.0 - escalar(0.03, 0.18, dist)) * (1.0 - escalar(0.12, 0.3, abs(dx)));
    }
  }
  var grieta = 0.0;
  let vg = cabe_tabla(ancho * 0.5);
  if (vg > 0.0 && testa > 0.0 && dv * dv + dw * dw > 0.000001) {
    let ang = atan2(dv, dw) * 7.0 + 3.0;
    let sector = floor(ang);
    let corte = dado32(sector, fila, indice, s + 6u);
    if (corte > 0.8) {
      let dist = abs(ang - sector - 0.5 - tu * 0.6) * radio / 7.0;
      grieta = vg * testa * (1.0 - escalar(0.0, 0.55 + ancho * 0.4, dist)) * escalar(0.35 * e, 0.8 * e, radio * (0.6 + corte));
    }
  }
  t.alto = 0.035 * fibra + 0.012 * fina - 0.045 * veta - 0.055 * poro - 0.7 * junta - 0.08 * raya + 0.10 * nudo - 0.12 * borde - 0.3 * grieta;
  if (solo) { return t; }
  let hilo = 0.20 * fibra + 0.26 * fina;
  var gasto = 0.0;
  var mancha = 0.0;
  if (m.desgaste > 0.0) {
    gasto = escalar(0.02, 0.34, nubes_mat(vec3f(u * 0.017, v * 0.02, w * 0.02), 3u, s + 9u, true) + hilo * 0.48) * m.desgaste;
    mancha = escalar(0.12, 0.4, nubes_mat(vec3f(u * 0.023, v * 0.03, 4.0), 3u, s + 14u, true) - hilo * 0.6) * m.desgaste;
  }
  let albura = escalar(0.75 * e, 1.1 * e, radio);
  let calidez = parte_tabla(b, 8u) - 0.5;
  let color = base.color * vec3f(1.0 + 0.05 * calidez, 1.0 - 0.1 * calidez, 1.0 - 0.3 * calidez);
  let oscuro = base.color * vec3f(0.42, 0.3, 0.22);
  t.color = color * ((1.08 - 0.50 * veta) * (1.0 + hilo) * (0.78 + 0.42 * tono) * (1.0 - 0.55 * poro) * (1.0 + 0.16 * albura));
  t.color = mix(mix(t.color, oscuro, 0.85 * nudo), oscuro * 0.45, 0.6 * borde);
  t.color = mix(t.color, m.otro, (0.38 * gasto + 0.35 * raya) * (1.0 - testa)) * ((1.0 - 0.4 * mancha) * (1.0 - 0.85 * junta) * (1.0 - 0.36 * testa) * (1.0 - 0.6 * grieta));
  t.color = clamp(t.color, vec3f(0.0), vec3f(1.0));
  t.aspereza = clamp(base.aspereza + 0.16 * gasto - 0.12 * mancha + 0.16 * poro + 0.31 * hilo - 0.10 * veta + 0.2 * testa, 0.1, 1.0);
  if (!lejano) {
    let perdida = perdida_tabla(vf, 0.035 * 1.9) + perdida_tabla(vm, 0.012 * 6.67) + perdida_tabla(vp, 0.03 * 4.2) + perdida_tabla(va, 0.045 / periodo);
    let alfa = t.aspereza * t.aspereza;
    t.aspereza = sqrt(sqrt(min(1.0, alfa * alfa + 2.0 * min(0.0225, perdida * m.relieve * m.relieve))));
  }
  return t;
}

fn termina_materia(m: Hecha, valor: Toca, q: vec3f, sube: f32, canto: f32, solo: bool) -> Toca {
  var t = valor;
  if (m.polvo > 0.0 && sube > 0.0 && !solo) {
    let cae = clamp(sube * sube * m.polvo * (0.55 + 0.45 * escalar(-0.25, 0.3, nubes_mat(q * 0.09, 4u, m.semilla + 200u, (m.n1 & 4u) != 0u)) + 0.5 * clamp(-canto, 0.0, 1.0)), 0.0, 0.9);
    t.color = mix(t.color, vec3f(0.36, 0.33, 0.29), cae);
    t.aspereza = mix(t.aspereza, 0.95, cae);
    t.metal *= 1.0 - cae;
  }
  t.alto *= m.relieve;
  return t;
}

// Las capas de `nubes32` que caben en el punto. Las demás ni se calculan.
fn nubes_punto(p: vec3f, capas: u32, s: u32, ancho: f32) -> f32 {
  var suma = 0.0;
  var peso = 0.5;
  var ciclos = ancho;
  var q = p;
  for (var i = 0u; i < capas; i++) {
    let v = cabe_tabla(ciclos);
    if (v == 0.0) { break; }
    suma += ruido32(q, s + i) * peso * v;
    peso *= 0.5;
    ciclos *= 2.0;
    q = vec3f(q.x * 1.62 + q.y * 1.18 + 7.3, q.y * 1.62 - q.x * 1.18 + 3.1, q.z * 2.03 + 1.7);
  }
  return suma;
}

fn plano_ladrillo(m: Hecha, q: vec3f, n: vec3f) -> vec2f {
  if ((m.n1 & 65536u) != 0u && max(abs(dot(n, m.u)), abs(dot(n, m.v))) >= abs(dot(n, m.w))) { return vec2f(dot(q, m.u) + dot(q, m.v), dot(q, m.w)); }
  return plano_de(m, q, n);
}

// Cada junta se corre un poco: de ahí salen hiladas y piezas de otro tamaño. `nudos` lleva la variedad, de 0 a 256.
fn ladrillo_nuevo(m: Hecha, base: Toca, a: f32, b: f32, ancho: f32, lejano: bool, solo: bool) -> Toca {
  var t = base;
  let s = m.semilla;
  let e = m.escala;
  let d = m.desgaste;
  let varia = f32((m.n1 >> 7u) & 511u) / 256.0;
  // El grano mide lo mismo en milímetros en cualquier ladrillo. Si su altura creciera con la pieza, un muro parecería alfombra.
  let g = min(e, 24.0);
  let alto = e * 0.32;
  let grano = nubes_punto(vec3f(a * 0.35, b * 0.35, 0.0), 4u, s, ancho * 0.35);
  let y = b + ruido32(vec3f(a * 0.035, b * 0.035, 7.0), s + 9u) * e * 0.014;
  let kb = entera(y / alto + 0.5);
  let jb = (kb + (dado32(kb, 1.0, 1.0, s + 3u) - 0.5) * 0.17 * varia) * alto;
  let fila = select(kb - 1.0, kb, y > jb);
  let dy = abs(y - jb);
  let x = a + select(e * 0.5, 0.0, floor(fila * 0.5) * 2.0 == fila);
  let ka = entera(x / e + 0.5);
  let hv = clave_tabla(ka, fila, 2.0, s + 4u);
  let ja = (ka + (parte_tabla(hv, 0u) - 0.5) * 0.26 * varia) * e + (parte_tabla(hv, 8u) - 0.5) * 0.3 * varia * (y - (fila + 0.5) * alto);
  let cual = select(ka - 1.0, ka, x > ja);
  let dx = abs(x - ja);
  // Una clave por pieza. De ella salen el tono, el ladeo, las cuatro esquinas y la porosidad.
  let h = clave_tabla(cual, fila, 3.0, s + 2u);
  let h2 = pcg32(h);
  let h3 = pcg32(h2);
  let r = 0.5 + (parte_tabla(h, 0u) - 0.5) * varia;
  let r2 = 0.5 + (parte_tabla(h, 8u) - 0.5) * varia;
  let i1 = (parte_tabla(h, 16u) - 0.5) * varia;
  let i2 = (parte_tabla(h, 24u) - 0.5) * varia;
  let sale = (parte_tabla(h3, 8u) - 0.5) * varia;
  let esquina = select(0u, 8u, x > (cual + 0.5) * e) + select(0u, 16u, y > (fila + 0.5) * alto);
  let gasta = parte_tabla(h2, esquina);
  let vuelta = e * min(0.12, 0.025 + 0.13 * gasta * gasta * (0.45 + d));
  var cerca = min(dx, dy);
  if (dx < vuelta && dy < vuelta) { cerca = vuelta - sqrt((vuelta - dx) * (vuelta - dx) + (vuelta - dy) * (vuelta - dy)); }
  let bulto = ruido32(vec3f(a * 5.5 / e, b * 5.5 / e, 0.0), s + 10u);
  let borde = cerca - escalar(0.18, 0.7, bulto) * (0.15 + 1.3 * d * parte_tabla(h3, 16u)) * e * 0.055 + grano * g * 0.016;
  let medio = max(e * 0.018, ancho * 0.9) * 0.5;
  let junta = 1.0 - escalar(e * 0.027 - medio, e * 0.027 + medio, borde);
  let lomo = escalar(e * 0.03, e * 0.10, borde);
  // Un solo ruido fino: arena en el mortero, poros en la pieza. Vale 0 donde cambia de uno a otro.
  let arena = junta > 0.5;
  let ritmo = select(0.75, 1.5, arena);
  let vf = cabe_tabla(ancho * ritmo);
  let fino = abs(2.0 * junta - 1.0) * fibra_tabla(select(vec3f(a * 0.525, b * 0.75, 0.0), vec3f(a * 1.5, b * 1.5, 5.0), arena), s + 11u, vf);
  let poro = escalar(0.35, 0.8, fino) * (0.2 + 0.8 * parte_tabla(h3, 0u));
  let ladeo = i1 * (x / e - cual - 0.5) + i2 * (y / alto - fila - 0.5);
  // El mortero queda a ras en unas partes y hundido en otras.
  let fondo = e * (0.0 - 0.045 - 0.04 * escalar(-0.25, 0.35, grano * g / e + 0.25 * bulto) - 0.005 * escalar(0.0, 0.03 * e, e * 0.027 - borde));
  let cuerpo = e * (0.05 * sale + 0.05 * ladeo - 0.03 * (1.0 - lomo) * (1.0 - lomo)) + g * (0.022 * grano - 0.014 * poro - 0.004 * fino) + (e - g) * 0.004 * bulto;
  t.alto = mix(cuerpo, fondo + g * (0.007 * fino + 0.012 * grano), junta);
  if (solo) { return t; }
  let quemado = escalar(0.84, 0.93, r);
  let lado = select(0.0, escalar(-0.5, 0.6, (x / e - cual - 0.5) * select(-1.0, 1.0, i1 > 0.0) + 0.5 * grano), sale > 0.05);
  let valor = (0.60 + 0.62 * r) * (1.0 - 0.62 * quemado) * (1.0 - 0.30 * lado) * (1.0 + 0.42 * grano) * (1.0 - 0.4 * poro) * (1.0 + 0.07 * fino) * (1.0 + 0.22 * (1.0 - lomo) * (1.0 - quemado));
  var barro = base.color * vec3f(1.0 + 0.22 * (r2 - 0.5), 1.0 + 0.34 * max(r2 - 0.5, 0.0), 1.0 - 0.25 * (r2 - 0.5)) * valor;
  if (d > 0.0) {
    let sal = escalar(0.02, 0.42, nubes_punto(vec3f(a * 2.2 / e, b * 2.2 / e, 0.0), 3u, s + 15u, ancho * 2.2 / e) + 0.30 * (1.0 - escalar(0.0, e * 0.16, cerca))) * d * 0.22;
    barro = mix(barro, m.otro * 1.05, sal);
  }
  let mortero = m.otro * ((0.93 + 0.32 * grano + 0.16 * fino) * (1.0 - 0.12 * escalar(-0.004 * e, 0.026 * e, borde)));
  t.color = mix(barro, mortero, junta);
  if (d > 0.0) { t.color *= (1.0 - 0.35 * d * escalar(0.0, 0.45, nubes_punto(vec3f(a * 5.0 / e, b * 0.7 / e, 1.0), 3u, s + 13u, ancho * 5.0 / e))); }
  t.color = clamp(t.color, vec3f(0.0), vec3f(1.0));
  t.aspereza = clamp(base.aspereza + 0.08 * grano + 0.05 * junta, 0.3, 1.0);
  if (!lejano) {
    let perdida = perdida_tabla(vf, g * mix(0.004, 0.007, junta) * ritmo);
    let alfa = t.aspereza * t.aspereza;
    t.aspereza = sqrt(sqrt(min(1.0, alfa * alfa + 2.0 * min(0.0225, perdida * m.relieve * m.relieve))));
  }
  return t;
}

fn dibujo_en(m: Hecha, base: Toca, q: vec3f, mira: vec3f, sube: f32, canto: f32, ancho: f32, lejano: bool, solo: bool) -> Toca {
  var t = base;
  if (m.clase == 5u) { let ab = plano_ladrillo(m, q, mira); t = ladrillo_nuevo(m, base, ab.x, ab.y, ancho, lejano, solo); }
  else {
    var v = dot(q, m.v);
    if ((m.n1 & 8u) != 0u) { v += m.escala * 0.5; }
    t = tabla_nueva(m, base, dot(q, m.u), v, dot(q, m.w), dot(mira, m.u), dot(mira, m.v), ancho, lejano, solo);
  }
  return termina_materia(m, t, q, sube, canto, solo);
}

@si
fn inclusion(a: f32, b: f32, tam: f32, ancho: f32, densidad: f32, s: u32) -> f32 {
  let media = 0.050 * densidad;
  let peso = cabe_tabla(ancho / (0.19 * tam));
  if (peso == 0.0 || densidad == 0.0) { return media; }
  let u = a / tam; let v = b / tam;
  let h = clave_tabla(u, v, 0.0, s);
  if (parte_tabla(h, 0u) >= densidad) { return media * (1.0 - peso); }
  let k = pcg32(h);
  let r = 0.085 + 0.235 * parte_tabla(h, 8u);
  let x = (u - floor(u) - 0.5 - (0.98 - 2.0 * r) * (parte_tabla(h, 16u) - 0.5)) / r;
  let y = (v - floor(v) - 0.5 - (0.98 - 2.0 * r) * (parte_tabla(h, 24u) - 0.5)) / r;
  let giro = parte_tabla(k, 0u) * 3.14159265;
  let d = (x * cos(giro) + y * sin(giro)) * parte_tabla(k, 8u);
  let f = 1.0 - escalar(0.04, 1.0, x * x + y * y + 1.7 * d * d);
  return mix(media, f, peso);
}

fn granos(a: f32, b: f32, ancho: f32, densidad: f32, s: u32, tierra: bool) -> f32 {
  let grande = select(4.6, 8.7, tierra); let fino = select(0.96, 2.85, tierra);
  return inclusion(a, b, grande, ancho, densidad, s) + 0.55 * inclusion(0.8 * a + 0.6 * b, 0.8 * b - 0.6 * a, fino, ancho, densidad, s + 1u);
}

fn suelo(m: Hecha, q: vec3f, n: vec3f, canto: f32, ancho: f32, lejano: bool) -> Toca {
  let k = m.escala / 50.0;
  let p = q / k; let huella = ancho / k;
  let s = m.semilla; let tierra = m.clase == 19u; let densidad = m.otro.y;
  let ab = plano_de(m, p, n);
  var piedras = 0.0;
  if ((m.n1 & 32u) != 0u) {
    let pesos = pesos_lados(m, n);
    let u = dot(p, m.u); let v = dot(p, m.v); let w = dot(p, m.w);
    for (var i = 0u; i < 3u; i++) {
      let x = select(u, v, i == 0u); let y = select(w, v, i == 2u);
      if (pesos[i] > 0.0) { piedras += pesos[i] * granos(x, y, huella, densidad, s + 6u, tierra); }
    }
  } else { piedras = granos(ab.x, ab.y, huella, densidad, s + 6u, tierra); }
  let vf = cabe_tabla(huella * 6.25); let vg = cabe_tabla(huella * 1.65); let vt = cabe_tabla(huella * 0.19);
  let fino = fibra_tabla(p * 6.25, s + 1u, vf);
  let grano = fibra_tabla(p * 1.65, s + 2u, vg);
  let masa = fibra_tabla(p * 0.19, s + 3u, vt);
  let mancha = fibra_tabla(p * 0.016, s + 4u, cabe_tabla(huella * 0.016));
  let veta = fibra_tabla(p * 0.053, s + 5u, cabe_tabla(huella * 0.053));
  let agua = m.otro.x * escalar(-0.52, 0.42, mancha + 0.43 * veta + 0.14 * masa);
  var t = Toca(vec3f(0.0), 0.0, 0.0, 0.0);
  var perdida = perdida_tabla(vf, 0.012 * 6.25) + perdida_tabla(vg, 0.05 * 1.65);
  if (tierra) {
    let terron = escalar(-0.22, 0.61, masa + 0.23 * grano) * (1.0 - 0.55 * m.desgaste);
    let barro = mix(vec3f(0.092, 0.039, 0.017), vec3f(0.265, 0.138, 0.063), terron);
    let roca = vec3f(0.33, 0.285, 0.225) * (0.87 + 0.3 * veta + 0.14 * fino);
    t.color = mix(barro * (1.0 + 0.41 * fino + 0.29 * grano + 0.2 * veta), roca, min(1.0, piedras)) * (1.0 - 0.58 * agua);
    t.aspereza = 0.91 - 0.39 * agua - 0.17 * piedras + 0.046 * fino;
    t.alto = 0.012 * fino + 0.05 * grano + 0.73 * terron + 0.21 * veta + 0.82 * piedras;
    perdida += perdida_tabla(vt, 0.73 * 0.19);
  } else {
    var junta = 0.0;
    if (m.otro.z > 0.0) {
      let borde = min(orilla(ab.x + 19.0, 610.0), orilla(ab.y + 8.0, 305.0));
      junta = m.otro.z * (1.0 - escalar(0.35, 1.65 + huella, borde)) / (1.0 + huella * 0.5);
    }
    let roto = clamp(canto, 0.0, 1.0) * (0.32 + 0.68 * m.desgaste) * escalar(0.03, 0.65, masa + 0.46 * grano);
    let tono = 1.0 + 0.18 * fino + 0.14 * grano + 0.11 * masa + 0.12 * veta;
    t.color = vec3f(0.38, 0.362, 0.33) * (tono * (1.0 - 0.49 * agua) * (1.0 - 0.56 * piedras) * (1.0 - 0.25 * junta - 0.32 * roto));
    t.aspereza = 0.78 + 0.063 * fino + 0.1 * piedras - 0.22 * agua;
    t.alto = 0.012 * fino + 0.05 * grano + 0.08 * masa - 0.28 * piedras - 0.42 * junta - 0.65 * roto;
    perdida += perdida_tabla(vt, 0.08 * 0.19);
  }
  t.alto *= k;
  t.aspereza = clamp(t.aspereza, 0.08, 1.0);
  if (!lejano) {
    let alfa = t.aspereza * t.aspereza;
    t.aspereza = sqrt(sqrt(min(1.0, alfa * alfa + 2.0 * min(0.0225, perdida * m.relieve * m.relieve))));
  }
  return t;
}

fn pared_lados(m: Hecha, base: Toca, q: vec3f, mira: vec3f, solo: bool) -> Toca {
  let s = m.semilla; let e = m.escala; let a32 = (m.n1 & 4u) != 0u;
  let u = dot(q, m.u); let v = dot(q, m.v); let w = dot(q, m.w);
  let pesos = pesos_lados(m, mira); let p = pesos / length(pesos);
  var grano = 0.0; var onda = 0.0; var gasto = 0.0; var rastro = 0.0;
  for (var i = 0u; i < 3u; i++) {
    let peso = p[i];
    if (peso == 0.0) { continue; }
    let a = select(u, v, i == 0u); let b = select(w, v, i == 2u);
    let pn = vec3f(a, b, 0.0);
    grano += peso * nubes_mat(pn * 0.35, 4u, s, a32);
    onda += peso * nubes_mat(pn * (1.6 / e), 4u, s + 5u, a32);
    if (m.desgaste > 0.0) {
      gasto += peso * nubes_mat(pn * (2.7 / e), 5u, s + 12u, a32);
      if (!solo) { rastro += peso * nubes_mat(vec3f(a * 5.0 / e, b * 0.7 / e, 1.0), 4u, s + 13u, a32); }
    }
  }
  let falta = escalar(0.16, 0.2, gasto - 0.24 * (1.0 - m.desgaste)) * escalar(0.0, 0.05, m.desgaste);
  var t = base;
  t.color = mix(t.color * (1.0 + 0.1 * grano + 0.16 * onda), m.otro, falta) * (1.0 - 0.35 * escalar(0.0, 0.45, rastro) * m.desgaste);
  t.alto = 0.45 * grano + 0.8 * onda - 0.9 * falta;
  t.aspereza = clamp(t.aspereza + 0.08 * grano, 0.3, 1.0);
  return t;
}
@fin

// Con `solo` basta la altura. Roca y paneles van solo en el programa completo. Los planetas se resuelven en planeta.inc.
fn en_ancho(m: Hecha, base: Toca, q: vec3f, mira: vec3f, sube: f32, canto: f32, ancho: f32, lejano: bool, solo: bool) -> Toca {
  var t = base;
  let s = m.semilla; let e = m.escala; let a32 = (m.n1 & 4u) != 0u;
  let u = dot(q, m.u); var v = dot(q, m.v); let w = dot(q, m.w);
  switch (m.clase) {
    case 1u: {
      if ((m.n1 & 8u) != 0u) { v += e * 0.5; }
      let r = dado_mat(entera(v / e), 5.0, 1.0, s, a32);
      let tuerce = nubes_mat(vec3f(u * 0.011 + r * 61.0, v * 0.045, w * 0.045), 3u, s + 1u, a32);
      let veta = suave01(0.5 + 0.5 * sin(v * 0.42 + w * 0.6 + tuerce * 17.0 + r * 40.0));
      let fibra = ruido_mat(vec3f(u * 0.09 + r * 31.0, v * 2.6, w * 2.6), s + 5u, a32);
      let poro = escalar(0.5, 0.85, ruido_mat(vec3f(u * 0.14, v * 3.7 + r * 11.0, w * 3.7), s + 6u, a32));
      var junta = 1.0 - escalar(0.25, 1.1, orilla(v, e));
      if ((m.n1 & 8u) != 0u) { junta *= 1.0 - escalar(0.8, 0.97, abs(dot(mira, m.v))); }
      let raya = escalar(0.955, 0.985, 1.0 - abs(ruido_mat(vec3f(u * 0.03 + v * 0.05, v * 0.33 - u * 0.06, 2.0), s + 17u, a32))) * escalar(0.1, 0.5, ruido_mat(vec3f(u * 0.03, v * 0.03, 9.0), s + 18u, a32)) * m.desgaste;
      t.alto = 0.035 * fibra + 0.05 * veta - 0.07 * poro - 0.7 * junta - 0.12 * raya;
      if (!solo) {
        let gasto = escalar(0.02, 0.34, nubes_mat(vec3f(u * 0.017, v * 0.02, w * 0.02), 4u, s + 9u, a32)) * m.desgaste;
        let mancha = escalar(0.12, 0.4, nubes_mat(vec3f(u * 0.023, v * 0.03, 4.0), 3u, s + 14u, a32)) * m.desgaste;
        t.color *= (0.62 + 0.5 * veta) * (0.94 + 0.14 * fibra) * (0.8 + 0.4 * r) * (1.0 - 0.45 * poro);
        t.color = mix(t.color, m.otro, 0.4 * gasto + 0.35 * raya) * ((1.0 - 0.4 * mancha) * (1.0 - 0.85 * junta));
        t.aspereza = clamp(t.aspereza + 0.16 * gasto - 0.12 * mancha + 0.1 * poro + 0.05 * fibra, 0.1, 1.0);
      }
    }
    case 2u: {
      let salta = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes_mat(q * (30.0 / e), 3u, s + 11u, a32))) * m.desgaste;
      t.alto = 0.006 * ruido_mat(q * 2.2, s + 7u, a32) - 0.02 * salta;
      if (!solo) {
        let tono = nubes_mat(q * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_mat(q * (17.0 / e), 3u, s + 4u, a32);
        t.color = mix(t.color * (1.0 + 0.1 * tono), m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.15 * salta, 0.08, 1.0);
      }
    }
    case 3u: {
      let raya = ruido_mat(vec3f(u * 0.05, v * 5.5, w * 5.5), s, a32) * 0.6 + ruido_mat(vec3f(u * 0.11, v * 13.0, w * 13.0), s + 1u, a32) * 0.4;
      let ab = plano_de(m, q, mira);
      let rayon = max(rayones(ab, 0.31, e, s + 6u, a32), max(rayones(ab, 1.27, e, s + 7u, a32), rayones(ab, -0.86, e, s + 8u, a32))) * m.desgaste;
      t.alto = 0.004 * raya - 0.012 * rayon;
      if (!solo) {
        let huella = escalar(0.0, 0.45, nubes_mat(q * (4.0 / e), 4u, s + 3u, a32)) * m.desgaste;
        let filo = clamp(canto, 0.0, 1.0) * m.desgaste; let rincon = clamp(-canto, 0.0, 1.0) * m.desgaste;
        t.color = mix(mix(t.color * (0.985 + 0.03 * raya), m.otro, 0.08 * huella + 0.6 * rincon), vec3f(0.95), 0.22 * filo + 0.12 * rayon);
        t.aspereza = clamp(t.aspereza + 0.05 * raya + 0.16 * huella + 0.12 * rayon - 0.1 * filo, 0.06, 1.0);
      }
    }
    case 4u, 5u: {@si
      if (m.clase == 4u && (m.n1 & 32u) != 0u) { t = pared_lados(m, base, q, mira, solo); } else {
@fin
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
      let pn = vec3f(a, b, 0.0);
      let grano = nubes_mat(pn * 0.35, 4u, s, a32);
      if (m.clase == 5u) {
        let alto = e * 0.32;
        let fila = entera(b / alto);
        let x = a + select(e * 0.5, 0.0, floor(fila * 0.5) * 2.0 == fila) + ruido_mat(vec3f(a * 0.05, b * 0.05, 3.0), s + 8u, a32) * e * 0.012;
        let y = b + ruido_mat(vec3f(a * 0.05, b * 0.05, 7.0), s + 9u, a32) * e * 0.012;
        let cual = entera(x / e);
        let r = dado_mat(cual, fila, 2.0, s + 2u, a32); let r2 = dado_mat(cual, fila, 4.0, s + 2u, a32);
        let dx = orilla(x, e); let dy = orilla(y, alto); let vuelta = e * 0.06;
        var cerca = min(dx, dy);
        if (dx < vuelta && dy < vuelta) { cerca = vuelta - sqrt((vuelta - dx) * (vuelta - dx) + (vuelta - dy) * (vuelta - dy)); }
        let mordida = escalar(0.1, 0.55, ruido_mat(pn * (7.0 / e), s + 10u, a32)) * (0.3 + m.desgaste) * e * 0.045;
        let borde = cerca - mordida + grano * e * 0.014;
        let junta = 1.0 - escalar(e * 0.016, e * 0.034, borde);
        let lomo = escalar(e * 0.03, e * 0.085, borde);
        let poro = escalar(0.4, 0.75, ruido_mat(pn * 0.8, s + 11u, a32)) * escalar(-0.2, 0.3, ruido_mat(pn * 0.12, s + 16u, a32));
        let ladeo = (dado_mat(cual, fila, 5.0, s + 2u, a32) - 0.5) * (x / e - cual - 0.5) + (dado_mat(cual, fila, 6.0, s + 2u, a32) - 0.5) * (y / alto - floor(y / alto) - 0.5);
        let cuerpo = 0.02 * grano + 0.045 * (r - 0.5) + 0.035 * ladeo - 0.022 * (1.0 - lomo) - 0.016 * poro;
        t.alto = e * mix(cuerpo, 0.012 * grano - 0.085, junta);
        if (!solo) {
          let barro = t.color * vec3f(1.0 + 0.16 * (r2 - 0.5), 1.0, 1.0 - 0.3 * (r2 - 0.5)) * ((0.64 + 0.55 * r) * (1.0 + 0.4 * grano) * (1.0 - 0.45 * escalar(0.8, 0.9, r2)) * (1.0 - 0.35 * poro) * (1.0 + 0.15 * (1.0 - lomo)));
          let sal = escalar(0.12, 0.5, nubes_mat(pn * (2.2 / e), 3u, s + 15u, a32)) * m.desgaste * 0.3;
          t.color = mix(mix(barro, m.otro, sal), m.otro * (0.9 + 0.35 * grano), junta);
        }
      } else {
        let onda = nubes_mat(pn * (1.6 / e), 4u, s + 5u, a32);
        let falta = escalar(0.16, 0.2, nubes_mat(pn * (2.7 / e), 5u, s + 12u, a32) - 0.24 * (1.0 - m.desgaste)) * escalar(0.0, 0.05, m.desgaste);
        t.color = mix(t.color * (1.0 + 0.1 * grano + 0.16 * onda), m.otro, falta);
        t.alto = 0.45 * grano + 0.8 * onda - 0.9 * falta;
      }
      if (!solo) { t.color *= 1.0 - 0.35 * escalar(0.0, 0.45, nubes_mat(vec3f(a * 5.0 / e, b * 0.7 / e, 1.0), 4u, s + 13u, a32)) * m.desgaste; }
      t.aspereza = clamp(t.aspereza + 0.08 * grano, 0.3, 1.0);@si
      }
@fin
    }
    case 9u: {
      let doblez = nubes_mat(q * (5.0 / e), 4u, s, a32);
      t.alto = 0.5 * doblez;
      if (!solo) {
        let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
        let r = length(ab); let g1 = e * 0.0045;
        let diente = e * (0.3 + 0.028 * clamp(sin(atan2(b, a) * 14.0) * 3.0, -1.0, 1.0));
        var linea = max(renglon(r - diente, g1), max(renglon(r - e * 0.2, g1), renglon(r - e * 0.07, g1)));
        let raya = escalar(-0.2, 0.0, sin((a + b) * 60.0 / e));
        linea = max(linea, 0.7 * raya * max(renglon(a, g1 * 0.6), renglon(b, g1 * 0.6)) * (1.0 - escalar(e * 0.4, e * 0.41, r)));
        linea = max(linea, 0.22 * max(renglon(orilla(a, e * 0.1), g1 * 0.5), renglon(orilla(b, e * 0.1), g1 * 0.5)));
        t.color = mix(t.color * (1.0 + 0.3 * doblez), m.otro, linea);
      }
    }
    case 10u: {
      let hilo = e * 0.02;
      var cruce = 0.0; var grueso = 0.0; var perdida = 0.0;
      if ((m.n1 & 8u) != 0u) {
        let p = pesos_lados(m, mira);
        let vc = cabe_tabla(ancho / hilo); let vg = cabe_tabla(ancho * 0.4 / hilo);
        for (var i = 0u; i < 3u; i++) {
          let peso = p[i];
          if (peso == 0.0) { continue; }
          let a = select(u, v, i == 0u); let b = select(w, v, i == 2u);
          if (vc > 0.0) { cruce += peso * (sin(a * 6.283185307 / hilo) * sin(b * 6.283185307 / hilo)); }
          if (vg > 0.0) { grueso += peso * (ruido_mat(vec3f(a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, a32) + ruido_mat(vec3f(a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1u, a32)); }
        }
        cruce *= vc; grueso *= vg;
        if (!lejano && !solo) { perdida = perdida_tabla(vc, 0.16) + 2.0 * perdida_tabla(vg, 0.1 * 0.4); }
      } else {
        let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
        cruce = sin(a * 6.283185307 / hilo) * sin(b * 6.283185307 / hilo);
        grueso = ruido_mat(vec3f(a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, a32) + ruido_mat(vec3f(a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1u, a32);
      }
      t.alto = hilo * (0.16 * cruce + 0.1 * grueso);
      if (!solo) {
        let usado = nubes_mat(q * (5.0 / e), 4u, s + 2u, a32);
        let gasto = escalar(0.15, 0.8, canto * 1.2 + usado * 0.9) * m.desgaste;
        t.color = mix(t.color * ((0.86 + 0.14 * cruce) * (1.0 + 0.1 * grueso) * (1.0 + 0.3 * usado)), m.otro, 0.7 * gasto);
        t.aspereza = clamp(t.aspereza + 0.12 * usado + 0.1 * gasto, 0.3, 1.0);
        if (perdida > 0.0 && m.relieve > 0.0) {
          let alfa = t.aspereza * t.aspereza;
          t.aspereza = sqrt(sqrt(min(1.0, alfa * alfa + 2.0 * min(0.0225, perdida * m.relieve * m.relieve))));
        }
      }
    }
    case 11u: {
      let hoja = e * 0.012;
      let corre_hoja = ruido_mat(vec3f(v * 1.5 / e, w * 1.5 / e, 3.0), s, a32) * hoja * 1.5;
      let r = dado_mat(entera((u + corre_hoja) / hoja), 1.0, 1.0, s + 1u, a32);
      let grupo = ruido_mat(vec3f((u + corre_hoja) * 0.18 / hoja, v * 0.6 / e, w * 0.6 / e), s + 2u, a32);
      t.alto = hoja * (0.5 * r + 0.8 * grupo);
      if (!solo) { t.color = mix(t.color * ((0.74 + 0.3 * r) * (1.0 + 0.12 * grupo)), m.otro, escalar(-0.1, 0.5, nubes_mat(q * (3.0 / e), 4u, s + 3u, a32)) * m.desgaste * 0.6); }
    }
    case 12u: {
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
      let onda = sin(a * 6.283185307 / (e * 0.075));
      let fibra = ruido_mat(vec3f(a * 9.0 / e, b * 60.0 / e, 1.0), s, a32) + 0.6 * ruido_mat(vec3f(a * 70.0 / e, b * 14.0 / e, 2.0), s + 1u, a32);
      let golpe = nubes_mat(q * (2.6 / e), 4u, s + 2u, a32);
      t.alto = e * (0.0003 * onda + 0.0004 * fibra + 0.009 * golpe);
      if (!solo) {
        let usado = escalar(0.1, 0.8, canto * 1.3 + golpe * 0.8) * m.desgaste;
        let mancha = escalar(0.1, 0.45, nubes_mat(q * (1.3 / e), 3u, s + 3u, a32)) * m.desgaste;
        t.color = mix(t.color * ((1.0 + 0.01 * onda) * (1.0 + 0.07 * fibra) * (1.0 + 0.16 * golpe) * (1.0 - 0.22 * mancha)), m.otro, 0.65 * usado);
        t.aspereza = clamp(t.aspereza + 0.06 * fibra, 0.5, 1.0);
      }
    }
    case 13u: {
      let onda = nubes_mat(q * (2.2 / e), 3u, s, a32);
      let g = q * (9.0 / e) + vec3f(0.3 * onda);
      let c = vec3f(entera(g.x), entera(g.y), entera(g.z));
      let en = vec3f(0.3 + 0.4 * dado_mat(c.x, c.y, c.z, s + 5u, a32), 0.3 + 0.4 * dado_mat(c.x, c.y, c.z, s + 6u, a32), 0.3 + 0.4 * dado_mat(c.x, c.y, c.z, s + 7u, a32));
      let r = 0.26 * dado_mat(c.x, c.y, c.z, s + 8u, a32) - 0.06;
      var peca = 0.0;
      if (r > 0.02) { peca = 1.0 - escalar(r * 0.6, r, length(g - c - en)); }
      t.alto = e * (0.006 * onda - 0.0015 * peca);
      if (!solo) {
        let barro = escalar(0.2, 0.9, canto + 0.5 * onda) * m.desgaste;
        let huella = escalar(0.0, 0.4, nubes_mat(q * (3.0 / e), 4u, s + 2u, a32)) * m.desgaste;
        t.color = mix(t.color * (1.0 + 0.12 * onda), m.otro, max(0.55 * peca * m.desgaste, 0.8 * barro));
        t.aspereza = clamp(t.aspereza + 0.12 * huella + 0.3 * barro, 0.04, 1.0);
      }
    }
    @si
    case 7u: {
      let d = q / e;
      let hoyo = crateres(d * 1.3, s, a32) + 0.45 * crateres(d * 3.7, s + 10u, a32) + 0.2 * crateres(d * 9.1, s + 20u, a32);
      let fino = nubes_mat(d * 6.0, 5u, s + 40u, a32);
      t.alto = e * (0.16 * hoyo + 0.03 * fino);
      t.aspereza = 1.0;
      if (!solo) {
        let mar = escalar(-0.05, 0.2, nubes_mat(d * 0.8, 4u, s + 30u, a32));
        t.color = mix(t.color, m.otro, 0.7 * mar) * clamp(1.0 + 0.5 * fino + 0.5 * hoyo, 0.2, 1.6);
      }
    }
    case 8u: {
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
      var pa = e; var pb = e * 0.62;
      var ca = entera(a / pa); var cb = entera(b / pb);
      let corte = dado_mat(ca, cb, 3.0, s + 20u, a32);
      if (corte > 0.45) { pa *= 0.5; ca = entera(a / pa) + 5000.0; }
      if (corte > 0.72) { pb *= 0.5; cb = entera(b / pb) + 5000.0; }
      let r = dado_mat(ca, cb, 1.0, s + 21u, a32);
      let grueso = e * 0.012;
      let oa = orilla(a, pa); let ob = orilla(b, pb);
      let junta = 1.0 - escalar(grueso * 0.4, grueso, min(oa, ob));
      let remache = 1.0 - escalar(grueso * 0.7, grueso * 1.1, length(vec2f(oa - grueso * 4.0, ob - grueso * 4.0)));
      let salta = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes_mat(q * (30.0 / e), 3u, s + 11u, a32))) * m.desgaste;
      t.alto = 0.006 * ruido_mat(q * 2.2, s + 7u, a32) + grueso * (0.5 * remache - 1.3 * junta + 0.25 * r) - 0.02 * salta;
      if (!solo) {
        let tono = nubes_mat(q * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_mat(q * (17.0 / e), 3u, s + 4u, a32);
        let mugre = escalar(0.0, 0.42, nubes_mat(vec3f(u * 1.3 / e, v * 9.0 / e, w * 9.0 / e), 4u, s + 23u, a32)) * m.desgaste;
        t.color *= (1.0 + 0.1 * tono) * (0.84 + 0.24 * r);
        if (r > 0.9) { t.color = mix(t.color, m.otro, 0.75); }
        t.color *= (1.0 - 0.75 * junta) * (1.0 - 0.5 * mugre) * (1.0 - 0.25 * remache);
        t.color = mix(t.color, m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.22 * (r - 0.5) + 0.3 * mugre + 0.15 * salta, 0.08, 1.0);
      }
    }
    @fin
    default: { return t; }
  }
  if (m.polvo > 0.0 && sube > 0.0 && !solo) {
    let cae = clamp(sube * sube * m.polvo * (0.55 + 0.45 * escalar(-0.25, 0.3, nubes_mat(q * 0.09, 4u, s + 200u, a32)) + 0.5 * clamp(-canto, 0.0, 1.0)), 0.0, 0.9);
    t.color = mix(t.color, vec3f(0.36, 0.33, 0.29), cae);
    t.aspereza = mix(t.aspereza, 0.95, cae);
    t.metal *= 1.0 - cae;
  }
  t.alto *= m.relieve;
  return t;
}

fn en(m: Hecha, base: Toca, q: vec3f, mira: vec3f, sube: f32, canto: f32, solo: bool) -> Toca {
  return en_ancho(m, base, q, mira, sube, canto, 0.0, false, solo);
}
);
