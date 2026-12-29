// Derrame de luz, color y paso a 8 bits en la tarjeta. Las mismas cuentas que `pantalla/revelado.blood`.
static const char *const REVELAR = TEXTO(
struct Revelar {
  w: u32, h: u32, fase: u32, modo: u32,
  src_w: u32, src_h: u32, dst_w: u32, dst_h: u32,
  src_off: u32, dst_off: u32, salto: u32, n0: u32,
  inv_n: f32, umbral: f32, fuerza_halo: f32, vineta: f32,
  calor_r: f32, calor_g: f32, calor_b: f32, saturacion: f32,
  oscuro_r: f32, oscuro_g: f32, oscuro_b: f32, contraste: f32,
  claro_r: f32, claro_g: f32, claro_b: f32, pivote: f32,
  grano: f32, semilla_lo: u32, semilla_hi: u32, solo_halo: u32
}
@group(0) @binding(0) var<storage, read> entrada: array<f32>;
@group(0) @binding(6) var<storage, read_write> salida: array<u32>;
@group(0) @binding(7) var<storage, read_write> halo: array<f32>;
@group(0) @binding(8) var<uniform> aj: Revelar;

fn brillo(c: vec3f) -> f32 { return dot(c, vec3f(0.2126, 0.7152, 0.0722)); }
fn suave01(t: f32) -> f32 { return t * t * (3.0 - 2.0 * t); }
fn escalar(a: f32, b: f32, x: f32) -> f32 { return suave01(clamp((x - a) / (b - a), 0.0, 1.0)); }
fn no_finito(x: f32) -> bool { return (bitcast<u32>(x) & 0x7f800000u) == 0x7f800000u; }

// Enteros de 64 bits en dos de 32: coincide con `revolver` y `Azar` en `pantalla/revelado.blood`.
fn suma64(a: vec2u, b: vec2u) -> vec2u {
  let lo = a.x + b.x;
  return vec2u(lo, a.y + b.y + select(0u, 1u, lo < a.x));
}
fn por32(a: u32, b: u32) -> vec2u {
  let al = a & 0xffffu;
  let ah = a >> 16u;
  let bl = b & 0xffffu;
  let bh = b >> 16u;
  let m = ah * bl + ((al * bl) >> 16u);
  let n = al * bh + (m & 0xffffu);
  return vec2u(a * b, ah * bh + (m >> 16u) + (n >> 16u));
}
fn por64(a: vec2u, b: vec2u) -> vec2u {
  let p = por32(a.x, b.x);
  return vec2u(p.x, p.y + a.x * b.y + a.y * b.x);
}
fn corre(a: vec2u, n: u32) -> vec2u { return vec2u((a.x >> n) | (a.y << (32u - n)), a.y >> n); }
fn revolver(x: vec2u) -> vec2u {
  var h = por64(x ^ corre(x, 30u), vec2u(0x1ce4e5b9u, 0xbf58476du));
  h = por64(h ^ corre(h, 27u), vec2u(0x133111ebu, 0x94d049bbu));
  return h ^ corre(h, 31u);
}
fn fraccion(h: vec2u) -> f32 { return f32(h.y >> 8u) * 5.9604644775390625e-8; }

fn leer_luz(x: u32, y: u32) -> vec3f {
  let k = (y * aj.w + x) * select(3u, 13u, aj.modo != 0u);
  let c = vec3f(entrada[k], entrada[k + 1u], entrada[k + 2u]);
  return select(c, c * aj.inv_n, aj.modo != 0u);
}
fn leer_halo(off: u32, w: u32, x: u32, y: u32) -> vec3f {
  let k = off + (y * w + x) * 3u;
  return vec3f(halo[k], halo[k + 1u], halo[k + 2u]);
}
fn poner_halo(off: u32, w: u32, x: u32, y: u32, c: vec3f) {
  let k = off + (y * w + x) * 3u;
  halo[k] = c.x;
  halo[k + 1u] = c.y;
  halo[k + 2u] = c.z;
}
fn umbral_de(c: vec3f) -> vec3f {
  let l = brillo(c);
  if (!(l > aj.umbral)) { return vec3f(0.0); }
  return c * (min(l - aj.umbral, 12.0) / l);
}
fn halo_en(off: u32, cw: u32, ch: u32, u: f32, v: f32) -> vec3f {
  let x = clamp(u * f32(cw) - 0.5, 0.0, f32(cw - 1u));
  let y = clamp(v * f32(ch) - 0.5, 0.0, f32(ch - 1u));
  let i = u32(x);
  let j = u32(y);
  let i1 = min(i + 1u, cw - 1u);
  let j1 = min(j + 1u, ch - 1u);
  let fx = x - f32(i);
  let fy = y - f32(j);
  let a = leer_halo(off, cw, i, j) * (1.0 - fx) + leer_halo(off, cw, i1, j) * fx;
  let b = leer_halo(off, cw, i, j1) * (1.0 - fx) + leer_halo(off, cw, i1, j1) * fx;
  return a * (1.0 - fy) + b * fy;
}
fn pelicula(x: f32) -> f32 {
  if (!(x > 0.0)) { return 0.0; }
  // En altas luces x^4 puede desbordar f32 aunque la película valga casi 1.
  if (x > 1.0) { return 1.0 / (1.0 + aj.pivote * pow(x, -aj.contraste)); }
  let p = pow(x, aj.contraste);
  return p / (p + aj.pivote);
}
// Una resta entre valores HDR casi iguales puede cambiar de signo en f32.
// Si el margen de redondeo es visible tras la curva, pedir el revelado en f64.
fn resta_inestable(x: f32, margen: f32) -> bool {
  if (x < -margen || x > margen * 4096.0) { return false; }
  return pelicula(x + margen) - pelicula(x - margen) > 0.0002;
}
fn a_byte(e: f32) -> u32 {
  let c = clamp(e, 0.0, 1.0);
  let v = floor(c * 16383.0 + 0.5) / 16383.0;
  var s = 0.0;
  if (v <= 0.0031308) { s = 12.92 * v; } else { s = 1.055 * pow(v, 1.0 / 2.4) - 0.055; }
  return u32(clamp(floor(s * 255.0 + 0.5), 0.0, 255.0));
}

@compute @workgroup_size(8, 8)
fn revelar_imagen(@builtin(global_invocation_id) id: vec3u) {
  let x = id.x;
  let y = id.y + aj.salto;
  if (aj.fase == 0u) {
    if (x >= aj.dst_w || y >= aj.dst_h) { return; }
    let x0 = x * 2u;
    let y0 = y * 2u;
    let x1 = min(x0 + 1u, aj.w - 1u);
    let y1 = min(y0 + 1u, aj.h - 1u);
    let s = (umbral_de(leer_luz(x0, y0)) + umbral_de(leer_luz(x1, y0)) + umbral_de(leer_luz(x0, y1)) + umbral_de(leer_luz(x1, y1))) * 0.25;
    poner_halo(aj.dst_off, aj.dst_w, x, y, s);
    return;
  }
  if (aj.fase == 1u) {
    if (x >= aj.dst_w || y >= aj.dst_h) { return; }
    let x0 = x * 2u;
    let y0 = y * 2u;
    let x1 = min(x0 + 1u, aj.src_w - 1u);
    let y1 = min(y0 + 1u, aj.src_h - 1u);
    let s = (leer_halo(aj.src_off, aj.src_w, x0, y0) + leer_halo(aj.src_off, aj.src_w, x1, y0) + leer_halo(aj.src_off, aj.src_w, x0, y1) + leer_halo(aj.src_off, aj.src_w, x1, y1)) * 0.25;
    poner_halo(aj.dst_off, aj.dst_w, x, y, s);
    return;
  }
  if (aj.fase == 2u) {
    if (x >= aj.dst_w || y >= aj.dst_h) { return; }
    let u = (f32(x) + 0.5) / f32(aj.dst_w);
    let v = (f32(y) + 0.5) / f32(aj.dst_h);
    let dx = 0.5 / f32(aj.src_w);
    let dy = 0.5 / f32(aj.src_h);
    let otra = (halo_en(aj.src_off, aj.src_w, aj.src_h, u - dx, v - dy) + halo_en(aj.src_off, aj.src_w, aj.src_h, u + dx, v - dy) + halo_en(aj.src_off, aj.src_w, aj.src_h, u - dx, v + dy) + halo_en(aj.src_off, aj.src_w, aj.src_h, u + dx, v + dy)) * 0.25;
    let actual = leer_halo(aj.dst_off, aj.dst_w, x, y);
    poner_halo(aj.dst_off, aj.dst_w, x, y, actual * 0.45 + otra * 0.75);
    return;
  }
  if (x >= aj.w || y >= aj.h) { return; }
  if (aj.fase == 5u) {
    let c = leer_luz(x, y);
    poner_halo(0u, aj.w, x, y, c);
    return;
  }
  let idx = y * aj.w + x;
  var c = vec3f(0.0);
  if (aj.solo_halo != 0u) {
    let u = (f32(x) + 0.5) / f32(aj.w);
    let v = (f32(y) + 0.5) / f32(aj.h);
    c = halo_en(aj.src_off, aj.src_w, aj.src_h, u, v) * aj.fuerza_halo;
  } else {
    c = leer_luz(x, y);
    if (no_finito(c.x) || no_finito(c.y) || no_finito(c.z)) { salida[idx] = 0u; return; }
    if (aj.fuerza_halo > 0.0) {
      let u = (f32(x) + 0.5) / f32(aj.w);
      let v = (f32(y) + 0.5) / f32(aj.h);
      c += halo_en(aj.src_off, aj.src_w, aj.src_h, u, v) * aj.fuerza_halo;
    }
  }
  if (no_finito(c.x) || no_finito(c.y) || no_finito(c.z)) { salida[idx] = 0u; return; }
  c = c * vec3f(aj.calor_r, aj.calor_g, aj.calor_b);
  let dx = (f32(x) + 0.5) / f32(aj.w) * 2.0 - 1.0;
  let dy = (f32(y) + 0.5) / f32(aj.h) * 2.0 - 1.0;
  let r2 = (dx * dx + dy * dy * 0.7) / 1.7;
  c = c * (1.0 - aj.vineta * escalar(0.12, 1.05, r2));
  let l = brillo(c);
  let oscuro = vec3f(aj.oscuro_r, aj.oscuro_g, aj.oscuro_b);
  let claro = vec3f(aj.claro_r, aj.claro_g, aj.claro_b);
  let mezcla = escalar(0.0, 0.6, l / (l + 0.4));
  c = c * (oscuro * (1.0 - mezcla) + claro * mezcla);
  // Evitar la pérdida de un canal tenue al restar y volver a sumar una luminancia HDR.
  c = c * aj.saturacion + vec3f(l * (1.0 - aj.saturacion));
  if (no_finito(c.x) || no_finito(c.y) || no_finito(c.z)) { salida[idx] = 0x01000000u; return; }
  if (aj.saturacion > 1.0 && l > 0.0) {
    let margen = l * aj.saturacion * 0.000002;
    if (resta_inestable(c.x, margen) || resta_inestable(c.y, margen) || resta_inestable(c.z, margen)) {
      salida[idx] = 0x01000000u;
      return;
    }
  }
  let vr = pelicula(c.x);
  let vg = pelicula(c.y);
  let vb = pelicula(c.z);
  var az = revolver(vec2u(idx ^ aj.semilla_lo, aj.semilla_hi));
  az = suma64(az, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let u0 = fraccion(revolver(az));
  az = suma64(az, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let u1 = fraccion(revolver(az));
  az = suma64(az, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let u2 = fraccion(revolver(az));
  let gris = brillo(vec3f(vr, vg, vb));
  let punto = (u0 + u1 + u2 - 1.5) * aj.grano * 0.35 * sqrt(max(gris * (1.0 - gris), 0.0));
  az = suma64(az, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let d0 = fraccion(revolver(az));
  az = suma64(az, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let d1 = fraccion(revolver(az));
  az = suma64(az, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let d2 = fraccion(revolver(az));
  let sr = sqrt(max(vr, 0.0));
  let sg = sqrt(max(vg, 0.0));
  let sb = sqrt(max(vb, 0.0));
  let r8 = a_byte(vr + punto * sr + (d0 - 0.5) * 0.0006 * sr);
  let g8 = a_byte(vg + punto * sg + (d1 - 0.5) * 0.0006 * sg);
  let b8 = a_byte(vb + punto * sb + (d2 - 0.5) * 0.0006 * sb);
  salida[idx] = r8 | (g8 << 8u) | (b8 << 16u) | (255u << 24u);
}
);
