// Las recetas escritas como texto: las mismas cuentas que `receta_en` en `pantalla/receta.blood`. Lo incluye `camino.inc` con IMAGEN.
// `grafo_plano` en `pantalla/tarjeta.blood` guarda un paso por registro: en `clase` van operador, modo, capas, destino y lugar de entrada;
// en u y escala lo fijo de las cuatro entradas; en v y polvo su ganancia; en n0 de dónde salen; en w, otro, relieve y desgaste sus medidas.
TEXTO(
var<private> rc: array<vec4f, 24>;
// La clave entera de cada celda no cabe en un decimal: va aparte.
var<private> rc_clave: array<u32, 24>;
fn rc_canal(ref_: u32) -> vec4f {
  let v = rc[ref_ & 31u]; let c = ref_ >> 5u;
  if (c == 0u) { return v; }
  if (c == 1u) { return vec4f(v.x); }
  if (c == 2u) { return vec4f(v.y); }
  if (c == 3u) { return vec4f(v.z); }
  return vec4f(v.w);
}
fn rc_entra(fijo: f32, gana: f32, ref_: u32) -> vec4f {
  if (gana == 0.0) { return vec4f(fijo); }
  return rc_canal(ref_ & 255u) * gana + vec4f(fijo);
}
// Lo que se borró de cada paso por no caber en el punto, y lo que cambia cada uno hacia los dos ejes de la cara.
var<private> rc_varia: array<f32, 24>;
var<private> rc_da: array<vec4f, 24>;
var<private> rc_db: array<vec4f, 24>;
var<private> rc_cae: vec2f;
fn rc_cambia(gana: f32, ref_: u32, hacia_b: bool) -> vec4f {
  if (gana == 0.0) { return vec4f(0.0); }
  let k = ref_ & 31u; var v = rc_da[k]; if (hacia_b) { v = rc_db[k]; }
  let c = (ref_ >> 5u) & 7u;
  if (c == 1u) { v = vec4f(v.x); } else if (c == 2u) { v = vec4f(v.y); } else if (c == 3u) { v = vec4f(v.z); } else if (c == 4u) { v = vec4f(v.w); }
  return v * gana;
}
fn rc_paso(o: Hecha, hacia_b: bool, p0: vec4f, p1: vec4f, p2: vec4f, g: vec3f, peso: f32, sale: vec4f) -> vec4f {
  let op = o.clase & 15u; let en = (o.clase >> 20u) & 31u;
  var p = rc_da[en]; if (hacia_b) { p = rc_db[en]; }
  let c0 = rc_cambia(o.v.x, o.n0, hacia_b); let c1 = rc_cambia(o.v.y, o.n0 >> 8u, hacia_b); let c2 = rc_cambia(o.v.z, o.n0 >> 16u, hacia_b);
  var c = vec4f(0.0);
  if (op == 1u || op == 3u) { c = vec4f(dot(p.xyz, g)); }
  else if (op == 2u) { c = vec4f(p.x * g.x + p.y * g.y, p.x / o.w.x, p.y / o.w.y, 0.0); }
  else if (op == 4u) { c = p0 * c0.x + c1 * p1 + c2 * p2; }
  else if (op == 5u) { c = c0 * p0 + c1 * p1 + c2 * p2; }
  else { c = vec4f((p.x * o.otro.x - p.y * o.otro.y) * o.w.x + c0.x, (p.x * o.otro.y + p.y * o.otro.x) * o.w.y + c1.x, p.z * o.w.z + c2.x, 0.0); }
  return c * peso + sale * rc_cambia(o.polvo, o.n0 >> 24u, hacia_b).x;
}
fn rc_uno(a: f32, b: f32) -> f32 { return select(0.0, 1.0, a == b); }
// Lo que sobra de dividir, siempre desde 0.
// De lejos `mod` baja el dibujo a la media; es una aproximación aceptada.
fn rc_residuo(a: f32, b: f32) -> f32 { if (b == 0.0) { return 0.0; } return a - b * floor(a / b); }
fn rc_var(gana: f32, ref_: u32) -> f32 { return gana * gana * rc_varia[ref_ & 31u]; }
fn rc_junta(ga: f32, ra: u32, gb: f32, rb: u32) -> f32 { if ((ra & 255u) != (rb & 255u)) { return 0.0; } return ga * gb * rc_varia[ra & 31u]; }
// Alto de la campana y cuánto de ella queda antes de `x`.
fn rc_campana(x: f32) -> vec2f {
  let f = 0.3989422804 * exp(-0.5 * x * x); let t = 1.0 / (1.0 + 0.2316419 * abs(x));
  let cola = f * t * (0.31938153 + t * (-0.356563782 + t * (1.781477937 + t * (-1.821255978 + t * 1.330274429))));
  return vec2f(f, select(cola, 1.0 - cola, x > 0.0));
}
// Media, varianza y cuesta de una rampa de 0 a 1; media, varianza y qué parte gana el primero del mayor de dos.
fn rc_rampa(m: f32, s: f32, suave: bool) -> vec3f {
  if (m + 5.0 * s < 0.0) { return vec3f(0.0); }
  if (m - 5.0 * s > 1.0) { return vec3f(1.0, 0.0, 0.0); }
  let a = rc_campana(-m / s); let b = rc_campana((1.0 - m) / s); let m0 = b.y - a.y; let pasa = 1.0 - b.y;
  if (s > 6.0) { let media = pasa + 0.5 * m0; return vec3f(media, max(pasa + m0 / 3.0 - media * media, 0.0), m0); }
  let m1 = m * m0 - s * (b.x - a.x); let m2 = m * m1 + s * s * m0 - s * b.x; let m3 = m * m2 + 2.0 * s * s * m1 - s * b.x;
  let recta = pasa + m1;
  return vec3f(clamp(select(recta, pasa + 3.0 * m2 - 2.0 * m3, suave), 0.0, 1.0), max(pasa + m2 - recta * recta, 0.0), select(m0, 6.0 * (m1 - m2), suave));
}
fn rc_mayor(a: f32, b: f32, va: f32, vb: f32, t: f32) -> vec3f {
  let c = rc_campana((a - b) / t); let media = a * c.y + b * (1.0 - c.y) + t * c.x;
  return vec3f(media, max((a * a + va) * c.y + (b * b + vb) * (1.0 - c.y) + (a + b) * t * c.x - media * media, 0.0), c.y);
}
// Lo que falta de un punto al centro de una celda suelta, y su suerte.
struct RcCentro { c: vec2f, h: u32 }
fn rc_centro(i: f32, j: f32, k: vec4f, corre: f32, s: u32) -> RcCentro {
  let h = clave_tabla(i, j, 3.0, s);
  let paso = select(k.z, 0.0, floor(j * 0.5) * 2.0 == j);
  return RcCentro(vec2f((i + 0.5 - paso + (parte_tabla(h, 0u) - 0.5) * corre) * k.x, (j + 0.5 + (parte_tabla(h, 8u) - 0.5) * corre) * k.y), h);
}
fn rc_celdas(modo: u32, s: u32, destino: u32, k: vec4f, redondo: f32, gasto: f32, tope: f32, a: f32, b: f32) -> vec4f {
  let e = k.x; let alto = k.y; let varia_ = k.w;
  if (modo == 0u) {
    let kb = entera(b / alto + 0.5);
    let jb = (kb + (dado32(kb, 1.0, 1.0, s + 1u) - 0.5) * 0.17 * varia_) * alto;
    let fila = select(kb - 1.0, kb, b > jb);
    let dy = abs(b - jb);
    let x = a + select(e * k.z, 0.0, floor(fila * 0.5) * 2.0 == fila);
    let ka = entera(x / e + 0.5);
    let hv = clave_tabla(ka, fila, 2.0, s + 2u);
    let ladea = (parte_tabla(hv, 8u) - 0.5) * 0.3 * varia_;
    let ja = (ka + (parte_tabla(hv, 0u) - 0.5) * 0.26 * varia_) * e + ladea * (b - (fila + 0.5) * alto);
    let cual = select(ka - 1.0, ka, x > ja);
    let dx = abs(x - ja);
    let h = clave_tabla(cual, fila, 3.0, s);
    let u = x / e - cual - 0.5; let v = b / alto - fila - 0.5;
    let gasta = parte_tabla(pcg32(h), select(0u, 8u, u > 0.0) + select(0u, 16u, v > 0.0));
    let vuelta_ = e * min(tope, redondo + gasto * gasta * gasta);
    var cerca = min(dx, dy);
    var g = vec2f(0.0, 1.0);
    if (dx < dy) { g = vec2f(1.0, 0.0); }
    if (dx < vuelta_ && dy < vuelta_) { let falta = vec2f(vuelta_ - dx, vuelta_ - dy); let largo = sqrt(falta.x * falta.x + falta.y * falta.y); cerca = vuelta_ - largo; g = falta / largo; }
    if (x < ja) { g.x = -g.x; }
    if (b < jb) { g.y = -g.y; }
    rc_cae = vec2f(g.x, g.y - g.x * ladea);
    rc_clave[destino] = h;
    return vec4f(cerca, u, v, parte_tabla(h, 24u));
  }
  let j0 = entera(b / alto);
  let corre = select(varia_, varia_ * 0.5, modo == 2u);
  var mejor = 1.0e30; var hondo = -1.0e30;
  var mx = 0.0; var my = 0.0; var mi = 0.0; var mj = 0.0; var suyo = 0u;
  for (var n = 0u; n < 9u; n++) {
    let j = j0 + f32(n / 3u) - 1.0;
    let i = entera(a / e + select(k.z, 0.0, floor(j * 0.5) * 2.0 == j)) + f32(n % 3u) - 1.0;
    let q = rc_centro(i, j, k, corre, s);
    let d = (q.c.x - a) * (q.c.x - a) + (q.c.y - b) * (q.c.y - b);
    if (modo == 2u) {
      let r = min(e, alto) * redondo * (1.0 - varia_ * parte_tabla(q.h, 16u)) - sqrt(d);
      if (r > hondo) { hondo = r; mx = q.c.x; my = q.c.y; suyo = q.h; rc_cae = (q.c - vec2f(a, b)) / max(sqrt(d), 1.0e-12); }
    } else if (d < mejor) { mejor = d; mx = q.c.x; my = q.c.y; mi = i; mj = j; suyo = q.h; }
  }
  if (modo == 1u) {
    hondo = 1.0e30;
    for (var n = 0u; n < 25u; n++) {
      let j = mj + f32(n / 5u) - 2.0; let i = mi + f32(n % 5u) - 2.0;
      if (i == mi && j == mj) { continue; }
      let q = rc_centro(i, j, k, corre, s);
      let lx = q.c.x - mx; let ly = q.c.y - my; let largo = sqrt(lx * lx + ly * ly);
      if (largo > 0.0) {
        let falta = ((mx + q.c.x) * 0.5 - a) * lx / largo + ((my + q.c.y) * 0.5 - b) * ly / largo;
        if (falta < hondo) { hondo = falta; rc_cae = vec2f(-lx / largo, -ly / largo); }
      }
    }
  }
  rc_clave[destino] = suyo;
  return vec4f(hondo, (a - mx) / e, (b - my) / alto, parte_tabla(suyo, 24u));
}

// `desgaste` lleva en qué registro empieza la receta: aquí el desgaste ya entró en sus números.
// Con `lleva`, en `grad` va además cuánto sube la altura por milímetro hacia `ea` y hacia `eb`.
fn receta_en(m: Hecha, q: vec3f, mira: vec3f, sube: f32, canto: f32, ancho: f32, lejano: bool, solo: bool, lleva: bool, ea: vec3f, eb: vec3f) -> TocaGrad {
  let va = u32(m.desgaste); let cabeza = pintadas[va];
  var t = Toca(cabeza.color, cabeza.metal, cabeza.aspereza, 0.0);
  let n = cabeza.m.semilla;
  let ab = plano_ladrillo(m, q, mira);
  for (var k = 0u; k < 24u; k++) { rc_clave[k] = 0u; }
  for (var k = 2u; k < 5u; k++) { rc_da[k] = vec4f(0.0); rc_db[k] = vec4f(0.0); }
  for (var k = 0u; k < 5u; k++) { rc_varia[k] = 0.0; }
  rc[0] = vec4f(dot(q, m.u), dot(q, m.v), dot(q, m.w), 0.0);
  rc[1] = vec4f(ab.x, ab.y, 0.0, canto);
  rc[2] = vec4f(t.color, t.aspereza);
  rc[3] = vec4f(m.otro, t.metal);
  rc[4] = vec4f(dot(mira, m.u), dot(mira, m.v), dot(mira, m.w), sube);
  rc_cae = vec2f(0.0);
  if (lleva) {
    let pa = plano_ladrillo(m, ea, mira); let pb = plano_ladrillo(m, eb, mira);
    rc_da[0] = vec4f(dot(ea, m.u), dot(ea, m.v), dot(ea, m.w), 0.0); rc_db[0] = vec4f(dot(eb, m.u), dot(eb, m.v), dot(eb, m.w), 0.0);
    rc_da[1] = vec4f(pa.x, pa.y, 0.0, 0.0); rc_db[1] = vec4f(pb.x, pb.y, 0.0, 0.0);
  }
  let promedia = cabeza.m.n1 != 0u; var hay = false;
  var perdida = 0.0;
  let fin = select(n - 1u, cabeza.m.n0, solo);
  for (var vuelta = 0u; vuelta < fin; vuelta++) {
    let o = pintadas[va + 1u + vuelta].m;
    let op = o.clase & 15u; let modo = (o.clase >> 4u) & 15u; let en = (o.clase >> 20u) & 255u;
    let peso = rc_entra(o.escala, o.polvo, o.n0 >> 24u).x;
    var sale = vec4f(0.0); var suya = 0.0;
    let sigue = lleva && vuelta < cabeza.m.n0;
    var p0 = vec4f(0.0); var p1 = vec4f(0.0); var p2 = vec4f(0.0); var g = vec3f(0.0);
    if (peso > 0.0) {
      let p = rc[en & 31u];
      let x0 = rc_entra(o.u.x, o.v.x, o.n0); let x1 = rc_entra(o.u.y, o.v.y, o.n0 >> 8u); let x2 = rc_entra(o.u.z, o.v.z, o.n0 >> 16u);
      if (op == 1u) {
        if (modo == 1u) {
          var h = rc_clave[en & 31u];
          for (var j = 0u; j < o.semilla; j++) { h = pcg32(h); }
          sale = vec4f(parte_tabla(h, 0u), parte_tabla(h, 8u), parte_tabla(h, 16u), parte_tabla(h, 24u));
        } else {
          var c = p.xyz * o.w + o.otro;
          var ciclos = ancho * o.relieve;
          let cuesta = select(x0.x * peso * o.relieve, 0.0, solo || lejano);
          var suma_ = 0.0; var parte = 1.0; var giro = vec3f(1.0, 0.0, 1.0);
          let capas = (o.clase >> 8u) & 15u;
          for (var j = 0u; j < capas; j++) {
            let v = cabe_tabla(ciclos);
            perdida += perdida_tabla(v, cuesta);
            if (v > 0.0 && sigue) {
              let r = ruido_grad(c, o.semilla + j, true);
              suma_ += r.x * parte * v;
              g += vec3f(giro.x * r.y - giro.y * r.z, giro.y * r.y + giro.x * r.z, giro.z * r.w) * (parte * v);
            } else if (v > 0.0) { suma_ += ruido32(c, o.semilla + j) * parte * v; }
            if (sigue) { giro = vec3f(giro.x * 1.62 - giro.y * 1.18, giro.y * 1.62 + giro.x * 1.18, giro.z * 2.03); }
            if (v < 1.0 && promedia) {
              let fz = suave01(c.z - floor(c.z));
              suya += parte * parte * (1.0 - v * v) * 0.18394558 * select(0.74285714, fz * fz + (1.0 - fz) * (1.0 - fz), en == 1u);
            }
            parte *= 0.5; ciclos *= 2.0;
            c = vec3f(c.x * 1.62 + c.y * 1.18 + 7.3, c.y * 1.62 - c.x * 1.18 + 3.1, c.z * 2.03 + 1.7);
          }
          sale = vec4f(suma_); g *= o.w;
        }
      } else if (op == 2u) {
        sale = rc_celdas(modo, o.semilla, (o.clase >> 12u) & 255u, vec4f(o.w, o.otro.x), o.otro.y, o.otro.z, o.relieve, p.x, p.y);
        g = vec3f(rc_cae, 0.0);
      } else if (op == 3u) {
        if (modo == 2u) { sale = vec4f(orilla(p.x, o.w.x)); g.x = select(-1.0, 1.0, p.x / o.w.x - floor(p.x / o.w.x) < 0.5); } else {
          let fx = 1.0 / o.w.x; let fy = select(0.0, 1.0 / o.w.y, modo == 1u);
          let v = cabe_tabla(ancho * max(fx, fy));
          if (!solo && !lejano) {
            let cuesta = x0.x * peso * 2.0 * PI;
            perdida += (1.0 - v * v) * cuesta * cuesta * select(0.25 * fx * fx, 0.125 * (fx * fx + fy * fy), modo == 1u);
          }
          if (v < 1.0 && promedia) { suya = (1.0 - v * v) * select(0.5, 0.25, modo == 1u); }
          if (v > 0.0 && sigue) {
            let x = p.x * 2.0 * PI * fx; let y = p.y * 2.0 * PI * fy;
            if (modo == 1u) { g = vec3f(v * 2.0 * PI * fx * cos(x) * sin(y), v * 2.0 * PI * fy * sin(x) * cos(y), 0.0); } else { g.x = v * 2.0 * PI * fx * cos(x); }
          }
          if (v > 0.0) { sale = vec4f(v * sin(p.x * 2.0 * PI * fx) * select(1.0, sin(p.y * 2.0 * PI * fy), modo == 1u)); }
        }
      } else if (op == 4u) {
        let desde = o.w.x; let hasta = o.w.y;
        let medio = max(abs(hasta - desde), ancho * o.w.z) * 0.5;
        let largo = select(2.0 * medio, -2.0 * medio, hasta < desde);
        let crudo = (x0.x - (desde + hasta) * 0.5) / largo + 0.5;
        var x = clamp(crudo, 0.0, 1.0);
        var empina = select(0.0, select(1.0, 6.0 * x * (1.0 - x), modo == 0u), x > 0.0 && x < 1.0);
        var s = 0.0;
        if (hay) { s = sqrt(rc_var(o.v.x, o.n0)) / (2.0 * medio); }
        if (s > 0.005) {
          let r = rc_rampa(crudo, s, modo == 0u);
          x = r.x; empina = r.z; suya = r.y * dot(x2 - x1, x2 - x1) * 0.25;
        } else if (modo == 0u) { x = suave01(x); }
        if (hay) { suya += (1.0 - x) * (1.0 - x) * rc_var(o.v.y, o.n0 >> 8u) + x * x * rc_var(o.v.z, o.n0 >> 16u); }
        sale = x1 + (x2 - x1) * x;
        p0 = (x2 - x1) * (empina / largo); p1 = vec4f(1.0 - x); p2 = vec4f(x);
      } else if (op == 5u) {
        if (modo == 0u) { sale = x0 + (x1 - x0) * x2; p0 = vec4f(1.0) - x2; p1 = x2; p2 = x1 - x0; }
        else if (modo == 1u) { sale = x0 + x1 + x2; p0 = vec4f(1.0); p1 = vec4f(1.0); p2 = vec4f(1.0); }
        else if (modo == 2u) { sale = x0 * x1 * x2; p0 = x1 * x2; p1 = x0 * x2; p2 = x0 * x1; }
        else if (modo == 3u) { sale = min(x0, x1); p0 = vec4f(rc_uno(sale.x, x0.x), rc_uno(sale.y, x0.y), rc_uno(sale.z, x0.z), rc_uno(sale.w, x0.w)); p1 = vec4f(1.0) - p0; }
        else if (modo == 4u) { sale = max(x0, x1); p0 = vec4f(rc_uno(sale.x, x0.x), rc_uno(sale.y, x0.y), rc_uno(sale.z, x0.z), rc_uno(sale.w, x0.w)); p1 = vec4f(1.0) - p0; }
        else if (modo == 5u) { sale = vec4f(rc_residuo(x0.x, x1.x), rc_residuo(x0.y, x1.y), rc_residuo(x0.z, x1.z), rc_residuo(x0.w, x1.w)); p0 = vec4f(1.0); }
        else { sale = sqrt(x0 * x0 + x1 * x1 + x2 * x2); let l = max(sale, vec4f(1.0e-12)); p0 = x0 / l; p1 = x1 / l; p2 = x2 / l; }
        if (hay) {
          let r0 = o.n0; let r1 = o.n0 >> 8u; let r2 = o.n0 >> 16u;
          let v0 = rc_var(o.v.x, r0); let v1 = rc_var(o.v.y, r1); let v2 = rc_var(o.v.z, r2);
          if (v0 + v1 + v2 > 0.0) {
            let c01 = rc_junta(o.v.x, r0, o.v.y, r1); let c02 = rc_junta(o.v.x, r0, o.v.z, r2); let c12 = rc_junta(o.v.y, r1, o.v.z, r2);
            if (modo == 0u) { sale += vec4f(c12 - c02); suya = dot(p0, p0) * 0.25 * v0 + dot(x2, x2) * 0.25 * v1 + (dot(p2, p2) * 0.25 + v0 + v1) * v2; }
            else if (modo == 1u) { suya = max(v0 + v1 + v2 + 2.0 * (c01 + c02 + c12), 0.0); }
            else if (modo == 2u) {
              sale += x2 * c01 + x1 * c02 + x0 * c12;
              suya = max((dot(p0, p0) * v0 + dot(p1, p1) * v1 + dot(p2, p2) * v2) * 0.25 + 0.5 * (c01 * dot(p0, p1) + c02 * dot(p0, p2) + c12 * dot(p1, p2)), 0.0);
            } else if (modo < 5u) {
              let t = sqrt(max(v0 + v1 - 2.0 * c01, 0.0));
              if (t > 0.0) {
                let s = select(1.0, -1.0, modo == 3u);
                let a = rc_mayor(s * x0.x, s * x1.x, v0, v1, t); let b = rc_mayor(s * x0.y, s * x1.y, v0, v1, t); let c = rc_mayor(s * x0.z, s * x1.z, v0, v1, t); let d = rc_mayor(s * x0.w, s * x1.w, v0, v1, t);
                sale = vec4f(a.x, b.x, c.x, d.x) * s; suya = a.y; p0 = vec4f(a.z, b.z, c.z, d.z); p1 = vec4f(1.0) - p0;
              } else { suya = v0; }
            } else if (modo == 5u) {
              let b = max(abs(x1.x), 1.0e-9); let e = exp(-19.739208802 * v0 / (b * b));
              sale = sale * e + x1 * (0.5 * (1.0 - e)); suya = min(v0, b * b / 12.0); p0 = vec4f(e);
            } else {
              let l = max(sale.x * sale.x, 1.0e-12); let todo = v0 + v1 + v2;
              suya = min((x0.x * x0.x * v0 + x1.x * x1.x * v1 + x2.x * x2.x * v2 + 0.375 * (v0 * v0 + v1 * v1 + v2 * v2)) / (l + todo), todo);
              let antes = sale.x; sale = sqrt(sale * sale + vec4f(todo - suya));
              let baja = antes / max(sale.x, 1.0e-12); p0 *= baja; p1 *= baja; p2 *= baja;
            }
          }
        }
      } else {
        sale = vec4f((p.x * o.otro.x - p.y * o.otro.y) * o.w.x + x0.x, (p.x * o.otro.y + p.y * o.otro.x) * o.w.y + x1.x, p.z * o.w.z + x2.x, 0.0);
        if (hay) { suya = (rc_var(o.v.x, o.n0) + rc_var(o.v.y, o.n0 >> 8u) + rc_var(o.v.z, o.n0 >> 16u) + rc_varia[en & 31u] * dot(o.w, o.w)) / 3.0; }
      }
      suya *= peso * peso;
      if (hay) { suya += rc_var(o.polvo, o.n0 >> 24u) * dot(sale, sale) * 0.25; }
      sale = clamp(sale, vec4f(-1.0e12), vec4f(1.0e12));
    }
    let va_a = (o.clase >> 12u) & 255u;
    if (sigue) {
      var a = vec4f(0.0); var b = vec4f(0.0);
      if (peso > 0.0) { a = rc_paso(o, false, p0, p1, p2, g, peso, sale); b = rc_paso(o, true, p0, p1, p2, g, peso, sale); }
      rc_da[va_a] = a; rc_db[va_a] = b;
    }
    if (suya > 0.0) { hay = true; }
    rc_varia[va_a] = suya;
    rc[va_a] = sale * max(peso, 0.0);
  }
  let o = pintadas[va + n].m;
  t.alto = clamp(rc_entra(o.escala, o.polvo, o.n0 >> 24u).x, -1.0e12, 1.0e12);
  var grad = vec3f(0.0);
  if (lleva) { grad = vec3f(rc_cambia(o.polvo, o.n0 >> 24u, false).x, rc_cambia(o.polvo, o.n0 >> 24u, true).x, 0.0); }
  if (solo) { return TocaGrad(t, grad); }
  t.color = clamp(rc_entra(o.u.x, o.v.x, o.n0).xyz, vec3f(0.0), vec3f(1.0));
  t.aspereza = clamp(rc_entra(o.u.y, o.v.y, o.n0 >> 8u).x, 0.045, 1.0);
  t.metal = clamp(rc_entra(o.u.z, o.v.z, o.n0 >> 16u).x, 0.0, 1.0);
  if (perdida > 0.0 && m.relieve > 0.0) {
    let alfa = t.aspereza * t.aspereza;
    t.aspereza = sqrt(sqrt(min(1.0, alfa * alfa + 2.0 * min(0.0225, perdida * m.relieve * m.relieve))));
  }
  return TocaGrad(t, grad);
}
)
