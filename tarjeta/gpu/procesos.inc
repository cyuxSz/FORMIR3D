// Materiales con historia: las mismas cuentas que el paquete `procesos`. Medidas en mm y en los ejes de la pieza.
static const char *const PROCESOS = TEXTO(
// `tipo`, en el orden de `procesos.Tipo`: 0 torneado, 1 fresado, 2 lijado, 3 fundido, 4 veta, 5 pintura, 6 anodizado, 7 orilla, 8 raya, 9 golpe,
// 10 roce, 11 óxido, 12 polvo, 13 grasa y 14 huella. `sal` ya trae la semilla de la receta.
struct Paso { eje: vec3f, tipo: u32, tinta: vec3f, ancho: f32, fuerza: f32, profundidad: f32, sal: u32 }
struct Lugar { p: vec3f, saliente: f32, n: vec3f, hundido: f32, arriba: vec3f }
// `capa`: 0 base, 1 imprimación, 2 pintura, 3 anodizado, 4 óxido.
struct Estado { base: Toca, visible: Toca, altura: f32, cubierta: f32, fondo: f32, capa: u32 }

fn curva(x: f32) -> f32 { return suave01(clamp(x, 0.0, 1.0)); }
fn limitar(t: Toca) -> Toca { return Toca(clamp(t.color, vec3f(0.0), vec3f(1.0)), clamp(t.metal, 0.0, 1.0), clamp(t.aspereza, 0.04, 1.0), 0.0); }
fn mezclar(a: Toca, color: vec3f, metal: f32, aspereza: f32, peso: f32) -> Toca {
  let t = clamp(peso, 0.0, 1.0);
  return limitar(Toca(mix(a.color, color, t), mix(a.metal, metal, t), mix(a.aspereza, aspereza, t), 0.0));
}
fn indice(x: f32) -> vec2u { return vec2u(u32(clamp(floor(x), -8388608.0, 8388607.0) + 8388608.0) + 991611392u, 0u); }
fn suerte_proceso(p: vec3f, s: u32) -> f32 {
  let a = por64(indice(p.x), vec2u(0x6659fd93u, 0xd6e8feb8u)) ^ vec2u(s, @amplio base_sal.y @normal 0u @finA );
  let b = por64(indice(p.y), vec2u(0x78bd642fu, 0xa0761d64u)) ^ corre(a, 29u) ^ a;
  let c = por64(indice(p.z) ^ b, vec2u(0xa0b428dbu, 0xe7037ed1u));
  return fraccion(por64(c ^ vec2u(c.y, 0u), vec2u(0x6659fd93u, 0xd6e8feb8u)));
}
fn campo(q: vec3f, s: u32) -> f32 {
  let c = floor(q); let f = q - c; let t = f * f * (3.0 - 2.0 * f);
  var r = 0.0;
  for (var i = 0u; i < 8u; i++) {
    let lado = vec3f(f32(i % 2u), f32((i / 2u) % 2u), f32(i / 4u));
    let peso = mix(1.0 - t, t, lado);
    r += peso.x * peso.y * peso.z * suerte_proceso(c + lado, s);
  }
  return r;
}
// Una marca por celda, con extremos dentro de ella.
fn marca(q: vec3f, s: u32, huella: bool) -> f32 {
  let k = suerte_proceso(q, s); let f = q - floor(q);
  let x = f.x - 0.5 - (0.31 - 0.30 * k) * (2.0 * suerte_proceso(q, s ^ 57u) - 1.0);
  let y = f.y - 0.25 - 0.5 * suerte_proceso(q, s ^ 31u);
  let z = f.z - 0.5;
  let u = x / (0.18 + 0.30 * k); let v = (y + (k - 0.5) * x * 0.32) / 0.16;
  let m = curva(1.0 - (u * u + v * v + z * z * 4.0)) * (0.35 + 0.65 * k);
  if (huella) { return m * (0.5 + 0.5 * sin(67.0 * (v + 0.45 * u * u))); }
  return m;
}
fn tangente(n: vec3f, eje: vec3f) -> vec3f {
  let t = eje - n * dot(eje, n);
  if (length(t) > 0.00001) { return normalize(t); }
  if (abs(n.z) < 0.9) { return normalize(cross(n, vec3f(0.0, 0.0, 1.0))); }
  return normalize(cross(n, vec3f(0.0, 1.0, 0.0)));
}
fn intensidad(l: Lugar, paso: Paso) -> f32 {
  let tipo = paso.tipo; let s = paso.sal;
  let q = l.p / paso.ancho; let n = l.n;
  let u = tangente(n, paso.eje);
  let x = dot(q, u); let y = dot(q, cross(n, u)); let z = dot(q, n);
  if (tipo == 8u || tipo == 9u || tipo == 14u) {
    var largo = 2.5; var escala = 1.0;
    if (tipo == 8u) { largo = 105.0; }
    if (tipo == 14u) { escala = 45.0; }
    let fase = vec3f(suerte_proceso(vec3f(1.0, 0.0, 0.0), s), suerte_proceso(vec3f(0.0, 1.0, 0.0), s), suerte_proceso(vec3f(0.0, 0.0, 1.0), s));
    let donde = vec3f(x / largo, y / 4.0, z / 3.0) / escala + fase;
    if (tipo == 8u) { if (suerte_proceso(donde, s ^ 91u) > 0.35) { return 0.0; } }
    return marca(donde, s, tipo == 14u);
  }
  var sitio = q;
  if (tipo == 2u) { sitio = vec3f(x * 0.035, y, z); }
  let h = campo(sitio, s);
  if (tipo == 3u) { return curva((h - 0.55) * 2.5); }
  if (tipo == 7u) { return l.saliente * (0.3 + 0.7 * h); }
  if (tipo == 12u) { return clamp(dot(n, l.arriba), 0.0, 1.0) * (0.25 + 0.75 * l.hundido) * (0.6 + 0.4 * h); }
  if (tipo == 10u) { return (0.4 + 0.6 * l.saliente) * h; }
  if (tipo <= 4u && tipo != 2u) {
    let eje = normalize(paso.eje);
    let axial = dot(q, eje); let radio = length(q - eje * axial);
    var fase = axial + radio;
    if (tipo == 1u) { fase = y + 0.85 * sin(x * 0.62); }
    if (tipo == 4u) { fase = radio + 0.8 * campo(q * 0.13, s); }
    let vuelta = fase + 0.14 * h;
    return (0.65 + 0.35 * h) * (0.5 + 0.5 * sin(6.28318530718 * (vuelta - floor(vuelta))));
  }
  return h;
}

fn desnudo(e: Estado) -> bool { return e.capa == 0u && e.base.metal > 0.5; }
fn dosis(paso: Paso) -> f32 {
  if (paso.tipo != 5u && paso.tipo != 6u && paso.ancho <= 0.0) { return 0.0; }
  return clamp(paso.fuerza, 0.0, 1.0);
}
// Un recubrimiento sustituye al anterior.
fn cubrir(e: Estado, paso: Paso, f: f32) -> Estado {
  let d = max(0.0, paso.profundidad) * f;
  if (d == 0.0) { return e; }
  var r = e;
  if (e.capa == 0u) { r.base = e.visible; }
  r.altura += d - e.cubierta - e.fondo;
  r.fondo = d * 0.25; r.cubierta = d - r.fondo; r.capa = 2u;
  var metal = 0.0;
  if (paso.tipo == 6u) { r.capa = 3u; metal = 0.65; }
  r.visible = mezclar(r.base, paso.tinta, metal, 0.38, f);
  return r;
}
fn quitar(e: Estado, d: f32) -> Estado {
  var r = e;
  r.altura -= d;
  r.cubierta = max(0.0, e.cubierta - d);
  r.fondo = max(0.0, e.fondo - max(0.0, d - e.cubierta));
  if (r.cubierta > 0.0) { return r; }
  if (r.fondo > 0.0) { r.capa = 1u; r.visible = Toca(vec3f(0.32, 0.19, 0.12), 0.0, 0.69, 0.0); }
  else if (e.capa != 0u) { r.capa = 0u; r.visible = e.base; }
  return r;
}
// `aporte` es el óxido que escurre desde arriba, de 0 a 1.
fn aplicar(e: Estado, l: Lugar, paso: Paso, aporte: f32) -> Estado {
  let f = dosis(paso); let tipo = paso.tipo;
  if (f == 0.0) { return e; }
  if (tipo == 5u || tipo == 6u) { return cubrir(e, paso, f); }
  if (tipo == 11u && !desnudo(e)) { return e; }
  if (tipo == 12u && dot(l.n, l.arriba) <= 0.0) { return e; }
  let h = intensidad(l, paso);
  var m = f * h;
  if (tipo == 11u) { m = f * clamp(curva((h - 0.42) * 2.0) + clamp(aporte, 0.0, 1.0), 0.0, 1.0); }
  if (m == 0.0) { return e; }
  let d = m * max(0.0, paso.profundidad);
  var r = e;
  if (tipo == 11u || tipo == 12u) {
    r.altura += d;
    r.visible = mezclar(e.visible, paso.tinta, 0.0, 0.91, m);
    if (tipo == 11u) { r.capa = 4u; r.cubierta = d; }
    return r;
  }
  if (tipo == 13u || tipo == 14u) { r.altura += d; } else { r = quitar(r, d); }
  let b = r.visible;
  if (tipo == 10u || tipo == 13u || tipo == 14u) { r.visible = mezclar(b, b.color * 0.96, b.metal, 0.08, m); return r; }
  var tono = 0.86; var rugosa = 0.57;
  if (tipo == 4u) { tono = 0.38; }
  if (tipo == 3u) { rugosa = 0.94; }
  r.visible = mezclar(b, b.color * tono, b.metal, rugosa, m);
  if (r.capa == 0u) { r.base = r.visible; }
  return r;
}
);
