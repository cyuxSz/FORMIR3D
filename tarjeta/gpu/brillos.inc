// Las cuentas del paquete `brillos`: metal cepillado, raso, pelusa y cera. Z es la normal y X sigue el hilo.
static const char *const BRILLOS = TEXTO(
const VUELTA: f32 = 6.283185307179586;
// `anchos` son las asperezas del hilo al cuadrado. `barniz` en negativo es sin capa. `con` es qué parte de la luz lo sigue.
struct Lustre { x: vec3f, con: f32, y: vec3f, parte: f32, f0: vec3f, pelo: f32, color: vec3f, barniz: f32, tono: vec3f, espejo: u32, anchos: vec2f, justa: u32 }
struct Rebote { luz: vec3f, seguido: f32 }
fn sin_lustre() -> Lustre { return Lustre(vec3f(0.0), 0.0, vec3f(0.0), 0.0, vec3f(0.0), 0.0, vec3f(0.0), -1.0, vec3f(0.0), 0u, vec2f(1.0), 0u); }
fn quinta(c: f32) -> f32 { let t = 1.0 - clamp(c, 0.0, 1.0); return t * t * t * t * t; }
fn rasante(z: f32) -> f32 { let s = max(0.0, 1.0 - z * z); return s * s * s; }
fn anchos_de(x: f32, y: f32) -> vec2f { let a = max(0.045, x); let b = max(0.045, y); return vec2f(a * a, b * b); }

fn estirar(a: vec2f, v: vec3f) -> vec3f { return vec3f(a.x * v.x, a.y * v.y, v.z); }
fn caras_vistas(a: vec2f, v: vec3f) -> f32 { return 2.0 / (v.z + length(estirar(a, v))); }
fn caras_reparto(a: vec2f, h: vec3f) -> f32 {
  let x = h.x / a.x; let y = h.y / a.y;
  let q = x * x + y * y + h.z * h.z;
  return 1.0 / (a.x * a.y * q * q);
}
fn caras_manda(a: vec2f, f0: vec3f, v: vec3f, l: vec3f) -> Rebote {
  let h = normalize(v + l);
  let visto = caras_vistas(a, v) * 0.25;
  let directo = caras_reparto(a, h) * visto;
  let f = f0 + (1.0 - f0) * quinta(dot(v, h));
  var seguido = directo;
  if (v.z > l.z) { seguido += caras_reparto(a, normalize(v + vec3f(l.x, l.y, -l.z))) * visto; }
  return Rebote(f * (directo * caras_vistas(a, l) * l.z), seguido);
}
fn caras_rumbo(a: vec2f, v: vec3f, p: vec2f) -> vec3f {
  let e = normalize(estirar(a, v));
  let z = 1.0 - p.x * (1.0 + e.z);
  let r = sqrt(max(0.0, 1.0 - z * z)); let g = VUELTA * p.y;
  let h = normalize(estirar(a, vec3f(e.x + r * cos(g), e.y + r * sin(g), max(0.0, e.z + z))));
  let l = h * (2.0 * dot(v, h)) - v;
  return vec3f(l.x, l.y, abs(l.z));
}

fn fondo_manda(b: Lustre, v: vec3f, l: vec3f) -> Rebote {
  if (b.parte == 1.0) { return caras_manda(b.anchos, b.f0, v, l); }
  let mate = (1.0 - b.parte) * l.z;
  var luz = b.color * mate; var seguido = mate;
  if (b.pelo > 0.0) {
    let tapa = b.pelo * max(b.tono.x, max(b.tono.y, b.tono.z));
    let fibra = b.pelo * 4.0 * rasante(l.z) * l.z;
    luz = luz * ((1.0 - tapa * rasante(v.z)) * (1.0 - tapa * rasante(l.z))) + b.tono * (fibra * rasante(v.z));
    seguido = mate * (1.0 - 0.5 * b.pelo) + 0.5 * fibra;
  }
  if (b.parte > 0.0) {
    let m = caras_manda(b.anchos, b.f0, v, l);
    luz += m.luz * b.parte; seguido += b.parte * m.seguido;
  }
  return Rebote(luz, seguido);
}
// Con barniz, una capa transparente encima: refleja 4 % de frente y se prueba una de cada cuatro veces.
fn lustre_manda(b: Lustre, v: vec3f, l: vec3f) -> Rebote {
  if (v.z <= 0.0 || l.z < 0.0) { return Rebote(vec3f(0.0), 0.0); }
  let abajo = fondo_manda(b, v, l);
  if (b.barniz < 0.0) { return abajo; }
  let arriba = caras_manda(anchos_de(b.barniz, b.barniz), vec3f(1.0), v, l);
  if (b.justa != 0u) {
    let a = anchos_de(b.barniz, b.barniz).x; let ev = vuelta_ggx(a, v.z, 0u); let el = vuelta_ggx(a, l.z, 0u);
    let pasa = clamp(1.0 - max(0.04 * ev.x + ev.y, 0.04 * el.x + el.y), 0.0, 1.0);
    return Rebote(arriba.luz * (0.04 + 0.96 * quinta(dot(v, normalize(v + l)))) + abajo.luz * pasa, 0.25 * arriba.seguido + 0.75 * abajo.seguido);
  }
  let fv = 0.04 + 0.96 * quinta(v.z); let fl = 0.04 + 0.96 * quinta(l.z);
  return Rebote(arriba.luz * min(fv, fl) + abajo.luz * ((1.0 - fv) * (1.0 - fl)), 0.25 * arriba.seguido + 0.75 * abajo.seguido);
}
fn lustre_rumbo(b: Lustre, v: vec3f, capa: f32, tipo: f32, p: vec2f) -> vec3f {
  if (b.barniz >= 0.0 && capa < 0.25) { return caras_rumbo(anchos_de(b.barniz, b.barniz), v, p); }
  if (tipo < b.parte) { return caras_rumbo(b.anchos, v, p); }
  var r2 = p.x;
  if (tipo < b.parte + 0.5 * b.pelo) { r2 = sqrt(sqrt(1.0 - max(p.x, 1.0e-7))); }
  let r = sqrt(r2); let g = VUELTA * p.y;
  return vec3f(r * cos(g), r * sin(g), sqrt(max(1.0 - r2, 0.0)));
}

// Cuánto camina la luz dentro de la cera: sale en `punto`, sobre el plano de la cara.
struct Camina { luz: vec3f, densidad: f32, punto: vec2f }
fn campana(r2: f32, d: f32) -> f32 { return exp(-r2 / (d * d)) / (0.5 * VUELTA * d * d); }
fn cera_camina(color: vec3f, alcance: vec3f, canal: f32, p: vec2f) -> Camina {
  let a = max(alcance, vec3f(0.000001));
  var escala = a.z;
  if (canal < 0.3333333333333333) { escala = a.x; } else if (canal < 0.6666666666666666) { escala = a.y; }
  let r = escala * sqrt(-log(max(1.0 - p.x, 1.0e-16))); let g = VUELTA * p.y;
  let c = vec3f(campana(r * r, a.x), campana(r * r, a.y), campana(r * r, a.z));
  return Camina(c * clamp(color, vec3f(0.0), vec3f(1.0)), (c.x + c.y + c.z) / 3.0, vec2f(r * cos(g), r * sin(g)));
}
);
