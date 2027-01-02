// Materiales con historia: las mismas cuentas que el paquete `procesos`. Medidas en mm y en los ejes de la pieza.
static const char *const PROCESOS = TEXTO(
// `tipo`, en el orden de `procesos.Tipo`: 0 torneado, 1 fresado, 2 lijado, 3 fundido, 4 veta, 5 pintura, 6 anodizado, 7 orilla, 8 raya, 9 golpe,
// 10 roce, 11 óxido, 12 polvo, 13 grasa y 14 huella. `sal` ya trae la semilla de la receta.
struct Paso { eje: vec3f, tipo: u32, tinta: vec3f, ancho: f32, fuerza: f32, profundidad: f32, sal: u32 }
struct Lugar { p: vec3f, saliente: f32, n: vec3f, hundido: f32, arriba: vec3f, dibujo: u32, huella: f32, pixel: f32 }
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
fn golpe_marca(q: vec3f, s: u32, banco: bool) -> f32 {
  let limite = select(0.16, 0.09, banco);
  if (suerte_proceso(q, s ^ 91u) >= limite) { return 0.0; }
  let k = suerte_proceso(q, s);
  let a = 0.11 + 0.19 * k;
  let b = a * (0.23 + 0.34 * suerte_proceso(q, s ^ 17u));
  let giro = 3.14159265 * suerte_proceso(q, s ^ 23u);
  let margen = 0.49 - a;
  let x = q.x - floor(q.x) - 0.5 - margen * (2.0 * suerte_proceso(q, s ^ 57u) - 1.0);
  let y = q.y - floor(q.y) - 0.5 - margen * (2.0 * suerte_proceso(q, s ^ 31u) - 1.0);
  let z = q.z - floor(q.z) - 0.5;
  let u = (x * cos(giro) + y * sin(giro)) / a;
  let v = (y * cos(giro) - x * sin(giro)) / b;
  let d = max(abs(u) + 0.45 * abs(v), abs(v) + 0.27 * u);
  return curva((1.0 - d - 4.0 * z * z) * 2.5) * (0.65 + 0.35 * k);
}

fn tangente(n: vec3f, eje: vec3f) -> vec3f {
  let t = eje - n * dot(eje, n);
  if (length(t) > 0.00001) { return normalize(t); }
  if (abs(n.z) < 0.9) { return normalize(cross(n, vec3f(0.0, 0.0, 1.0))); }
  return normalize(cross(n, vec3f(0.0, 1.0, 0.0)));
}
// Los aros viven en los ejes de la pieza, no en el plano de la cara.
fn veta_banco(l: Lugar, paso: Paso, s: u32) -> f32 {
  let eje = normalize(paso.eje);
  let guia = select(vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, 1.0), abs(eje.z) < 0.9);
  let lado = normalize(cross(guia, eje));
  let u = dot(l.p, eje);
  let v = dot(l.p, lado) + u * 0.014;
  let w = dot(l.p, cross(eje, lado)) - u * 0.021;
  let a = paso.ancho;
  let curva_eje = campo(vec3f(u * 0.008, v * 0.04, w * 0.04), s) - 0.5;
  let y = v + a * (2.3 + 0.7 * curva_eje);
  let z = w + a * (4.7 - 0.8 * curva_eje);
  let fase = sqrt(y * y + z * z) / a;
  let i = floor(fase);
  let x = fase - i;
  let izq = 0.32 * suerte_proceso(vec3f(i, 1.0, 0.0), s);
  let der = 0.32 * suerte_proceso(vec3f(i + 1.0, 1.0, 0.0), s);
  var aro = i;
  var t = (x - izq) / (1.0 + der - izq);
  if (x < izq) {
    aro -= 1.0;
    let previo = 0.32 * suerte_proceso(vec3f(aro, 1.0, 0.0), s);
    t = (x + 1.0 - previo) / (1.0 + izq - previo);
  }
  let tono = 0.48 + 0.52 * suerte_proceso(vec3f(aro, 2.0, 0.0), s);
  let veta = curva((t - 0.18) / 0.72) * curva((1.0 - t) / 0.075) * tono;
  let vf = 1.0 - curva((l.huella * 6.67 - 0.5) / 0.6);
  let vp = 1.0 - curva((l.huella * 4.2 - 0.5) / 0.6);
  var fibra = 0.0;
  var poro = 0.0;
  let vv = v + 0.45 * curva_eje;
  if (vf > 0.0) { fibra = vf * (campo(vec3f(u * 0.32, vv * 6.67, w * 6.67), s ^ 67u) - 0.5); }
  if (vp > 0.0) { poro = vp * curva((campo(vec3f(u * 0.12, vv * 4.2, w * 4.2), s ^ 73u) - 0.68) / 0.2); }
  return clamp(0.2 + 0.62 * veta + 0.40 * fibra + 0.3 * poro, 0.0, 1.0);
}

fn intensidad(l: Lugar, paso: Paso) -> f32 {
  let tipo = paso.tipo; let s = paso.sal;
  if (tipo == 4u && l.dibujo == 1u) { return veta_banco(l, paso, s); }
  let q = l.p / paso.ancho; let n = l.n;
  let u = tangente(n, paso.eje);
  let x = dot(q, u); let y = dot(q, cross(n, u)); let z = dot(q, n);
  if (tipo == 8u || tipo == 9u || tipo == 14u) {
    var largo = 2.5; var escala = 1.0;
    if (tipo == 8u) { largo = 105.0; }
    if (tipo == 14u) { escala = 45.0; }
    let fase = vec3f(suerte_proceso(vec3f(1.0, 0.0, 0.0), s), suerte_proceso(vec3f(0.0, 1.0, 0.0), s), suerte_proceso(vec3f(0.0, 0.0, 1.0), s));
    let donde = vec3f(x / largo, y / 4.0, z / 3.0) / escala + fase;
    if (tipo == 9u && l.dibujo != 0u) {
      let centro = vec3f(x / largo, y / 4.0, z / 3.0);
      let oblicua = vec3f(centro.x + 0.23 * centro.y, centro.y - 0.17 * centro.x, centro.z + 0.07 * centro.x + 0.11 * centro.y);
      return golpe_marca(oblicua + fase, s, l.dibujo == 1u);
    }
    if (tipo == 8u) { if (suerte_proceso(donde, s ^ 91u) > select(0.09, 0.35, l.dibujo == 0u)) { return 0.0; } }
    return marca(donde, s, tipo == 14u);
  }
  var sitio = q;
  if (tipo == 2u) { sitio = vec3f(x * 0.035, y, z); }
  let h = campo(sitio, s);
  if (tipo == 3u) { return curva((h - 0.55) * 2.5); }
  if (tipo == 7u && l.dibujo == 2u) { return clamp(l.saliente * (0.65 + 1.45 * h), 0.0, 1.0); }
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
fn dosis(l: Lugar, paso: Paso) -> f32 {
  if (paso.tipo != 5u && paso.tipo != 6u && paso.ancho <= 0.0) { return 0.0; }
  var f = clamp(paso.fuerza, 0.0, 1.0);
  if (l.pixel > 0.0 && paso.tipo != 5u && paso.tipo != 6u) { f *= curva(2.0 - 4.0 * l.pixel / paso.ancho); }
  if (l.dibujo == 2u && (paso.tipo == 8u || paso.tipo == 9u)) { f *= curva((f - 0.56) / 0.31); }
  return f;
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
  let f = dosis(l, paso); let tipo = paso.tipo;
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
