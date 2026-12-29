// Mejoras para los materiales en la tarjeta, controladas por bits en `Hecha.n1` (solo para `clase != 14u`).
// Bit 0 (1u): atajos sin cambio de imagen (64 bits con operaciones de la tarjeta, omitir capas en 0, reusar esquinas en relieve).
// Bit 1 (2u): derivada analítica del relieve en una sola evaluación (regla de la cadena en octavas giradas y quiebres acotados).
// Bit 2 (4u): números de 32 bits (PCG-RXS-M-XS) solo para las vetas y manchas; apagado por omisión.
static const char *const MATERIA_RAPIDA = TEXTO(
struct Toca3 { t: Toca, hu: f32, hv: f32 }
struct TocaGrad { t: Toca, grad: vec3f }
struct EjesPlano { ea: vec3f, eb: vec3f, a: f32, b: f32 }

// @hlsl_u64_inicio
fn por32_k(a: u32, bl: u32, bh: u32, b: u32) -> vec2u {
  let al = a & 0xffffu; let ah = a >> 16u;
  let m = ah * bl + ((al * bl) >> 16u);
  let n = al * bh + (m & 0xffffu);
  return vec2u(a * b, ah * bh + (m >> 16u) + (n >> 16u));
}
fn sal_nat(s: u32) -> vec2u {
  let p = por32_k(s, 0x7c15u, 0x7f4au, 0x7f4a7c15u);
  return vec2u(p.x, p.y + s * 0x9e3779b9u);
}
fn revolver_nat(x: vec2u) -> vec2u {
  let a = x ^ corre(x, 30u);
  let p1 = por32_k(a.x, 0xe5b9u, 0x1ce4u, 0x1ce4e5b9u);
  let h1 = vec2u(p1.x, p1.y + a.x * 0xbf58476du + a.y * 0x1ce4e5b9u);
  let b = h1 ^ corre(h1, 27u);
  let p2 = por32_k(b.x, 0x11ebu, 0x1331u, 0x133111ebu);
  let h2 = vec2u(p2.x, p2.y + b.x * 0x94d049bbu + b.y * 0x133111ebu);
  return h2 ^ corre(h2, 31u);
}
// @hlsl_u64_fin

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
fn celda_n(x: u32, y: u32, z: u32, sal: vec2u) -> f32 {
  return fraccion(revolver_nat(vec2u(x | (y << 21u), (y >> 11u) | (z << 10u)) ^ sal));
}
fn dado_n(x: f32, y: f32, z: f32, s: u32, a32: bool) -> f32 {
  if (a32) { return dado32(x, y, z, s); }
  return celda_n(u32(entera(x) + ORIGEN), u32(entera(y) + ORIGEN), u32(entera(z) + ORIGEN), sal_nat(s));
}
fn mezcla8(v000: f32, v100: f32, v010: f32, v110: f32, v001: f32, v101: f32, v011: f32, v111: f32, f: vec3f) -> f32 {
  let a = mix(mix(v000, v100, f.x), mix(v010, v110, f.x), f.y);
  let b = mix(mix(v001, v101, f.x), mix(v011, v111, f.x), f.y);
  return mix(a, b, f.z) * 2.0 - 1.0;
}
fn ruido_n(p: vec3f, s: u32, a32: bool) -> f32 {
  let c = floor(clamp(p, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g = clamp(p - c, vec3f(0.0), vec3f(1.0));
  let f = g * g * (3.0 - 2.0 * g);
  let x0 = casilla(c.x); let x1 = casilla(c.x + 1.0);
  let y0 = casilla(c.y); let y1 = casilla(c.y + 1.0);
  let z0 = casilla(c.z); let z1 = casilla(c.z + 1.0);
  if (a32) {
    let ss = pcg32(s); let hz0 = pcg32(z0 ^ ss); let hz1 = pcg32(z1 ^ ss);
    let hy00 = pcg32(y0 ^ hz0); let hy10 = pcg32(y1 ^ hz0); let hy01 = pcg32(y0 ^ hz1); let hy11 = pcg32(y1 ^ hz1);
    let v000 = fraccion32(pcg32(x0 ^ hy00)); let v100 = fraccion32(pcg32(x1 ^ hy00));
    let v010 = fraccion32(pcg32(x0 ^ hy10)); let v110 = fraccion32(pcg32(x1 ^ hy10));
    let v001 = fraccion32(pcg32(x0 ^ hy01)); let v101 = fraccion32(pcg32(x1 ^ hy01));
    let v011 = fraccion32(pcg32(x0 ^ hy11)); let v111 = fraccion32(pcg32(x1 ^ hy11));
    return mezcla8(v000, v100, v010, v110, v001, v101, v011, v111, f);
  }
  let sal = sal_nat(s);
  let y0l = y0 << 21u; let y1l = y1 << 21u;
  let y0h = y0 >> 11u; let y1h = y1 >> 11u;
  let z0h = z0 << 10u; let z1h = z1 << 10u;
  let a00 = (x0 | y0l) ^ sal.x; let a10 = (x1 | y0l) ^ sal.x;
  let a01 = (x0 | y1l) ^ sal.x; let a11 = (x1 | y1l) ^ sal.x;
  let b00 = (y0h | z0h) ^ sal.y; let b10 = (y1h | z0h) ^ sal.y;
  let b01 = (y0h | z1h) ^ sal.y; let b11 = (y1h | z1h) ^ sal.y;
  let v000 = fraccion(revolver_nat(vec2u(a00, b00))); let v100 = fraccion(revolver_nat(vec2u(a10, b00)));
  let v010 = fraccion(revolver_nat(vec2u(a01, b10))); let v110 = fraccion(revolver_nat(vec2u(a11, b10)));
  let v001 = fraccion(revolver_nat(vec2u(a00, b01))); let v101 = fraccion(revolver_nat(vec2u(a10, b01)));
  let v011 = fraccion(revolver_nat(vec2u(a01, b11))); let v111 = fraccion(revolver_nat(vec2u(a11, b11)));
  return mezcla8(v000, v100, v010, v110, v001, v101, v011, v111, f);
}
fn avanza_nube(q: vec3f) -> vec3f {
  return vec3f(q.x * 1.62 + q.y * 1.18 + 7.3, q.y * 1.62 - q.x * 1.18 + 3.1, q.z * 2.03 + 1.7);
}
fn nubes_n(p: vec3f, capas: u32, s: u32, a32: bool) -> f32 {
  var suma = 0.0; var peso = 0.5; var q = p;
  for (var i = 0u; i < capas; i++) {
    suma += ruido_n(q, s + i, a32) * peso;
    peso *= 0.5;
    q = avanza_nube(q);
  }
  return suma;
}
fn ruido3_n(p0: vec3f, p1: vec3f, p2: vec3f, s: u32, a32: bool) -> vec3f {
  let c0 = floor(clamp(p0, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g0 = clamp(p0 - c0, vec3f(0.0), vec3f(1.0));
  let f0 = g0 * g0 * (3.0 - 2.0 * g0);
  let x0 = casilla(c0.x); let x1 = casilla(c0.x + 1.0);
  let y0 = casilla(c0.y); let y1 = casilla(c0.y + 1.0);
  let z0 = casilla(c0.z); let z1 = casilla(c0.z + 1.0);
  var v000 = 0.0; var v100 = 0.0; var v010 = 0.0; var v110 = 0.0;
  var v001 = 0.0; var v101 = 0.0; var v011 = 0.0; var v111 = 0.0;
  if (a32) {
    let ss = pcg32(s); let hz0 = pcg32(z0 ^ ss); let hz1 = pcg32(z1 ^ ss);
    let hy00 = pcg32(y0 ^ hz0); let hy10 = pcg32(y1 ^ hz0); let hy01 = pcg32(y0 ^ hz1); let hy11 = pcg32(y1 ^ hz1);
    v000 = fraccion32(pcg32(x0 ^ hy00)); v100 = fraccion32(pcg32(x1 ^ hy00));
    v010 = fraccion32(pcg32(x0 ^ hy10)); v110 = fraccion32(pcg32(x1 ^ hy10));
    v001 = fraccion32(pcg32(x0 ^ hy01)); v101 = fraccion32(pcg32(x1 ^ hy01));
    v011 = fraccion32(pcg32(x0 ^ hy11)); v111 = fraccion32(pcg32(x1 ^ hy11));
  } else {
    let sal = sal_nat(s);
    let y0l = y0 << 21u; let y1l = y1 << 21u;
    let y0h = y0 >> 11u; let y1h = y1 >> 11u;
    let z0h = z0 << 10u; let z1h = z1 << 10u;
    let a00 = (x0 | y0l) ^ sal.x; let a10 = (x1 | y0l) ^ sal.x;
    let a01 = (x0 | y1l) ^ sal.x; let a11 = (x1 | y1l) ^ sal.x;
    let b00 = (y0h | z0h) ^ sal.y; let b10 = (y1h | z0h) ^ sal.y;
    let b01 = (y0h | z1h) ^ sal.y; let b11 = (y1h | z1h) ^ sal.y;
    v000 = fraccion(revolver_nat(vec2u(a00, b00))); v100 = fraccion(revolver_nat(vec2u(a10, b00)));
    v010 = fraccion(revolver_nat(vec2u(a01, b10))); v110 = fraccion(revolver_nat(vec2u(a11, b10)));
    v001 = fraccion(revolver_nat(vec2u(a00, b01))); v101 = fraccion(revolver_nat(vec2u(a10, b01)));
    v011 = fraccion(revolver_nat(vec2u(a01, b11))); v111 = fraccion(revolver_nat(vec2u(a11, b11)));
  }
  let r0 = mezcla8(v000, v100, v010, v110, v001, v101, v011, v111, f0);
  let c1 = floor(clamp(p1, vec3f(-ORIGEN), vec3f(ORIGEN)));
  var r1 = 0.0;
  if (c1.x == c0.x && c1.y == c0.y && c1.z == c0.z) {
    let g1 = clamp(p1 - c1, vec3f(0.0), vec3f(1.0));
    r1 = mezcla8(v000, v100, v010, v110, v001, v101, v011, v111, g1 * g1 * (3.0 - 2.0 * g1));
  } else { r1 = ruido_n(p1, s, a32); }
  let c2 = floor(clamp(p2, vec3f(-ORIGEN), vec3f(ORIGEN)));
  var r2 = 0.0;
  if (c2.x == c0.x && c2.y == c0.y && c2.z == c0.z) {
    let g2 = clamp(p2 - c2, vec3f(0.0), vec3f(1.0));
    r2 = mezcla8(v000, v100, v010, v110, v001, v101, v011, v111, g2 * g2 * (3.0 - 2.0 * g2));
  } else { r2 = ruido_n(p2, s, a32); }
  return vec3f(r0, r1, r2);
}
fn nubes3_n(p0: vec3f, p1: vec3f, p2: vec3f, capas: u32, s: u32, a32: bool) -> vec3f {
  var suma = vec3f(0.0); var peso = 0.5; var q0 = p0; var q1 = p1; var q2 = p2;
  for (var i = 0u; i < capas; i++) {
    suma += ruido3_n(q0, q1, q2, s + i, a32) * peso;
    peso *= 0.5;
    q0 = avanza_nube(q0); q1 = avanza_nube(q1); q2 = avanza_nube(q2);
  }
  return suma;
}
fn rayones_n(ab: vec2f, gira: f32, e: f32, s: u32, a32: bool) -> f32 {
  let co = cos(gira); let se = sin(gira);
  let y = (ab.y * co - ab.x * se) / (e * 0.03); let franja = entera(y);
  let x = (ab.x * co + ab.y * se) / (e * 0.55) + dado_n(franja, 1.0, 1.0, s, a32) * 7.0;
  let r = dado_n(franja, entera(x), 2.0, s, a32);
  if (r < 0.86) { return 0.0; }
  let largo = 0.15 + 0.35 * dado_n(franja, entera(x), 3.0, s, a32);
  let punta = 1.0 - escalar(largo * 0.6, largo, abs(x - floor(x) - 0.5));
  return (1.0 - escalar(0.03, 0.11, abs(y - floor(y) - 0.5))) * punta * (r - 0.86) * 7.0;
}
@si
// Al saturar entera(), el punto puede estar dentro de la celda vecina.
// En tal caso la distancia con signo no sirve de cota. Dejamos margen
// respecto a 1.4² para el redondeo de las distancias en f32.
fn fuera_del_crater(falta: vec3f, f2: f32, r: f32) -> bool {
  return falta.x >= 0.0 && falta.y >= 0.0 && falta.z >= 0.0 && f2 > 2.0 * r * r;
}
fn crateres_n(p: vec3f, s: u32, a32: bool) -> f32 {
  let celda_p = vec3f(entera(p.x), entera(p.y), entera(p.z));
  let antes = p - celda_p; let despues = celda_p + 1.0 - p;
  var suma = 0.0;
  for (var i = 0u; i < 27u; i++) {
    let ix = i % 3u; let iy = (i / 3u) % 3u; let iz = i / 9u;
    let falta = vec3f(select(select(despues.x, 0.0, ix == 1u), antes.x, ix == 0u), select(select(despues.y, 0.0, iy == 1u), antes.y, iy == 0u), select(select(despues.z, 0.0, iz == 1u), antes.z, iz == 0u));
    let f2 = dot(falta, falta);
    if (f2 > 0.4) { continue; }
    let c = celda_p + vec3f(f32(ix), f32(iy), f32(iz)) - 1.0;
    let r = 0.15 + 0.3 * dado_n(c.x, c.y, c.z, s + 3u, a32);
    if (fuera_del_crater(falta, f2, r)) { continue; }
    let medio = c + vec3f(dado_n(c.x, c.y, c.z, s, a32), dado_n(c.x, c.y, c.z, s + 1u, a32), dado_n(c.x, c.y, c.z, s + 2u, a32));
    let d = length(p - medio) / r;
    if (d < 1.0) { suma += r * (d * d * 1.2 - 1.0); } else if (d < 1.4) { suma += r * 0.2 * (1.0 - (d - 1.0) / 0.4); }
  }
  return suma;
}
@fin
fn salta_aporta(desgaste: f32, canto: f32) -> bool {
  return desgaste > 0.0 && !(canto > -0.7 && canto < 0.12);
}

fn en_atajos(m: Hecha, base: Toca, q: vec3f, mira: vec3f, sube: f32, canto: f32, solo: bool) -> Toca {
  var t = base;
  let s = m.semilla; let e = m.escala; let a32 = (m.n1 & 4u) != 0u;
  let u = dot(q, m.u); let v = dot(q, m.v); let w = dot(q, m.w);
  switch (m.clase) {
    case 1u: {
      let r = dado_n(entera(v / e), 5.0, 1.0, s, a32);
      let tuerce = nubes_n(vec3f(u * 0.011 + r * 61.0, v * 0.045, w * 0.045), 3u, s + 1u, a32);
      let veta = suave01(0.5 + 0.5 * sin(v * 0.42 + w * 0.6 + tuerce * 17.0 + r * 40.0));
      let fibra = ruido_n(vec3f(u * 0.09 + r * 31.0, v * 2.6, w * 2.6), s + 5u, a32);
      let poro = escalar(0.5, 0.85, ruido_n(vec3f(u * 0.14, v * 3.7 + r * 11.0, w * 3.7), s + 6u, a32));
      let junta = 1.0 - escalar(0.25, 1.1, orilla(v, e));
      var raya = 0.0;
      if (m.desgaste > 0.0) {
        let r1 = escalar(0.955, 0.985, 1.0 - abs(ruido_n(vec3f(u * 0.03 + v * 0.05, v * 0.33 - u * 0.06, 2.0), s + 17u, a32)));
        if (r1 > 0.0) { raya = r1 * escalar(0.1, 0.5, ruido_n(vec3f(u * 0.03, v * 0.03, 9.0), s + 18u, a32)) * m.desgaste; }
      }
      t.alto = 0.035 * fibra + 0.05 * veta - 0.07 * poro - 0.7 * junta - 0.12 * raya;
      if (!solo) {
        var gasto = 0.0; var mancha = 0.0;
        if (m.desgaste > 0.0) {
          gasto = escalar(0.02, 0.34, nubes_n(vec3f(u * 0.017, v * 0.02, w * 0.02), 4u, s + 9u, a32)) * m.desgaste;
          mancha = escalar(0.12, 0.4, nubes_n(vec3f(u * 0.023, v * 0.03, 4.0), 3u, s + 14u, a32)) * m.desgaste;
        }
        t.color *= (0.62 + 0.5 * veta) * (0.94 + 0.14 * fibra) * (0.8 + 0.4 * r) * (1.0 - 0.45 * poro);
        t.color = mix(t.color, m.otro, 0.4 * gasto + 0.35 * raya) * ((1.0 - 0.4 * mancha) * (1.0 - 0.85 * junta));
        t.aspereza = clamp(t.aspereza + 0.16 * gasto - 0.12 * mancha + 0.1 * poro + 0.05 * fibra, 0.1, 1.0);
      }
    }
    case 2u: {
      var salta = 0.0;
      if (salta_aporta(m.desgaste, canto)) { salta = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes_n(q * (30.0 / e), 3u, s + 11u, a32))) * m.desgaste; }
      t.alto = 0.006 * ruido_n(q * 2.2, s + 7u, a32) - 0.02 * salta;
      if (!solo) {
        let tono = nubes_n(q * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_n(q * (17.0 / e), 3u, s + 4u, a32);
        t.color = mix(t.color * (1.0 + 0.1 * tono), m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.15 * salta, 0.08, 1.0);
      }
    }
    case 3u: {
      let raya = ruido_n(vec3f(u * 0.05, v * 5.5, w * 5.5), s, a32) * 0.6 + ruido_n(vec3f(u * 0.11, v * 13.0, w * 13.0), s + 1u, a32) * 0.4;
      var rayon = 0.0;
      if (m.desgaste > 0.0) {
        let ab = plano_de(m, q, mira);
        rayon = max(rayones_n(ab, 0.31, e, s + 6u, a32), max(rayones_n(ab, 1.27, e, s + 7u, a32), rayones_n(ab, -0.86, e, s + 8u, a32))) * m.desgaste;
      }
      t.alto = 0.004 * raya - 0.012 * rayon;
      if (!solo) {
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.45, nubes_n(q * (4.0 / e), 4u, s + 3u, a32)) * m.desgaste; }
        let filo = clamp(canto, 0.0, 1.0) * m.desgaste; let rincon = clamp(-canto, 0.0, 1.0) * m.desgaste;
        t.color = mix(mix(t.color * (0.985 + 0.03 * raya), m.otro, 0.08 * huella + 0.6 * rincon), vec3f(0.95), 0.22 * filo + 0.12 * rayon);
        t.aspereza = clamp(t.aspereza + 0.05 * raya + 0.16 * huella + 0.12 * rayon - 0.1 * filo, 0.06, 1.0);
      }
    }
    case 4u, 5u: {
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
      let pn = vec3f(a, b, 0.0);
      let grano = nubes_n(pn * 0.35, 4u, s, a32);
      if (m.clase == 5u) {
        let alto = e * 0.32;
        let fila = entera(b / alto);
        let x = a + select(e * 0.5, 0.0, floor(fila * 0.5) * 2.0 == fila) + ruido_n(vec3f(a * 0.05, b * 0.05, 3.0), s + 8u, a32) * e * 0.012;
        let y = b + ruido_n(vec3f(a * 0.05, b * 0.05, 7.0), s + 9u, a32) * e * 0.012;
        let cual = entera(x / e);
        let r = dado_n(cual, fila, 2.0, s + 2u, a32);
        let dx = orilla(x, e); let dy = orilla(y, alto); let vuelta = e * 0.06;
        var cerca = min(dx, dy);
        if (dx < vuelta && dy < vuelta) { cerca = vuelta - sqrt((vuelta - dx) * (vuelta - dx) + (vuelta - dy) * (vuelta - dy)); }
        let mordida = escalar(0.1, 0.55, ruido_n(pn * (7.0 / e), s + 10u, a32)) * (0.3 + m.desgaste) * e * 0.045;
        let borde = cerca - mordida + grano * e * 0.014;
        let junta = 1.0 - escalar(e * 0.016, e * 0.034, borde);
        let lomo = escalar(e * 0.03, e * 0.085, borde);
        let p1 = escalar(0.4, 0.75, ruido_n(pn * 0.8, s + 11u, a32));
        var poro = 0.0;
        if (p1 > 0.0) { poro = p1 * escalar(-0.2, 0.3, ruido_n(pn * 0.12, s + 16u, a32)); }
        let ladeo = (dado_n(cual, fila, 5.0, s + 2u, a32) - 0.5) * (x / e - cual - 0.5) + (dado_n(cual, fila, 6.0, s + 2u, a32) - 0.5) * (y / alto - floor(y / alto) - 0.5);
        let cuerpo = 0.02 * grano + 0.045 * (r - 0.5) + 0.035 * ladeo - 0.022 * (1.0 - lomo) - 0.016 * poro;
        t.alto = e * mix(cuerpo, 0.012 * grano - 0.085, junta);
        if (!solo) {
          let r2 = dado_n(cual, fila, 4.0, s + 2u, a32);
          let barro = t.color * vec3f(1.0 + 0.16 * (r2 - 0.5), 1.0, 1.0 - 0.3 * (r2 - 0.5)) * ((0.64 + 0.55 * r) * (1.0 + 0.4 * grano) * (1.0 - 0.45 * escalar(0.8, 0.9, r2)) * (1.0 - 0.35 * poro) * (1.0 + 0.15 * (1.0 - lomo)));
          var sal = 0.0;
          if (m.desgaste > 0.0) { sal = escalar(0.12, 0.5, nubes_n(pn * (2.2 / e), 3u, s + 15u, a32)) * m.desgaste * 0.3; }
          t.color = mix(mix(barro, m.otro, sal), m.otro * (0.9 + 0.35 * grano), junta);
        }
      } else {
        let onda = nubes_n(pn * (1.6 / e), 4u, s + 5u, a32);
        var falta = 0.0;
        if (m.desgaste > 0.0) { falta = escalar(0.16, 0.2, nubes_n(pn * (2.7 / e), 5u, s + 12u, a32) - 0.24 * (1.0 - m.desgaste)) * escalar(0.0, 0.05, m.desgaste); }
        if (!solo) { t.color = mix(t.color * (1.0 + 0.1 * grano + 0.16 * onda), m.otro, falta); }
        t.alto = 0.45 * grano + 0.8 * onda - 0.9 * falta;
      }
      if (!solo && m.desgaste > 0.0) { t.color *= 1.0 - 0.35 * escalar(0.0, 0.45, nubes_n(vec3f(a * 5.0 / e, b * 0.7 / e, 1.0), 4u, s + 13u, a32)) * m.desgaste; }
      t.aspereza = clamp(t.aspereza + 0.08 * grano, 0.3, 1.0);
    }
    case 9u: {
      let doblez = nubes_n(q * (5.0 / e), 4u, s, a32);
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
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y; let hilo = e * 0.02;
      let cruce = sin(a * 6.283185307 / hilo) * sin(b * 6.283185307 / hilo);
      let grueso = ruido_n(vec3f(a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, a32) + ruido_n(vec3f(a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1u, a32);
      t.alto = hilo * (0.16 * cruce + 0.1 * grueso);
      if (!solo) {
        let usado = nubes_n(q * (5.0 / e), 4u, s + 2u, a32);
        let gasto = escalar(0.15, 0.8, canto * 1.2 + usado * 0.9) * m.desgaste;
        t.color = mix(t.color * ((0.86 + 0.14 * cruce) * (1.0 + 0.1 * grueso) * (1.0 + 0.3 * usado)), m.otro, 0.7 * gasto);
        t.aspereza = clamp(t.aspereza + 0.12 * usado + 0.1 * gasto, 0.3, 1.0);
      }
    }
    case 11u: {
      let hoja = e * 0.012;
      let corre_hoja = ruido_n(vec3f(v * 1.5 / e, w * 1.5 / e, 3.0), s, a32) * hoja * 1.5;
      let r = dado_n(entera((u + corre_hoja) / hoja), 1.0, 1.0, s + 1u, a32);
      let grupo = ruido_n(vec3f((u + corre_hoja) * 0.18 / hoja, v * 0.6 / e, w * 0.6 / e), s + 2u, a32);
      t.alto = hoja * (0.5 * r + 0.8 * grupo);
      if (!solo) {
        var viejo = 0.0;
        if (m.desgaste > 0.0) { viejo = escalar(-0.1, 0.5, nubes_n(q * (3.0 / e), 4u, s + 3u, a32)) * m.desgaste * 0.6; }
        t.color = mix(t.color * ((0.74 + 0.3 * r) * (1.0 + 0.12 * grupo)), m.otro, viejo);
      }
    }
    case 12u: {
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
      let onda = sin(a * 6.283185307 / (e * 0.075));
      let fibra = ruido_n(vec3f(a * 9.0 / e, b * 60.0 / e, 1.0), s, a32) + 0.6 * ruido_n(vec3f(a * 70.0 / e, b * 14.0 / e, 2.0), s + 1u, a32);
      let golpe = nubes_n(q * (2.6 / e), 4u, s + 2u, a32);
      t.alto = e * (0.0003 * onda + 0.0004 * fibra + 0.009 * golpe);
      if (!solo) {
        let usado = escalar(0.1, 0.8, canto * 1.3 + golpe * 0.8) * m.desgaste;
        var mancha = 0.0;
        if (m.desgaste > 0.0) { mancha = escalar(0.1, 0.45, nubes_n(q * (1.3 / e), 3u, s + 3u, a32)) * m.desgaste; }
        t.color = mix(t.color * ((1.0 + 0.01 * onda) * (1.0 + 0.07 * fibra) * (1.0 + 0.16 * golpe) * (1.0 - 0.22 * mancha)), m.otro, 0.65 * usado);
        t.aspereza = clamp(t.aspereza + 0.06 * fibra, 0.5, 1.0);
      }
    }
    case 13u: {
      let onda = nubes_n(q * (2.2 / e), 3u, s, a32);
      let g = q * (9.0 / e) + vec3f(0.3 * onda);
      let c = vec3f(entera(g.x), entera(g.y), entera(g.z));
      let r = 0.26 * dado_n(c.x, c.y, c.z, s + 8u, a32) - 0.06;
      var peca = 0.0;
      if (r > 0.02) {
        let en = vec3f(0.3 + 0.4 * dado_n(c.x, c.y, c.z, s + 5u, a32), 0.3 + 0.4 * dado_n(c.x, c.y, c.z, s + 6u, a32), 0.3 + 0.4 * dado_n(c.x, c.y, c.z, s + 7u, a32));
        peca = 1.0 - escalar(r * 0.6, r, length(g - c - en));
      }
      t.alto = e * (0.006 * onda - 0.0015 * peca);
      if (!solo) {
        let barro = escalar(0.2, 0.9, canto + 0.5 * onda) * m.desgaste;
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.4, nubes_n(q * (3.0 / e), 4u, s + 2u, a32)) * m.desgaste; }
        t.color = mix(t.color * (1.0 + 0.12 * onda), m.otro, max(0.55 * peca * m.desgaste, 0.8 * barro));
        t.aspereza = clamp(t.aspereza + 0.12 * huella + 0.3 * barro, 0.04, 1.0);
      }
    }
    @si
    case 7u: {
      let d = q / e;
      let hoyo = crateres_n(d * 1.3, s, a32) + 0.45 * crateres_n(d * 3.7, s + 10u, a32) + 0.2 * crateres_n(d * 9.1, s + 20u, a32);
      let fino = nubes_n(d * 6.0, 5u, s + 40u, a32);
      t.alto = e * (0.16 * hoyo + 0.03 * fino);
      t.aspereza = 1.0;
      if (!solo) {
        let mar = escalar(-0.05, 0.2, nubes_n(d * 0.8, 4u, s + 30u, a32));
        t.color = mix(t.color, m.otro, 0.7 * mar) * clamp(1.0 + 0.5 * fino + 0.5 * hoyo, 0.2, 1.6);
      }
    }
    case 8u: {
      let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
      var pa = e; var pb = e * 0.62;
      var ca = entera(a / pa); var cb = entera(b / pb);
      let corte = dado_n(ca, cb, 3.0, s + 20u, a32);
      if (corte > 0.45) { pa *= 0.5; ca = entera(a / pa) + 5000.0; }
      if (corte > 0.72) { pb *= 0.5; cb = entera(b / pb) + 5000.0; }
      let r = dado_n(ca, cb, 1.0, s + 21u, a32);
      let grueso = e * 0.012;
      let oa = orilla(a, pa); let ob = orilla(b, pb);
      let junta = 1.0 - escalar(grueso * 0.4, grueso, min(oa, ob));
      let remache = 1.0 - escalar(grueso * 0.7, grueso * 1.1, length(vec2f(oa - grueso * 4.0, ob - grueso * 4.0)));
      var salta = 0.0;
      if (salta_aporta(m.desgaste, canto)) { salta = escalar(0.3, 0.75, canto * (1.0 + 1.6 * nubes_n(q * (30.0 / e), 3u, s + 11u, a32))) * m.desgaste; }
      t.alto = 0.006 * ruido_n(q * 2.2, s + 7u, a32) + grueso * (0.5 * remache - 1.3 * junta + 0.25 * r) - 0.02 * salta;
      if (!solo) {
        let tono = nubes_n(q * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_n(q * (17.0 / e), 3u, s + 4u, a32);
        var mugre = 0.0;
        if (m.desgaste > 0.0) { mugre = escalar(0.0, 0.42, nubes_n(vec3f(u * 1.3 / e, v * 9.0 / e, w * 9.0 / e), 4u, s + 23u, a32)) * m.desgaste; }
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
    let cae = clamp(sube * sube * m.polvo * (0.55 + 0.45 * escalar(-0.25, 0.3, nubes_n(q * 0.09, 4u, s + 200u, a32)) + 0.5 * clamp(-canto, 0.0, 1.0)), 0.0, 0.9);
    t.color = mix(t.color, vec3f(0.36, 0.33, 0.29), cae);
    t.aspereza = mix(t.aspereza, 0.95, cae);
    t.metal *= 1.0 - cae;
  }
  t.alto *= m.relieve;
  return t;
}

// Evalúa `q0` (completo si `!solo`) y las alturas en `q1` y `q2` reusando las esquinas de la rejilla.
fn en3_atajos(m: Hecha, base: Toca, q0: vec3f, q1: vec3f, q2: vec3f, mira: vec3f, sube: f32, canto: f32, solo: bool) -> Toca3 {
  var t = base; var hu = 0.0; var hv = 0.0;
  let s = m.semilla; let e = m.escala; let a32 = (m.n1 & 4u) != 0u;
  let u0 = dot(q0, m.u); let v0 = dot(q0, m.v); let w0 = dot(q0, m.w);
  let u1 = dot(q1, m.u); let v1 = dot(q1, m.v); let w1 = dot(q1, m.w);
  let u2 = dot(q2, m.u); let v2 = dot(q2, m.v); let w2 = dot(q2, m.w);
  switch (m.clase) {
    case 1u: {
      let t0 = entera(v0 / e); let t1 = entera(v1 / e); let t2 = entera(v2 / e);
      let r0 = dado_n(t0, 5.0, 1.0, s, a32);
      var r1 = r0; if (t1 != t0) { r1 = dado_n(t1, 5.0, 1.0, s, a32); }
      var r2 = r0; if (t2 != t0) { r2 = dado_n(t2, 5.0, 1.0, s, a32); }
      let tuerce = nubes3_n(vec3f(u0 * 0.011 + r0 * 61.0, v0 * 0.045, w0 * 0.045), vec3f(u1 * 0.011 + r1 * 61.0, v1 * 0.045, w1 * 0.045), vec3f(u2 * 0.011 + r2 * 61.0, v2 * 0.045, w2 * 0.045), 3u, s + 1u, a32);
      let veta0 = suave01(0.5 + 0.5 * sin(v0 * 0.42 + w0 * 0.6 + tuerce.x * 17.0 + r0 * 40.0));
      let veta1 = suave01(0.5 + 0.5 * sin(v1 * 0.42 + w1 * 0.6 + tuerce.y * 17.0 + r1 * 40.0));
      let veta2 = suave01(0.5 + 0.5 * sin(v2 * 0.42 + w2 * 0.6 + tuerce.z * 17.0 + r2 * 40.0));
      let fibra = ruido3_n(vec3f(u0 * 0.09 + r0 * 31.0, v0 * 2.6, w0 * 2.6), vec3f(u1 * 0.09 + r1 * 31.0, v1 * 2.6, w1 * 2.6), vec3f(u2 * 0.09 + r2 * 31.0, v2 * 2.6, w2 * 2.6), s + 5u, a32);
      let pr = ruido3_n(vec3f(u0 * 0.14, v0 * 3.7 + r0 * 11.0, w0 * 3.7), vec3f(u1 * 0.14, v1 * 3.7 + r1 * 11.0, w1 * 3.7), vec3f(u2 * 0.14, v2 * 3.7 + r2 * 11.0, w2 * 3.7), s + 6u, a32);
      let poro0 = escalar(0.5, 0.85, pr.x); let poro1 = escalar(0.5, 0.85, pr.y); let poro2 = escalar(0.5, 0.85, pr.z);
      let junta0 = 1.0 - escalar(0.25, 1.1, orilla(v0, e));
      let junta1 = 1.0 - escalar(0.25, 1.1, orilla(v1, e));
      let junta2 = 1.0 - escalar(0.25, 1.1, orilla(v2, e));
      var raya0 = 0.0; var raya1 = 0.0; var raya2 = 0.0;
      if (m.desgaste > 0.0) {
        let rr = ruido3_n(vec3f(u0 * 0.03 + v0 * 0.05, v0 * 0.33 - u0 * 0.06, 2.0), vec3f(u1 * 0.03 + v1 * 0.05, v1 * 0.33 - u1 * 0.06, 2.0), vec3f(u2 * 0.03 + v2 * 0.05, v2 * 0.33 - u2 * 0.06, 2.0), s + 17u, a32);
        let e0 = escalar(0.955, 0.985, 1.0 - abs(rr.x));
        let e1 = escalar(0.955, 0.985, 1.0 - abs(rr.y));
        let e2 = escalar(0.955, 0.985, 1.0 - abs(rr.z));
        if (e0 > 0.0 || e1 > 0.0 || e2 > 0.0) {
          let rm = ruido3_n(vec3f(u0 * 0.03, v0 * 0.03, 9.0), vec3f(u1 * 0.03, v1 * 0.03, 9.0), vec3f(u2 * 0.03, v2 * 0.03, 9.0), s + 18u, a32);
          raya0 = e0 * escalar(0.1, 0.5, rm.x) * m.desgaste;
          raya1 = e1 * escalar(0.1, 0.5, rm.y) * m.desgaste;
          raya2 = e2 * escalar(0.1, 0.5, rm.z) * m.desgaste;
        }
      }
      t.alto = 0.035 * fibra.x + 0.05 * veta0 - 0.07 * poro0 - 0.7 * junta0 - 0.12 * raya0;
      hu = 0.035 * fibra.y + 0.05 * veta1 - 0.07 * poro1 - 0.7 * junta1 - 0.12 * raya1;
      hv = 0.035 * fibra.z + 0.05 * veta2 - 0.07 * poro2 - 0.7 * junta2 - 0.12 * raya2;
      if (!solo) {
        var gasto = 0.0; var mancha = 0.0;
        if (m.desgaste > 0.0) {
          gasto = escalar(0.02, 0.34, nubes_n(vec3f(u0 * 0.017, v0 * 0.02, w0 * 0.02), 4u, s + 9u, a32)) * m.desgaste;
          mancha = escalar(0.12, 0.4, nubes_n(vec3f(u0 * 0.023, v0 * 0.03, 4.0), 3u, s + 14u, a32)) * m.desgaste;
        }
        t.color *= (0.62 + 0.5 * veta0) * (0.94 + 0.14 * fibra.x) * (0.8 + 0.4 * r0) * (1.0 - 0.45 * poro0);
        t.color = mix(t.color, m.otro, 0.4 * gasto + 0.35 * raya0) * ((1.0 - 0.4 * mancha) * (1.0 - 0.85 * junta0));
        t.aspereza = clamp(t.aspereza + 0.16 * gasto - 0.12 * mancha + 0.1 * poro0 + 0.05 * fibra.x, 0.1, 1.0);
      }
    }
    case 2u: {
      var salta = vec3f(0.0);
      if (salta_aporta(m.desgaste, canto)) {
        let sn = nubes3_n(q0 * (30.0 / e), q1 * (30.0 / e), q2 * (30.0 / e), 3u, s + 11u, a32);
        salta = vec3f(escalar(0.3, 0.75, canto * (1.0 + 1.6 * sn.x)), escalar(0.3, 0.75, canto * (1.0 + 1.6 * sn.y)), escalar(0.3, 0.75, canto * (1.0 + 1.6 * sn.z))) * m.desgaste;
      }
      let rn = ruido3_n(q0 * 2.2, q1 * 2.2, q2 * 2.2, s + 7u, a32);
      t.alto = 0.006 * rn.x - 0.02 * salta.x;
      hu = 0.006 * rn.y - 0.02 * salta.y;
      hv = 0.006 * rn.z - 0.02 * salta.z;
      if (!solo) {
        let tono = nubes_n(q0 * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_n(q0 * (17.0 / e), 3u, s + 4u, a32);
        t.color = mix(t.color * (1.0 + 0.1 * tono), m.otro, salta.x) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.15 * salta.x, 0.08, 1.0);
      }
    }
    case 3u: {
      let raya = ruido3_n(vec3f(u0 * 0.05, v0 * 5.5, w0 * 5.5), vec3f(u1 * 0.05, v1 * 5.5, w1 * 5.5), vec3f(u2 * 0.05, v2 * 5.5, w2 * 5.5), s, a32) * 0.6
               + ruido3_n(vec3f(u0 * 0.11, v0 * 13.0, w0 * 13.0), vec3f(u1 * 0.11, v1 * 13.0, w1 * 13.0), vec3f(u2 * 0.11, v2 * 13.0, w2 * 13.0), s + 1u, a32) * 0.4;
      var rayon = vec3f(0.0);
      if (m.desgaste > 0.0) {
        let ab0 = plano_de(m, q0, mira); let ab1 = plano_de(m, q1, mira); let ab2 = plano_de(m, q2, mira);
        let ry0 = max(rayones_n(ab0, 0.31, e, s + 6u, a32), max(rayones_n(ab0, 1.27, e, s + 7u, a32), rayones_n(ab0, -0.86, e, s + 8u, a32)));
        let ry1 = max(rayones_n(ab1, 0.31, e, s + 6u, a32), max(rayones_n(ab1, 1.27, e, s + 7u, a32), rayones_n(ab1, -0.86, e, s + 8u, a32)));
        let ry2 = max(rayones_n(ab2, 0.31, e, s + 6u, a32), max(rayones_n(ab2, 1.27, e, s + 7u, a32), rayones_n(ab2, -0.86, e, s + 8u, a32)));
        rayon = vec3f(ry0, ry1, ry2) * m.desgaste;
      }
      t.alto = 0.004 * raya.x - 0.012 * rayon.x;
      hu = 0.004 * raya.y - 0.012 * rayon.y;
      hv = 0.004 * raya.z - 0.012 * rayon.z;
      if (!solo) {
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.45, nubes_n(q0 * (4.0 / e), 4u, s + 3u, a32)) * m.desgaste; }
        let filo = clamp(canto, 0.0, 1.0) * m.desgaste; let rincon = clamp(-canto, 0.0, 1.0) * m.desgaste;
        t.color = mix(mix(t.color * (0.985 + 0.03 * raya.x), m.otro, 0.08 * huella + 0.6 * rincon), vec3f(0.95), 0.22 * filo + 0.12 * rayon.x);
        t.aspereza = clamp(t.aspereza + 0.05 * raya.x + 0.16 * huella + 0.12 * rayon.x - 0.1 * filo, 0.06, 1.0);
      }
    }
    case 4u, 5u: {
      let ab0 = plano_de(m, q0, mira); let ab1 = plano_de(m, q1, mira); let ab2 = plano_de(m, q2, mira);
      let pn0 = vec3f(ab0.x, ab0.y, 0.0); let pn1 = vec3f(ab1.x, ab1.y, 0.0); let pn2 = vec3f(ab2.x, ab2.y, 0.0);
      let grano = nubes3_n(pn0 * 0.35, pn1 * 0.35, pn2 * 0.35, 4u, s, a32);
      if (m.clase == 5u) {
        let alto = e * 0.32;
        let fila0 = entera(ab0.y / alto); let fila1 = entera(ab1.y / alto); let fila2 = entera(ab2.y / alto);
        let rx = ruido3_n(vec3f(ab0.x * 0.05, ab0.y * 0.05, 3.0), vec3f(ab1.x * 0.05, ab1.y * 0.05, 3.0), vec3f(ab2.x * 0.05, ab2.y * 0.05, 3.0), s + 8u, a32);
        let ry = ruido3_n(vec3f(ab0.x * 0.05, ab0.y * 0.05, 7.0), vec3f(ab1.x * 0.05, ab1.y * 0.05, 7.0), vec3f(ab2.x * 0.05, ab2.y * 0.05, 7.0), s + 9u, a32);
        let x0 = ab0.x + select(e * 0.5, 0.0, floor(fila0 * 0.5) * 2.0 == fila0) + rx.x * e * 0.012;
        let y0 = ab0.y + ry.x * e * 0.012;
        let x1 = ab1.x + select(e * 0.5, 0.0, floor(fila1 * 0.5) * 2.0 == fila1) + rx.y * e * 0.012;
        let y1 = ab1.y + ry.y * e * 0.012;
        let x2 = ab2.x + select(e * 0.5, 0.0, floor(fila2 * 0.5) * 2.0 == fila2) + rx.z * e * 0.012;
        let y2 = ab2.y + ry.z * e * 0.012;
        let cual0 = entera(x0 / e); let cual1 = entera(x1 / e); let cual2 = entera(x2 / e);
        let m1 = cual1 == cual0 && fila1 == fila0; let m2 = cual2 == cual0 && fila2 == fila0;
        let r0 = dado_n(cual0, fila0, 2.0, s + 2u, a32);
        let lx0 = dado_n(cual0, fila0, 5.0, s + 2u, a32) - 0.5; let ly0 = dado_n(cual0, fila0, 6.0, s + 2u, a32) - 0.5;
        var r1 = r0; var lx1 = lx0; var ly1 = ly0;
        if (!m1) { r1 = dado_n(cual1, fila1, 2.0, s + 2u, a32); lx1 = dado_n(cual1, fila1, 5.0, s + 2u, a32) - 0.5; ly1 = dado_n(cual1, fila1, 6.0, s + 2u, a32) - 0.5; }
        var r2 = r0; var lx2 = lx0; var ly2 = ly0;
        if (!m2) { r2 = dado_n(cual2, fila2, 2.0, s + 2u, a32); lx2 = dado_n(cual2, fila2, 5.0, s + 2u, a32) - 0.5; ly2 = dado_n(cual2, fila2, 6.0, s + 2u, a32) - 0.5; }
        let vuelta = e * 0.06;
        let dx0 = orilla(x0, e); let dy0 = orilla(y0, alto);
        var cerca0 = min(dx0, dy0); if (dx0 < vuelta && dy0 < vuelta) { cerca0 = vuelta - sqrt((vuelta - dx0) * (vuelta - dx0) + (vuelta - dy0) * (vuelta - dy0)); }
        let dx1 = orilla(x1, e); let dy1 = orilla(y1, alto);
        var cerca1 = min(dx1, dy1); if (dx1 < vuelta && dy1 < vuelta) { cerca1 = vuelta - sqrt((vuelta - dx1) * (vuelta - dx1) + (vuelta - dy1) * (vuelta - dy1)); }
        let dx2 = orilla(x2, e); let dy2 = orilla(y2, alto);
        var cerca2 = min(dx2, dy2); if (dx2 < vuelta && dy2 < vuelta) { cerca2 = vuelta - sqrt((vuelta - dx2) * (vuelta - dx2) + (vuelta - dy2) * (vuelta - dy2)); }
        let rm = ruido3_n(pn0 * (7.0 / e), pn1 * (7.0 / e), pn2 * (7.0 / e), s + 10u, a32);
        let borde0 = cerca0 - escalar(0.1, 0.55, rm.x) * (0.3 + m.desgaste) * e * 0.045 + grano.x * e * 0.014;
        let borde1 = cerca1 - escalar(0.1, 0.55, rm.y) * (0.3 + m.desgaste) * e * 0.045 + grano.y * e * 0.014;
        let borde2 = cerca2 - escalar(0.1, 0.55, rm.z) * (0.3 + m.desgaste) * e * 0.045 + grano.z * e * 0.014;
        let junta0 = 1.0 - escalar(e * 0.016, e * 0.034, borde0);
        let junta1 = 1.0 - escalar(e * 0.016, e * 0.034, borde1);
        let junta2 = 1.0 - escalar(e * 0.016, e * 0.034, borde2);
        let lomo0 = escalar(e * 0.03, e * 0.085, borde0);
        let lomo1 = escalar(e * 0.03, e * 0.085, borde1);
        let lomo2 = escalar(e * 0.03, e * 0.085, borde2);
        let rp1 = ruido3_n(pn0 * 0.8, pn1 * 0.8, pn2 * 0.8, s + 11u, a32);
        let p0 = escalar(0.4, 0.75, rp1.x); let p1 = escalar(0.4, 0.75, rp1.y); let p2 = escalar(0.4, 0.75, rp1.z);
        var poro0 = 0.0; var poro1 = 0.0; var poro2 = 0.0;
        if (p0 > 0.0 || p1 > 0.0 || p2 > 0.0) {
          let rp2 = ruido3_n(pn0 * 0.12, pn1 * 0.12, pn2 * 0.12, s + 16u, a32);
          poro0 = p0 * escalar(-0.2, 0.3, rp2.x);
          poro1 = p1 * escalar(-0.2, 0.3, rp2.y);
          poro2 = p2 * escalar(-0.2, 0.3, rp2.z);
        }
        let ladeo0 = lx0 * (x0 / e - cual0 - 0.5) + ly0 * (y0 / alto - floor(y0 / alto) - 0.5);
        let ladeo1 = lx1 * (x1 / e - cual1 - 0.5) + ly1 * (y1 / alto - floor(y1 / alto) - 0.5);
        let ladeo2 = lx2 * (x2 / e - cual2 - 0.5) + ly2 * (y2 / alto - floor(y2 / alto) - 0.5);
        let cuerpo0 = 0.02 * grano.x + 0.045 * (r0 - 0.5) + 0.035 * ladeo0 - 0.022 * (1.0 - lomo0) - 0.016 * poro0;
        let cuerpo1 = 0.02 * grano.y + 0.045 * (r1 - 0.5) + 0.035 * ladeo1 - 0.022 * (1.0 - lomo1) - 0.016 * poro1;
        let cuerpo2 = 0.02 * grano.z + 0.045 * (r2 - 0.5) + 0.035 * ladeo2 - 0.022 * (1.0 - lomo2) - 0.016 * poro2;
        t.alto = e * mix(cuerpo0, 0.012 * grano.x - 0.085, junta0);
        hu = e * mix(cuerpo1, 0.012 * grano.y - 0.085, junta1);
        hv = e * mix(cuerpo2, 0.012 * grano.z - 0.085, junta2);
        if (!solo) {
          let r2c = dado_n(cual0, fila0, 4.0, s + 2u, a32);
          let barro = t.color * vec3f(1.0 + 0.16 * (r2c - 0.5), 1.0, 1.0 - 0.3 * (r2c - 0.5)) * ((0.64 + 0.55 * r0) * (1.0 + 0.4 * grano.x) * (1.0 - 0.45 * escalar(0.8, 0.9, r2c)) * (1.0 - 0.35 * poro0) * (1.0 + 0.15 * (1.0 - lomo0)));
          var sal = 0.0;
          if (m.desgaste > 0.0) { sal = escalar(0.12, 0.5, nubes_n(pn0 * (2.2 / e), 3u, s + 15u, a32)) * m.desgaste * 0.3; }
          t.color = mix(mix(barro, m.otro, sal), m.otro * (0.9 + 0.35 * grano.x), junta0);
        }
      } else {
        let onda = nubes3_n(pn0 * (1.6 / e), pn1 * (1.6 / e), pn2 * (1.6 / e), 4u, s + 5u, a32);
        var falta = vec3f(0.0);
        if (m.desgaste > 0.0) {
          let nf = nubes3_n(pn0 * (2.7 / e), pn1 * (2.7 / e), pn2 * (2.7 / e), 5u, s + 12u, a32);
          let kf = escalar(0.0, 0.05, m.desgaste); let off = 0.24 * (1.0 - m.desgaste);
          falta = vec3f(escalar(0.16, 0.2, nf.x - off), escalar(0.16, 0.2, nf.y - off), escalar(0.16, 0.2, nf.z - off)) * kf;
        }
        if (!solo) { t.color = mix(t.color * (1.0 + 0.1 * grano.x + 0.16 * onda.x), m.otro, falta.x); }
        t.alto = 0.45 * grano.x + 0.8 * onda.x - 0.9 * falta.x;
        hu = 0.45 * grano.y + 0.8 * onda.y - 0.9 * falta.y;
        hv = 0.45 * grano.z + 0.8 * onda.z - 0.9 * falta.z;
      }
      if (!solo && m.desgaste > 0.0) { t.color *= 1.0 - 0.35 * escalar(0.0, 0.45, nubes_n(vec3f(ab0.x * 5.0 / e, ab0.y * 0.7 / e, 1.0), 4u, s + 13u, a32)) * m.desgaste; }
      t.aspereza = clamp(t.aspereza + 0.08 * grano.x, 0.3, 1.0);
    }
    case 9u: {
      let doblez = nubes3_n(q0 * (5.0 / e), q1 * (5.0 / e), q2 * (5.0 / e), 4u, s, a32);
      t.alto = 0.5 * doblez.x; hu = 0.5 * doblez.y; hv = 0.5 * doblez.z;
      if (!solo) {
        let ab = plano_de(m, q0, mira); let a = ab.x; let b = ab.y;
        let r = length(ab); let g1 = e * 0.0045;
        let diente = e * (0.3 + 0.028 * clamp(sin(atan2(b, a) * 14.0) * 3.0, -1.0, 1.0));
        var linea = max(renglon(r - diente, g1), max(renglon(r - e * 0.2, g1), renglon(r - e * 0.07, g1)));
        let raya = escalar(-0.2, 0.0, sin((a + b) * 60.0 / e));
        linea = max(linea, 0.7 * raya * max(renglon(a, g1 * 0.6), renglon(b, g1 * 0.6)) * (1.0 - escalar(e * 0.4, e * 0.41, r)));
        linea = max(linea, 0.22 * max(renglon(orilla(a, e * 0.1), g1 * 0.5), renglon(orilla(b, e * 0.1), g1 * 0.5)));
        t.color = mix(t.color * (1.0 + 0.3 * doblez.x), m.otro, linea);
      }
    }
    case 10u: {
      let ab0 = plano_de(m, q0, mira); let ab1 = plano_de(m, q1, mira); let ab2 = plano_de(m, q2, mira);
      let hilo = e * 0.02;
      let c0 = sin(ab0.x * 6.283185307 / hilo) * sin(ab0.y * 6.283185307 / hilo);
      let c1 = sin(ab1.x * 6.283185307 / hilo) * sin(ab1.y * 6.283185307 / hilo);
      let c2 = sin(ab2.x * 6.283185307 / hilo) * sin(ab2.y * 6.283185307 / hilo);
      let grueso = ruido3_n(vec3f(ab0.x * 0.4 / hilo, ab0.y * 0.05 / hilo, 1.0), vec3f(ab1.x * 0.4 / hilo, ab1.y * 0.05 / hilo, 1.0), vec3f(ab2.x * 0.4 / hilo, ab2.y * 0.05 / hilo, 1.0), s, a32)
                 + ruido3_n(vec3f(ab0.x * 0.05 / hilo, ab0.y * 0.4 / hilo, 2.0), vec3f(ab1.x * 0.05 / hilo, ab1.y * 0.4 / hilo, 2.0), vec3f(ab2.x * 0.05 / hilo, ab2.y * 0.4 / hilo, 2.0), s + 1u, a32);
      t.alto = hilo * (0.16 * c0 + 0.1 * grueso.x);
      hu = hilo * (0.16 * c1 + 0.1 * grueso.y);
      hv = hilo * (0.16 * c2 + 0.1 * grueso.z);
      if (!solo) {
        let usado = nubes_n(q0 * (5.0 / e), 4u, s + 2u, a32);
        let gasto = escalar(0.15, 0.8, canto * 1.2 + usado * 0.9) * m.desgaste;
        t.color = mix(t.color * ((0.86 + 0.14 * c0) * (1.0 + 0.1 * grueso.x) * (1.0 + 0.3 * usado)), m.otro, 0.7 * gasto);
        t.aspereza = clamp(t.aspereza + 0.12 * usado + 0.1 * gasto, 0.3, 1.0);
      }
    }
    case 11u: {
      let hoja = e * 0.012;
      let ch = ruido3_n(vec3f(v0 * 1.5 / e, w0 * 1.5 / e, 3.0), vec3f(v1 * 1.5 / e, w1 * 1.5 / e, 3.0), vec3f(v2 * 1.5 / e, w2 * 1.5 / e, 3.0), s, a32) * hoja * 1.5;
      let h0 = entera((u0 + ch.x) / hoja); let h1 = entera((u1 + ch.y) / hoja); let h2 = entera((u2 + ch.z) / hoja);
      let r0 = dado_n(h0, 1.0, 1.0, s + 1u, a32);
      var r1 = r0; if (h1 != h0) { r1 = dado_n(h1, 1.0, 1.0, s + 1u, a32); }
      var r2 = r0; if (h2 != h0) { r2 = dado_n(h2, 1.0, 1.0, s + 1u, a32); }
      let grupo = ruido3_n(vec3f((u0 + ch.x) * 0.18 / hoja, v0 * 0.6 / e, w0 * 0.6 / e), vec3f((u1 + ch.y) * 0.18 / hoja, v1 * 0.6 / e, w1 * 0.6 / e), vec3f((u2 + ch.z) * 0.18 / hoja, v2 * 0.6 / e, w2 * 0.6 / e), s + 2u, a32);
      t.alto = hoja * (0.5 * r0 + 0.8 * grupo.x);
      hu = hoja * (0.5 * r1 + 0.8 * grupo.y);
      hv = hoja * (0.5 * r2 + 0.8 * grupo.z);
      if (!solo) {
        var viejo = 0.0;
        if (m.desgaste > 0.0) { viejo = escalar(-0.1, 0.5, nubes_n(q0 * (3.0 / e), 4u, s + 3u, a32)) * m.desgaste * 0.6; }
        t.color = mix(t.color * ((0.74 + 0.3 * r0) * (1.0 + 0.12 * grupo.x)), m.otro, viejo);
      }
    }
    case 12u: {
      let ab0 = plano_de(m, q0, mira); let ab1 = plano_de(m, q1, mira); let ab2 = plano_de(m, q2, mira);
      let o0 = sin(ab0.x * 6.283185307 / (e * 0.075)); let o1 = sin(ab1.x * 6.283185307 / (e * 0.075)); let o2 = sin(ab2.x * 6.283185307 / (e * 0.075));
      let fibra = ruido3_n(vec3f(ab0.x * 9.0 / e, ab0.y * 60.0 / e, 1.0), vec3f(ab1.x * 9.0 / e, ab1.y * 60.0 / e, 1.0), vec3f(ab2.x * 9.0 / e, ab2.y * 60.0 / e, 1.0), s, a32)
                + ruido3_n(vec3f(ab0.x * 70.0 / e, ab0.y * 14.0 / e, 2.0), vec3f(ab1.x * 70.0 / e, ab1.y * 14.0 / e, 2.0), vec3f(ab2.x * 70.0 / e, ab2.y * 14.0 / e, 2.0), s + 1u, a32) * 0.6;
      let golpe = nubes3_n(q0 * (2.6 / e), q1 * (2.6 / e), q2 * (2.6 / e), 4u, s + 2u, a32);
      t.alto = e * (0.0003 * o0 + 0.0004 * fibra.x + 0.009 * golpe.x);
      hu = e * (0.0003 * o1 + 0.0004 * fibra.y + 0.009 * golpe.y);
      hv = e * (0.0003 * o2 + 0.0004 * fibra.z + 0.009 * golpe.z);
      if (!solo) {
        let usado = escalar(0.1, 0.8, canto * 1.3 + golpe.x * 0.8) * m.desgaste;
        var mancha = 0.0;
        if (m.desgaste > 0.0) { mancha = escalar(0.1, 0.45, nubes_n(q0 * (1.3 / e), 3u, s + 3u, a32)) * m.desgaste; }
        t.color = mix(t.color * ((1.0 + 0.01 * o0) * (1.0 + 0.07 * fibra.x) * (1.0 + 0.16 * golpe.x) * (1.0 - 0.22 * mancha)), m.otro, 0.65 * usado);
        t.aspereza = clamp(t.aspereza + 0.06 * fibra.x, 0.5, 1.0);
      }
    }
    case 13u: {
      let onda = nubes3_n(q0 * (2.2 / e), q1 * (2.2 / e), q2 * (2.2 / e), 3u, s, a32);
      let g0 = q0 * (9.0 / e) + vec3f(0.3 * onda.x);
      let g1 = q1 * (9.0 / e) + vec3f(0.3 * onda.y);
      let g2 = q2 * (9.0 / e) + vec3f(0.3 * onda.z);
      let c0 = vec3f(entera(g0.x), entera(g0.y), entera(g0.z));
      let c1 = vec3f(entera(g1.x), entera(g1.y), entera(g1.z));
      let c2 = vec3f(entera(g2.x), entera(g2.y), entera(g2.z));
      let r0 = 0.26 * dado_n(c0.x, c0.y, c0.z, s + 8u, a32) - 0.06;
      var en0 = vec3f(0.0); var peca0 = 0.0;
      if (r0 > 0.02) {
        en0 = vec3f(0.3 + 0.4 * dado_n(c0.x, c0.y, c0.z, s + 5u, a32), 0.3 + 0.4 * dado_n(c0.x, c0.y, c0.z, s + 6u, a32), 0.3 + 0.4 * dado_n(c0.x, c0.y, c0.z, s + 7u, a32));
        peca0 = 1.0 - escalar(r0 * 0.6, r0, length(g0 - c0 - en0));
      }
      var peca1 = 0.0;
      if (c1.x == c0.x && c1.y == c0.y && c1.z == c0.z) {
        if (r0 > 0.02) { peca1 = 1.0 - escalar(r0 * 0.6, r0, length(g1 - c1 - en0)); }
      } else {
        let r1 = 0.26 * dado_n(c1.x, c1.y, c1.z, s + 8u, a32) - 0.06;
        if (r1 > 0.02) {
          let en1 = vec3f(0.3 + 0.4 * dado_n(c1.x, c1.y, c1.z, s + 5u, a32), 0.3 + 0.4 * dado_n(c1.x, c1.y, c1.z, s + 6u, a32), 0.3 + 0.4 * dado_n(c1.x, c1.y, c1.z, s + 7u, a32));
          peca1 = 1.0 - escalar(r1 * 0.6, r1, length(g1 - c1 - en1));
        }
      }
      var peca2 = 0.0;
      if (c2.x == c0.x && c2.y == c0.y && c2.z == c0.z) {
        if (r0 > 0.02) { peca2 = 1.0 - escalar(r0 * 0.6, r0, length(g2 - c2 - en0)); }
      } else {
        let r2 = 0.26 * dado_n(c2.x, c2.y, c2.z, s + 8u, a32) - 0.06;
        if (r2 > 0.02) {
          let en2 = vec3f(0.3 + 0.4 * dado_n(c2.x, c2.y, c2.z, s + 5u, a32), 0.3 + 0.4 * dado_n(c2.x, c2.y, c2.z, s + 6u, a32), 0.3 + 0.4 * dado_n(c2.x, c2.y, c2.z, s + 7u, a32));
          peca2 = 1.0 - escalar(r2 * 0.6, r2, length(g2 - c2 - en2));
        }
      }
      t.alto = e * (0.006 * onda.x - 0.0015 * peca0);
      hu = e * (0.006 * onda.y - 0.0015 * peca1);
      hv = e * (0.006 * onda.z - 0.0015 * peca2);
      if (!solo) {
        let barro = escalar(0.2, 0.9, canto + 0.5 * onda.x) * m.desgaste;
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.4, nubes_n(q0 * (3.0 / e), 4u, s + 2u, a32)) * m.desgaste; }
        t.color = mix(t.color * (1.0 + 0.12 * onda.x), m.otro, max(0.55 * peca0 * m.desgaste, 0.8 * barro));
        t.aspereza = clamp(t.aspereza + 0.12 * huella + 0.3 * barro, 0.04, 1.0);
      }
    }
    @si
    case 7u: {
      let d0 = q0 / e; let d1 = q1 / e; let d2 = q2 / e;
      let hoyo0 = crateres_n(d0 * 1.3, s, a32) + 0.45 * crateres_n(d0 * 3.7, s + 10u, a32) + 0.2 * crateres_n(d0 * 9.1, s + 20u, a32);
      let hoyo1 = crateres_n(d1 * 1.3, s, a32) + 0.45 * crateres_n(d1 * 3.7, s + 10u, a32) + 0.2 * crateres_n(d1 * 9.1, s + 20u, a32);
      let hoyo2 = crateres_n(d2 * 1.3, s, a32) + 0.45 * crateres_n(d2 * 3.7, s + 10u, a32) + 0.2 * crateres_n(d2 * 9.1, s + 20u, a32);
      let fino = nubes3_n(d0 * 6.0, d1 * 6.0, d2 * 6.0, 5u, s + 40u, a32);
      t.alto = e * (0.16 * hoyo0 + 0.03 * fino.x);
      hu = e * (0.16 * hoyo1 + 0.03 * fino.y);
      hv = e * (0.16 * hoyo2 + 0.03 * fino.z);
      t.aspereza = 1.0;
      if (!solo) {
        let mar = escalar(-0.05, 0.2, nubes_n(d0 * 0.8, 4u, s + 30u, a32));
        t.color = mix(t.color, m.otro, 0.7 * mar) * clamp(1.0 + 0.5 * fino.x + 0.5 * hoyo0, 0.2, 1.6);
      }
    }
    case 8u: {
      let ab0 = plano_de(m, q0, mira); let ab1 = plano_de(m, q1, mira); let ab2 = plano_de(m, q2, mira);
      let grueso = e * 0.012;
      var pa0 = e; var pb0 = e * 0.62; let ca0_base = entera(ab0.x / pa0); let cb0_base = entera(ab0.y / pb0);
      var ca0 = ca0_base; var cb0 = cb0_base;
      let corte0 = dado_n(ca0, cb0, 3.0, s + 20u, a32);
      if (corte0 > 0.45) { pa0 *= 0.5; ca0 = entera(ab0.x / pa0) + 5000.0; }
      if (corte0 > 0.72) { pb0 *= 0.5; cb0 = entera(ab0.y / pb0) + 5000.0; }
      let r0 = dado_n(ca0, cb0, 1.0, s + 21u, a32);
      let oa0 = orilla(ab0.x, pa0); let ob0 = orilla(ab0.y, pb0);
      let junta0 = 1.0 - escalar(grueso * 0.4, grueso, min(oa0, ob0));
      let rem0 = 1.0 - escalar(grueso * 0.7, grueso * 1.1, length(vec2f(oa0 - grueso * 4.0, ob0 - grueso * 4.0)));
      var pa1 = e; var pb1 = e * 0.62; var ca1 = entera(ab1.x / pa1); var cb1 = entera(ab1.y / pb1);
      var corte1 = corte0; if (ca1 != ca0_base || cb1 != cb0_base) { corte1 = dado_n(ca1, cb1, 3.0, s + 20u, a32); }
      if (corte1 > 0.45) { pa1 *= 0.5; ca1 = entera(ab1.x / pa1) + 5000.0; }
      if (corte1 > 0.72) { pb1 *= 0.5; cb1 = entera(ab1.y / pb1) + 5000.0; }
      var r1 = r0; if (ca1 != ca0 || cb1 != cb0) { r1 = dado_n(ca1, cb1, 1.0, s + 21u, a32); }
      let oa1 = orilla(ab1.x, pa1); let ob1 = orilla(ab1.y, pb1);
      let junta1 = 1.0 - escalar(grueso * 0.4, grueso, min(oa1, ob1));
      let rem1 = 1.0 - escalar(grueso * 0.7, grueso * 1.1, length(vec2f(oa1 - grueso * 4.0, ob1 - grueso * 4.0)));
      var pa2 = e; var pb2 = e * 0.62; var ca2 = entera(ab2.x / pa2); var cb2 = entera(ab2.y / pb2);
      var corte2 = corte0; if (ca2 != ca0_base || cb2 != cb0_base) { corte2 = dado_n(ca2, cb2, 3.0, s + 20u, a32); }
      if (corte2 > 0.45) { pa2 *= 0.5; ca2 = entera(ab2.x / pa2) + 5000.0; }
      if (corte2 > 0.72) { pb2 *= 0.5; cb2 = entera(ab2.y / pb2) + 5000.0; }
      var r2 = r0; if (ca2 != ca0 || cb2 != cb0) { r2 = dado_n(ca2, cb2, 1.0, s + 21u, a32); }
      let oa2 = orilla(ab2.x, pa2); let ob2 = orilla(ab2.y, pb2);
      let junta2 = 1.0 - escalar(grueso * 0.4, grueso, min(oa2, ob2));
      let rem2 = 1.0 - escalar(grueso * 0.7, grueso * 1.1, length(vec2f(oa2 - grueso * 4.0, ob2 - grueso * 4.0)));
      var salta = vec3f(0.0);
      if (salta_aporta(m.desgaste, canto)) {
        let sn = nubes3_n(q0 * (30.0 / e), q1 * (30.0 / e), q2 * (30.0 / e), 3u, s + 11u, a32);
        salta = vec3f(escalar(0.3, 0.75, canto * (1.0 + 1.6 * sn.x)), escalar(0.3, 0.75, canto * (1.0 + 1.6 * sn.y)), escalar(0.3, 0.75, canto * (1.0 + 1.6 * sn.z))) * m.desgaste;
      }
      let rn = ruido3_n(q0 * 2.2, q1 * 2.2, q2 * 2.2, s + 7u, a32);
      t.alto = 0.006 * rn.x + grueso * (0.5 * rem0 - 1.3 * junta0 + 0.25 * r0) - 0.02 * salta.x;
      hu = 0.006 * rn.y + grueso * (0.5 * rem1 - 1.3 * junta1 + 0.25 * r1) - 0.02 * salta.y;
      hv = 0.006 * rn.z + grueso * (0.5 * rem2 - 1.3 * junta2 + 0.25 * r2) - 0.02 * salta.z;
      if (!solo) {
        let tono = nubes_n(q0 * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_n(q0 * (17.0 / e), 3u, s + 4u, a32);
        var mugre = 0.0;
        if (m.desgaste > 0.0) { mugre = escalar(0.0, 0.42, nubes_n(vec3f(u0 * 1.3 / e, v0 * 9.0 / e, w0 * 9.0 / e), 4u, s + 23u, a32)) * m.desgaste; }
        t.color *= (1.0 + 0.1 * tono) * (0.84 + 0.24 * r0);
        if (r0 > 0.9) { t.color = mix(t.color, m.otro, 0.75); }
        t.color *= (1.0 - 0.75 * junta0) * (1.0 - 0.5 * mugre) * (1.0 - 0.25 * rem0);
        t.color = mix(t.color, m.otro, salta.x) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.22 * (r0 - 0.5) + 0.3 * mugre + 0.15 * salta.x, 0.08, 1.0);
      }
    }
    @fin
    default: { return Toca3(t, 0.0, 0.0); }
  }
  if (m.polvo > 0.0 && sube > 0.0 && !solo) {
    let cae = clamp(sube * sube * m.polvo * (0.55 + 0.45 * escalar(-0.25, 0.3, nubes_n(q0 * 0.09, 4u, s + 200u, a32)) + 0.5 * clamp(-canto, 0.0, 1.0)), 0.0, 0.9);
    t.color = mix(t.color, vec3f(0.36, 0.33, 0.29), cae);
    t.aspereza = mix(t.aspereza, 0.95, cae);
    t.metal *= 1.0 - cae;
  }
  t.alto *= m.relieve; hu *= m.relieve; hv *= m.relieve;
  return Toca3(t, hu, hv);
}

fn suave01_d(t: f32) -> vec2f { return vec2f(t * t * (3.0 - 2.0 * t), 6.0 * t * (1.0 - t)); }
fn escalar_d(a: f32, b: f32, x: f32) -> vec2f {
  let u = (x - a) / (b - a);
  if (u <= 0.0) { return vec2f(0.0, 0.0); }
  if (u >= 1.0) { return vec2f(1.0, 0.0); }
  return vec2f(u * u * (3.0 - 2.0 * u), 6.0 * u * (1.0 - u) / (b - a));
}
fn orilla_d(x: f32, a: f32) -> vec2f {
  let t = x - floor(x / a) * a;
  let d = select(-1.0, 1.0, t < a - t);
  let ds = select(d, 0.0, t == 0.0 || t == a - t);
  return vec2f(min(t, a - t), ds);
}
fn signo0(x: f32) -> f32 {
  if (x == 0.0) { return 0.0; }
  return select(-1.0, 1.0, x > 0.0);
}
fn plano_ejes(m: Hecha, q: vec3f, n: vec3f) -> EjesPlano {
  let a = abs(dot(n, m.u)); let b = abs(dot(n, m.v)); let c = abs(dot(n, m.w));
  if (a >= b && a >= c) { return EjesPlano(m.v, m.w, dot(q, m.v), dot(q, m.w)); }
  if (b >= c) { return EjesPlano(m.u, m.w, dot(q, m.u), dot(q, m.w)); }
  return EjesPlano(m.u, m.v, dot(q, m.u), dot(q, m.v));
}
fn dado_sel(x: f32, y: f32, z: f32, s: u32, modo: u32) -> f32 {
  if ((modo & 4u) != 0u) { return dado32(x, y, z, s); }
  if ((modo & 1u) != 0u) { return dado_n(x, y, z, s, false); }
  return dado(x, y, z, s);
}
fn nubes_sel(p: vec3f, capas: u32, s: u32, modo: u32) -> f32 {
  if ((modo & 4u) != 0u) { return nubes_n(p, capas, s, true); }
  if ((modo & 1u) != 0u) { return nubes_n(p, capas, s, false); }
  return nubes(p, capas, s);
}
// Valor [-1, 1] en .x y gradiente 3D en .yzw, con las mismas esquinas que `ruido`.
fn ruido_grad(p: vec3f, s: u32, modo: u32) -> vec4f {
  let c = floor(clamp(p, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g = clamp(p - c, vec3f(0.0), vec3f(1.0));
  let f = g * g * (3.0 - 2.0 * g);
  let df = 6.0 * g * (1.0 - g);
  let x0 = casilla(c.x); let x1 = casilla(c.x + 1.0);
  let y0 = casilla(c.y); let y1 = casilla(c.y + 1.0);
  let z0 = casilla(c.z); let z1 = casilla(c.z + 1.0);
  var v000 = 0.0; var v100 = 0.0; var v010 = 0.0; var v110 = 0.0;
  var v001 = 0.0; var v101 = 0.0; var v011 = 0.0; var v111 = 0.0;
  if ((modo & 4u) != 0u) {
    let ss = pcg32(s); let hz0 = pcg32(z0 ^ ss); let hz1 = pcg32(z1 ^ ss);
    let hy00 = pcg32(y0 ^ hz0); let hy10 = pcg32(y1 ^ hz0); let hy01 = pcg32(y0 ^ hz1); let hy11 = pcg32(y1 ^ hz1);
    v000 = fraccion32(pcg32(x0 ^ hy00)); v100 = fraccion32(pcg32(x1 ^ hy00));
    v010 = fraccion32(pcg32(x0 ^ hy10)); v110 = fraccion32(pcg32(x1 ^ hy10));
    v001 = fraccion32(pcg32(x0 ^ hy01)); v101 = fraccion32(pcg32(x1 ^ hy01));
    v011 = fraccion32(pcg32(x0 ^ hy11)); v111 = fraccion32(pcg32(x1 ^ hy11));
  } else if ((modo & 1u) != 0u) {
    let sal = sal_nat(s);
    let y0l = y0 << 21u; let y1l = y1 << 21u; let y0h = y0 >> 11u; let y1h = y1 >> 11u; let z0h = z0 << 10u; let z1h = z1 << 10u;
    let a00 = (x0 | y0l) ^ sal.x; let a10 = (x1 | y0l) ^ sal.x; let a01 = (x0 | y1l) ^ sal.x; let a11 = (x1 | y1l) ^ sal.x;
    let b00 = (y0h | z0h) ^ sal.y; let b10 = (y1h | z0h) ^ sal.y; let b01 = (y0h | z1h) ^ sal.y; let b11 = (y1h | z1h) ^ sal.y;
    v000 = fraccion(revolver_nat(vec2u(a00, b00))); v100 = fraccion(revolver_nat(vec2u(a10, b00)));
    v010 = fraccion(revolver_nat(vec2u(a01, b10))); v110 = fraccion(revolver_nat(vec2u(a11, b10)));
    v001 = fraccion(revolver_nat(vec2u(a00, b01))); v101 = fraccion(revolver_nat(vec2u(a10, b01)));
    v011 = fraccion(revolver_nat(vec2u(a01, b11))); v111 = fraccion(revolver_nat(vec2u(a11, b11)));
  } else {
    let sal = sal_de(s);
    v000 = celda(x0, y0, z0, sal); v100 = celda(x1, y0, z0, sal);
    v010 = celda(x0, y1, z0, sal); v110 = celda(x1, y1, z0, sal);
    v001 = celda(x0, y0, z1, sal); v101 = celda(x1, y0, z1, sal);
    v011 = celda(x0, y1, z1, sal); v111 = celda(x1, y1, z1, sal);
  }
  // La misma interpolación que ruido. Expandir el polinomio cambia el
  // redondeo y puede llevar la siguiente capa a otra celda.
  let x00 = mix(v000, v100, f.x); let x10 = mix(v010, v110, f.x);
  let x01 = mix(v001, v101, f.x); let x11 = mix(v011, v111, f.x);
  let a = mix(x00, x10, f.y); let b = mix(x01, x11, f.y);
  let gx = 2.0 * df.x * mix(mix(v100 - v000, v110 - v010, f.y), mix(v101 - v001, v111 - v011, f.y), f.z);
  let gy = 2.0 * df.y * mix(x10 - x00, x11 - x01, f.z);
  let gz = 2.0 * df.z * (b - a);
  return vec4f(mix(a, b, f.z) * 2.0 - 1.0, gx, gy, gz);
}
// Regla de la cadena exacta en octavas giradas: J_i = [[ci, si, 0], [-si, ci, 0], [0, 0, zi]].
fn nubes_grad(p: vec3f, capas: u32, s: u32, modo: u32) -> vec4f {
  var suma = 0.0; var grad = vec3f(0.0); var peso = 0.5; var q = p;
  var ci = 1.0; var si = 0.0; var zi = 1.0;
  for (var i = 0u; i < capas; i++) {
    let rg = ruido_grad(q, s + i, modo);
    suma += rg.x * peso;
    grad += vec3f(ci * rg.y - si * rg.z, si * rg.y + ci * rg.z, zi * rg.w) * peso;
    peso *= 0.5;
    q = avanza_nube(q);
    let cn = 1.62 * ci - 1.18 * si; let sn = 1.62 * si + 1.18 * ci;
    ci = cn; si = sn; zi *= 2.03;
  }
  return vec4f(suma, grad.x, grad.y, grad.z);
}
fn rayones_grad(ab: vec2f, gira: f32, e: f32, s: u32, modo: u32) -> vec3f {
  let co = cos(gira); let se = sin(gira);
  let inv_y = 1.0 / (e * 0.03); let inv_x = 1.0 / (e * 0.55);
  let y = (ab.y * co - ab.x * se) / (e * 0.03); let franja = entera(y);
  let x = (ab.x * co + ab.y * se) / (e * 0.55) + dado_sel(franja, 1.0, 1.0, s, modo) * 7.0;
  let r = dado_sel(franja, entera(x), 2.0, s, modo);
  if (r < 0.86) { return vec3f(0.0); }
  let largo = 0.15 + 0.35 * dado_sel(franja, entera(x), 3.0, s, modo);
  let fx = x - floor(x) - 0.5; let fy = y - floor(y) - 0.5;
  let ex = escalar_d(largo * 0.6, largo, abs(fx));
  let ey = escalar_d(0.03, 0.11, abs(fy));
  let punta = 1.0 - ex.x; let banda = 1.0 - ey.x; let amp = (r - 0.86) * 7.0;
  let dval_dx = banda * (-ex.y * signo0(fx)) * amp;
  let dval_dy = (-ey.y * signo0(fy)) * punta * amp;
  return vec3f(banda * punta * (r - 0.86) * 7.0, dval_dx * (co * inv_x) + dval_dy * (-se * inv_y), dval_dx * (se * inv_x) + dval_dy * (co * inv_y));
}
@si
fn crateres_grad(p: vec3f, s: u32, modo: u32) -> vec4f {
  let celda_p = vec3f(entera(p.x), entera(p.y), entera(p.z));
  let antes = p - celda_p; let despues = celda_p + 1.0 - p;
  var suma = 0.0; var grad = vec3f(0.0);
  for (var i = 0u; i < 27u; i++) {
    let ix = i % 3u; let iy = (i / 3u) % 3u; let iz = i / 9u;
    let falta = vec3f(select(select(despues.x, 0.0, ix == 1u), antes.x, ix == 0u), select(select(despues.y, 0.0, iy == 1u), antes.y, iy == 0u), select(select(despues.z, 0.0, iz == 1u), antes.z, iz == 0u));
    let f2 = dot(falta, falta);
    if (f2 > 0.4) { continue; }
    let c = celda_p + vec3f(f32(ix), f32(iy), f32(iz)) - 1.0;
    let r = 0.15 + 0.3 * dado_sel(c.x, c.y, c.z, s + 3u, modo);
    if ((modo & 1u) != 0u && fuera_del_crater(falta, f2, r)) { continue; }
    let medio = c + vec3f(dado_sel(c.x, c.y, c.z, s, modo), dado_sel(c.x, c.y, c.z, s + 1u, modo), dado_sel(c.x, c.y, c.z, s + 2u, modo));
    let diff = p - medio; let L = length(diff); let d = L / r;
    if (d < 1.0) { suma += r * (d * d * 1.2 - 1.0); grad += diff * (2.4 / r); }
    else if (d < 1.4) { suma += r * 0.2 * (1.0 - (d - 1.0) / 0.4); grad += diff * (-0.5 / max(L, 1.0e-6)); }
  }
  return vec4f(suma, grad.x, grad.y, grad.z);
}
@fin

// Si este material se deriva. El papel no: su relieve son los escalones entre hojas, y en un escalón la derivada es 0.
fn deriva(m: Hecha) -> bool { return (m.n1 & 2u) != 0u && m.clase != 11u && m.clase != 14u; }
// Una sola evaluación del material con la derivada exacta de `t.alto` respecto a `q`.
fn en_grad(m: Hecha, base: Toca, q: vec3f, mira: vec3f, sube: f32, canto: f32, solo: bool) -> TocaGrad {
  var t = base; var grad = vec3f(0.0);
  let s = m.semilla; let e = m.escala; let modo = m.n1;
  let u = dot(q, m.u); let v = dot(q, m.v); let w = dot(q, m.w);
  switch (m.clase) {
    case 1u: {
      let r = dado_sel(entera(v / e), 5.0, 1.0, s, modo);
      let tu = nubes_grad(vec3f(u * 0.011 + r * 61.0, v * 0.045, w * 0.045), 3u, s + 1u, modo);
      let ang = v * 0.42 + w * 0.6 + tu.x * 17.0 + r * 40.0;
      let vd = suave01_d(0.5 + 0.5 * sin(ang));
      let dvk = vd.y * (0.5 * cos(ang));
      let fg = ruido_grad(vec3f(u * 0.09 + r * 31.0, v * 2.6, w * 2.6), s + 5u, modo);
      let pg = ruido_grad(vec3f(u * 0.14, v * 3.7 + r * 11.0, w * 3.7), s + 6u, modo);
      let pd = escalar_d(0.5, 0.85, pg.x);
      let ov = orilla_d(v, e); let jd = escalar_d(0.25, 1.1, ov.x); let junta = 1.0 - jd.x;
      var raya = 0.0; var dru = 0.0; var drv = 0.0;
      if (m.desgaste > 0.0) {
        let r1 = ruido_grad(vec3f(u * 0.03 + v * 0.05, v * 0.33 - u * 0.06, 2.0), s + 17u, modo);
        let e1 = escalar_d(0.955, 0.985, 1.0 - abs(r1.x));
        if (e1.x > 0.0) {
          let r2 = ruido_grad(vec3f(u * 0.03, v * 0.03, 9.0), s + 18u, modo);
          let e2 = escalar_d(0.1, 0.5, r2.x);
          raya = e1.x * e2.x * m.desgaste;
          let sg = -signo0(r1.x);
          let de1u = e1.y * sg * (r1.y * 0.03 - r1.z * 0.06);
          let de1v = e1.y * sg * (r1.y * 0.05 + r1.z * 0.33);
          dru = (de1u * e2.x + e1.x * e2.y * r2.y * 0.03) * m.desgaste;
          drv = (de1v * e2.x + e1.x * e2.y * r2.z * 0.03) * m.desgaste;
        }
      }
      t.alto = 0.035 * fg.x + 0.05 * vd.x - 0.07 * pd.x - 0.7 * junta - 0.12 * raya;
      let gu = 0.035 * fg.y * 0.09 + 0.05 * dvk * (tu.y * 0.011 * 17.0) - 0.07 * pd.y * pg.y * 0.14 - 0.12 * dru;
      let gv = 0.035 * fg.z * 2.6 + 0.05 * dvk * (0.42 + tu.z * 0.045 * 17.0) - 0.07 * pd.y * pg.z * 3.7 + 0.7 * jd.y * ov.y - 0.12 * drv;
      let gw = 0.035 * fg.w * 2.6 + 0.05 * dvk * (0.6 + tu.w * 0.045 * 17.0) - 0.07 * pd.y * pg.w * 3.7;
      grad = m.u * gu + m.v * gv + m.w * gw;
      if (!solo) {
        var gasto = 0.0; var mancha = 0.0;
        if (m.desgaste > 0.0) {
          gasto = escalar(0.02, 0.34, nubes_sel(vec3f(u * 0.017, v * 0.02, w * 0.02), 4u, s + 9u, modo)) * m.desgaste;
          mancha = escalar(0.12, 0.4, nubes_sel(vec3f(u * 0.023, v * 0.03, 4.0), 3u, s + 14u, modo)) * m.desgaste;
        }
        t.color *= (0.62 + 0.5 * vd.x) * (0.94 + 0.14 * fg.x) * (0.8 + 0.4 * r) * (1.0 - 0.45 * pd.x);
        t.color = mix(t.color, m.otro, 0.4 * gasto + 0.35 * raya) * ((1.0 - 0.4 * mancha) * (1.0 - 0.85 * junta));
        t.aspereza = clamp(t.aspereza + 0.16 * gasto - 0.12 * mancha + 0.1 * pd.x + 0.05 * fg.x, 0.1, 1.0);
      }
    }
    case 2u: {
      var salta = 0.0; var gsalta = vec3f(0.0);
      if (salta_aporta(m.desgaste, canto)) {
        let ns = nubes_grad(q * (30.0 / e), 3u, s + 11u, modo);
        let es = escalar_d(0.3, 0.75, canto * (1.0 + 1.6 * ns.x));
        salta = es.x * m.desgaste;
        gsalta = ns.yzw * (es.y * canto * 1.6 * (30.0 / e) * m.desgaste);
      }
      let rn = ruido_grad(q * 2.2, s + 7u, modo);
      t.alto = 0.006 * rn.x - 0.02 * salta;
      grad = rn.yzw * (0.006 * 2.2) - gsalta * 0.02;
      if (!solo) {
        let tono = nubes_sel(q * (6.0 / e), 3u, s + 1u, modo);
        let huella = nubes_sel(q * (17.0 / e), 3u, s + 4u, modo);
        t.color = mix(t.color * (1.0 + 0.1 * tono), m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.15 * salta, 0.08, 1.0);
      }
    }
    case 3u: {
      let r0 = ruido_grad(vec3f(u * 0.05, v * 5.5, w * 5.5), s, modo);
      let r1 = ruido_grad(vec3f(u * 0.11, v * 13.0, w * 13.0), s + 1u, modo);
      let raya = r0.x * 0.6 + r1.x * 0.4;
      let gu = 0.6 * r0.y * 0.05 + 0.4 * r1.y * 0.11;
      let gv = 0.6 * r0.z * 5.5 + 0.4 * r1.z * 13.0;
      let gw = 0.6 * r0.w * 5.5 + 0.4 * r1.w * 13.0;
      let graya = m.u * gu + m.v * gv + m.w * gw;
      var rayon = 0.0; var gray = vec3f(0.0);
      if (m.desgaste > 0.0) {
        let pe = plano_ejes(m, q, mira); let ab = vec2f(pe.a, pe.b);
        let y0 = rayones_grad(ab, 0.31, e, s + 6u, modo);
        let y1 = rayones_grad(ab, 1.27, e, s + 7u, modo);
        let y2 = rayones_grad(ab, -0.86, e, s + 8u, modo);
        var ym = y0.x; var gam = y0.y; var gbm = y0.z;
        if (y1.x > ym) { ym = y1.x; gam = y1.y; gbm = y1.z; } else if (y1.x == ym && ym > 0.0) { gam = 0.5 * (gam + y1.y); gbm = 0.5 * (gbm + y1.z); }
        if (y2.x > ym) { ym = y2.x; gam = y2.y; gbm = y2.z; } else if (y2.x == ym && ym > 0.0) { gam = 0.5 * (gam + y2.y); gbm = 0.5 * (gbm + y2.z); }
        rayon = ym * m.desgaste;
        gray = (pe.ea * gam + pe.eb * gbm) * m.desgaste;
      }
      t.alto = 0.004 * raya - 0.012 * rayon;
      grad = graya * 0.004 - gray * 0.012;
      if (!solo) {
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.45, nubes_sel(q * (4.0 / e), 4u, s + 3u, modo)) * m.desgaste; }
        let filo = clamp(canto, 0.0, 1.0) * m.desgaste; let rincon = clamp(-canto, 0.0, 1.0) * m.desgaste;
        t.color = mix(mix(t.color * (0.985 + 0.03 * raya), m.otro, 0.08 * huella + 0.6 * rincon), vec3f(0.95), 0.22 * filo + 0.12 * rayon);
        t.aspereza = clamp(t.aspereza + 0.05 * raya + 0.16 * huella + 0.12 * rayon - 0.1 * filo, 0.06, 1.0);
      }
    }
    case 4u, 5u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b;
      let pn = vec3f(a, b, 0.0);
      let gg = nubes_grad(pn * 0.35, 4u, s, modo);
      let grano = gg.x; let ggra = gg.y * 0.35; let ggrb = gg.z * 0.35;
      var ga = 0.0; var gb = 0.0;
      if (m.clase == 5u) {
        let alto = e * 0.32; let fila = entera(b / alto);
        let rx = ruido_grad(vec3f(a * 0.05, b * 0.05, 3.0), s + 8u, modo);
        let ry = ruido_grad(vec3f(a * 0.05, b * 0.05, 7.0), s + 9u, modo);
        let x = a + select(e * 0.5, 0.0, floor(fila * 0.5) * 2.0 == fila) + rx.x * e * 0.012;
        let y = b + ry.x * e * 0.012;
        let dxa = 1.0 + rx.y * 0.05 * e * 0.012; let dxb = rx.z * 0.05 * e * 0.012;
        let dya = ry.y * 0.05 * e * 0.012; let dyb = 1.0 + ry.z * 0.05 * e * 0.012;
        let cual = entera(x / e);
        let r = dado_sel(cual, fila, 2.0, s + 2u, modo);
        let dx = orilla_d(x, e); let dy = orilla_d(y, alto); let vuelta = e * 0.06;
        var cerca = 0.0; var dcx = 0.0; var dcy = 0.0;
        if (dx.x < vuelta && dy.x < vuelta) {
          let ux = vuelta - dx.x; let uy = vuelta - dy.x; let rho = sqrt(ux * ux + uy * uy);
          cerca = vuelta - rho;
          if (rho > 0.0) { dcx = ux / rho; dcy = uy / rho; }
        } else if (dx.x < dy.x) { cerca = dx.x; dcx = 1.0; } else if (dy.x < dx.x) { cerca = dy.x; dcy = 1.0; } else { cerca = dx.x; dcx = 0.5; dcy = 0.5; }
        let dca = dcx * dx.y * dxa + dcy * dy.y * dya;
        let dcb = dcx * dx.y * dxb + dcy * dy.y * dyb;
        let rm = ruido_grad(pn * (7.0 / e), s + 10u, modo);
        let em = escalar_d(0.1, 0.55, rm.x); let km = (0.3 + m.desgaste) * e * 0.045;
        let borde = cerca - em.x * (0.3 + m.desgaste) * e * 0.045 + grano * e * 0.014;
        let dba = dca - em.y * rm.y * (7.0 / e) * km + ggra * e * 0.014;
        let dbb = dcb - em.y * rm.z * (7.0 / e) * km + ggrb * e * 0.014;
        let ej = escalar_d(e * 0.016, e * 0.034, borde); let junta = 1.0 - ej.x;
        let el = escalar_d(e * 0.03, e * 0.085, borde);
        let rp1 = ruido_grad(pn * 0.8, s + 11u, modo); let ep1 = escalar_d(0.4, 0.75, rp1.x);
        var poro = 0.0; var dpoa = 0.0; var dpob = 0.0;
        if (ep1.x > 0.0) {
          let rp2 = ruido_grad(pn * 0.12, s + 16u, modo); let ep2 = escalar_d(-0.2, 0.3, rp2.x);
          poro = ep1.x * ep2.x;
          dpoa = ep1.y * rp1.y * 0.8 * ep2.x + ep1.x * ep2.y * rp2.y * 0.12;
          dpob = ep1.y * rp1.z * 0.8 * ep2.x + ep1.x * ep2.y * rp2.z * 0.12;
        }
        let sx = dado_sel(cual, fila, 5.0, s + 2u, modo) - 0.5;
        let sy = dado_sel(cual, fila, 6.0, s + 2u, modo) - 0.5;
        let ladeo = sx * (x / e - cual - 0.5) + sy * (y / alto - floor(y / alto) - 0.5);
        let dlada = sx * (dxa / e) + sy * (dya / alto);
        let dladb = sx * (dxb / e) + sy * (dyb / alto);
        let cuerpo = 0.02 * grano + 0.045 * (r - 0.5) + 0.035 * ladeo - 0.022 * (1.0 - el.x) - 0.016 * poro;
        let dcua = 0.02 * ggra + 0.035 * dlada + 0.022 * el.y * dba - 0.016 * dpoa;
        let dcub = 0.02 * ggrb + 0.035 * dladb + 0.022 * el.y * dbb - 0.016 * dpob;
        let fj = 0.012 * grano - 0.085;
        t.alto = e * mix(cuerpo, fj, junta);
        ga = e * (dcua * (1.0 - junta) + 0.012 * ggra * junta + (fj - cuerpo) * (-ej.y * dba));
        gb = e * (dcub * (1.0 - junta) + 0.012 * ggrb * junta + (fj - cuerpo) * (-ej.y * dbb));
        if (!solo) {
          let r2 = dado_sel(cual, fila, 4.0, s + 2u, modo);
          let barro = t.color * vec3f(1.0 + 0.16 * (r2 - 0.5), 1.0, 1.0 - 0.3 * (r2 - 0.5)) * ((0.64 + 0.55 * r) * (1.0 + 0.4 * grano) * (1.0 - 0.45 * escalar(0.8, 0.9, r2)) * (1.0 - 0.35 * poro) * (1.0 + 0.15 * (1.0 - el.x)));
          var sal = 0.0;
          if (m.desgaste > 0.0) { sal = escalar(0.12, 0.5, nubes_sel(pn * (2.2 / e), 3u, s + 15u, modo)) * m.desgaste * 0.3; }
          t.color = mix(mix(barro, m.otro, sal), m.otro * (0.9 + 0.35 * grano), junta);
        }
      } else {
        let on = nubes_grad(pn * (1.6 / e), 4u, s + 5u, modo);
        var falta = 0.0; var gfa = 0.0; var gfb = 0.0;
        let kd = escalar(0.0, 0.05, m.desgaste);
        if (kd > 0.0) {
          let nf = nubes_grad(pn * (2.7 / e), 5u, s + 12u, modo);
          let ef = escalar_d(0.16, 0.2, nf.x - 0.24 * (1.0 - m.desgaste));
          falta = ef.x * kd;
          gfa = ef.y * nf.y * (2.7 / e) * kd;
          gfb = ef.y * nf.z * (2.7 / e) * kd;
        }
        if (!solo) { t.color = mix(t.color * (1.0 + 0.1 * grano + 0.16 * on.x), m.otro, falta); }
        t.alto = 0.45 * grano + 0.8 * on.x - 0.9 * falta;
        ga = 0.45 * ggra + 0.8 * on.y * (1.6 / e) - 0.9 * gfa;
        gb = 0.45 * ggrb + 0.8 * on.z * (1.6 / e) - 0.9 * gfb;
      }
      grad = pe.ea * ga + pe.eb * gb;
      if (!solo && m.desgaste > 0.0) { t.color *= 1.0 - 0.35 * escalar(0.0, 0.45, nubes_sel(vec3f(a * 5.0 / e, b * 0.7 / e, 1.0), 4u, s + 13u, modo)) * m.desgaste; }
      t.aspereza = clamp(t.aspereza + 0.08 * grano, 0.3, 1.0);
    }
    case 9u: {
      let dob = nubes_grad(q * (5.0 / e), 4u, s, modo);
      t.alto = 0.5 * dob.x;
      grad = dob.yzw * (0.5 * 5.0 / e);
      if (!solo) {
        let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
        let r = length(ab); let g1 = e * 0.0045;
        let diente = e * (0.3 + 0.028 * clamp(sin(atan2(b, a) * 14.0) * 3.0, -1.0, 1.0));
        var linea = max(renglon(r - diente, g1), max(renglon(r - e * 0.2, g1), renglon(r - e * 0.07, g1)));
        let raya = escalar(-0.2, 0.0, sin((a + b) * 60.0 / e));
        linea = max(linea, 0.7 * raya * max(renglon(a, g1 * 0.6), renglon(b, g1 * 0.6)) * (1.0 - escalar(e * 0.4, e * 0.41, r)));
        linea = max(linea, 0.22 * max(renglon(orilla(a, e * 0.1), g1 * 0.5), renglon(orilla(b, e * 0.1), g1 * 0.5)));
        t.color = mix(t.color * (1.0 + 0.3 * dob.x), m.otro, linea);
      }
    }
    case 10u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b; let hilo = e * 0.02;
      let k = 6.283185307 / hilo;
      let ax = a * 6.283185307 / hilo; let ay = b * 6.283185307 / hilo;
      let sa = sin(ax); let ca = cos(ax); let sb = sin(ay); let cb = cos(ay);
      let cruce = sa * sb;
      let r0 = ruido_grad(vec3f(a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, modo);
      let r1 = ruido_grad(vec3f(a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1u, modo);
      let grueso = r0.x + r1.x;
      t.alto = hilo * (0.16 * cruce + 0.1 * grueso);
      let ga = hilo * (0.16 * ca * k * sb + 0.1 * (r0.y * (0.4 / hilo) + r1.y * (0.05 / hilo)));
      let gb = hilo * (0.16 * sa * cb * k + 0.1 * (r0.z * (0.05 / hilo) + r1.z * (0.4 / hilo)));
      grad = pe.ea * ga + pe.eb * gb;
      if (!solo) {
        let usado = nubes_sel(q * (5.0 / e), 4u, s + 2u, modo);
        let gasto = escalar(0.15, 0.8, canto * 1.2 + usado * 0.9) * m.desgaste;
        t.color = mix(t.color * ((0.86 + 0.14 * cruce) * (1.0 + 0.1 * grueso) * (1.0 + 0.3 * usado)), m.otro, 0.7 * gasto);
        t.aspereza = clamp(t.aspereza + 0.12 * usado + 0.1 * gasto, 0.3, 1.0);
      }
    }
    case 12u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b;
      let k = 6.283185307 / (e * 0.075);
      let fase = a * 6.283185307 / (e * 0.075);
      let onda = sin(fase);
      let r0 = ruido_grad(vec3f(a * 9.0 / e, b * 60.0 / e, 1.0), s, modo);
      let r1 = ruido_grad(vec3f(a * 70.0 / e, b * 14.0 / e, 2.0), s + 1u, modo);
      let fibra = r0.x + 0.6 * r1.x;
      let golpe = nubes_grad(q * (2.6 / e), 4u, s + 2u, modo);
      t.alto = e * (0.0003 * onda + 0.0004 * fibra + 0.009 * golpe.x);
      let ga = e * (0.0003 * cos(fase) * k + 0.0004 * (r0.y * (9.0 / e) + 0.6 * r1.y * (70.0 / e)));
      let gb = e * (0.0004 * (r0.z * (60.0 / e) + 0.6 * r1.z * (14.0 / e)));
      grad = pe.ea * ga + pe.eb * gb + golpe.yzw * (0.009 * 2.6);
      if (!solo) {
        let usado = escalar(0.1, 0.8, canto * 1.3 + golpe.x * 0.8) * m.desgaste;
        var mancha = 0.0;
        if (m.desgaste > 0.0) { mancha = escalar(0.1, 0.45, nubes_sel(q * (1.3 / e), 3u, s + 3u, modo)) * m.desgaste; }
        t.color = mix(t.color * ((1.0 + 0.01 * onda) * (1.0 + 0.07 * fibra) * (1.0 + 0.16 * golpe.x) * (1.0 - 0.22 * mancha)), m.otro, 0.65 * usado);
        t.aspereza = clamp(t.aspereza + 0.06 * fibra, 0.5, 1.0);
      }
    }
    case 13u: {
      let on = nubes_grad(q * (2.2 / e), 3u, s, modo);
      let gon = on.yzw * (2.2 / e);
      let g = q * (9.0 / e) + vec3f(0.3 * on.x);
      let c = vec3f(entera(g.x), entera(g.y), entera(g.z));
      let r = 0.26 * dado_sel(c.x, c.y, c.z, s + 8u, modo) - 0.06;
      var peca = 0.0; var gpeca = vec3f(0.0);
      if (r > 0.02) {
        let en = vec3f(0.3 + 0.4 * dado_sel(c.x, c.y, c.z, s + 5u, modo), 0.3 + 0.4 * dado_sel(c.x, c.y, c.z, s + 6u, modo), 0.3 + 0.4 * dado_sel(c.x, c.y, c.z, s + 7u, modo));
        let diff = g - c - en; let L = length(diff);
        let ep = escalar_d(r * 0.6, r, L);
        peca = 1.0 - ep.x;
        if (L > 0.0 && ep.y != 0.0) {
          let dpg = diff * (-ep.y / L);
          gpeca = dpg * (9.0 / e) + gon * (0.3 * (dpg.x + dpg.y + dpg.z));
        }
      }
      t.alto = e * (0.006 * on.x - 0.0015 * peca);
      grad = (gon * 0.006 - gpeca * 0.0015) * e;
      if (!solo) {
        let barro = escalar(0.2, 0.9, canto + 0.5 * on.x) * m.desgaste;
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.4, nubes_sel(q * (3.0 / e), 4u, s + 2u, modo)) * m.desgaste; }
        t.color = mix(t.color * (1.0 + 0.12 * on.x), m.otro, max(0.55 * peca * m.desgaste, 0.8 * barro));
        t.aspereza = clamp(t.aspereza + 0.12 * huella + 0.3 * barro, 0.04, 1.0);
      }
    }
    @si
    case 7u: {
      let d = q / e;
      let h0 = crateres_grad(d * 1.3, s, modo);
      let h1 = crateres_grad(d * 3.7, s + 10u, modo);
      let h2 = crateres_grad(d * 9.1, s + 20u, modo);
      let hoyo = h0.x + 0.45 * h1.x + 0.2 * h2.x;
      let ghoyo = h0.yzw * 1.3 + h1.yzw * (0.45 * 3.7) + h2.yzw * (0.2 * 9.1);
      let fino = nubes_grad(d * 6.0, 5u, s + 40u, modo);
      t.alto = e * (0.16 * hoyo + 0.03 * fino.x);
      grad = ghoyo * 0.16 + fino.yzw * (0.03 * 6.0);
      t.aspereza = 1.0;
      if (!solo) {
        let mar = escalar(-0.05, 0.2, nubes_sel(d * 0.8, 4u, s + 30u, modo));
        t.color = mix(t.color, m.otro, 0.7 * mar) * clamp(1.0 + 0.5 * fino.x + 0.5 * hoyo, 0.2, 1.6);
      }
    }
    case 8u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b;
      var pa = e; var pb = e * 0.62;
      var ca = entera(a / pa); var cb = entera(b / pb);
      let corte = dado_sel(ca, cb, 3.0, s + 20u, modo);
      if (corte > 0.45) { pa *= 0.5; ca = entera(a / pa) + 5000.0; }
      if (corte > 0.72) { pb *= 0.5; cb = entera(b / pb) + 5000.0; }
      let r = dado_sel(ca, cb, 1.0, s + 21u, modo);
      let grueso = e * 0.012;
      let oa = orilla_d(a, pa); let ob = orilla_d(b, pb);
      var bm = oa.x; var dbma = oa.y; var dbmb = 0.0;
      if (ob.x < oa.x) { bm = ob.x; dbma = 0.0; dbmb = ob.y; } else if (ob.x == oa.x) { dbma = 0.5 * oa.y; dbmb = 0.5 * ob.y; }
      let ej = escalar_d(grueso * 0.4, grueso, bm); let junta = 1.0 - ej.x;
      let rx = oa.x - grueso * 4.0; let ry = ob.x - grueso * 4.0; let rl = length(vec2f(rx, ry));
      let er = escalar_d(grueso * 0.7, grueso * 1.1, rl); let remache = 1.0 - er.x;
      var drema = 0.0; var dremb = 0.0;
      if (rl > 0.0) { drema = -er.y * (rx / rl) * oa.y; dremb = -er.y * (ry / rl) * ob.y; }
      var salta = 0.0; var gsalta = vec3f(0.0);
      if (salta_aporta(m.desgaste, canto)) {
        let ns = nubes_grad(q * (30.0 / e), 3u, s + 11u, modo);
        let es = escalar_d(0.3, 0.75, canto * (1.0 + 1.6 * ns.x));
        salta = es.x * m.desgaste;
        gsalta = ns.yzw * (es.y * canto * 1.6 * (30.0 / e) * m.desgaste);
      }
      let rn = ruido_grad(q * 2.2, s + 7u, modo);
      t.alto = 0.006 * rn.x + grueso * (0.5 * remache - 1.3 * junta + 0.25 * r) - 0.02 * salta;
      let ga = grueso * (0.5 * drema + 1.3 * ej.y * dbma);
      let gb = grueso * (0.5 * dremb + 1.3 * ej.y * dbmb);
      grad = rn.yzw * (0.006 * 2.2) + pe.ea * ga + pe.eb * gb - gsalta * 0.02;
      if (!solo) {
        let tono = nubes_sel(q * (6.0 / e), 3u, s + 1u, modo);
        let huella = nubes_sel(q * (17.0 / e), 3u, s + 4u, modo);
        var mugre = 0.0;
        if (m.desgaste > 0.0) { mugre = escalar(0.0, 0.42, nubes_sel(vec3f(u * 1.3 / e, v * 9.0 / e, w * 9.0 / e), 4u, s + 23u, modo)) * m.desgaste; }
        t.color *= (1.0 + 0.1 * tono) * (0.84 + 0.24 * r);
        if (r > 0.9) { t.color = mix(t.color, m.otro, 0.75); }
        t.color *= (1.0 - 0.75 * junta) * (1.0 - 0.5 * mugre) * (1.0 - 0.25 * remache);
        t.color = mix(t.color, m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.22 * (r - 0.5) + 0.3 * mugre + 0.15 * salta, 0.08, 1.0);
      }
    }
    @fin
    default: { return TocaGrad(t, vec3f(0.0)); }
  }
  if (m.polvo > 0.0 && sube > 0.0 && !solo) {
    let cae = clamp(sube * sube * m.polvo * (0.55 + 0.45 * escalar(-0.25, 0.3, nubes_sel(q * 0.09, 4u, s + 200u, modo)) + 0.5 * clamp(-canto, 0.0, 1.0)), 0.0, 0.9);
    t.color = mix(t.color, vec3f(0.36, 0.33, 0.29), cae);
    t.aspereza = mix(t.aspereza, 0.95, cae);
    t.metal *= 1.0 - cae;
  }
  t.alto *= m.relieve; grad *= m.relieve;
  return TocaGrad(t, grad);
}
);
