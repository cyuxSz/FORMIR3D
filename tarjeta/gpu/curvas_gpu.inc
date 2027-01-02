// Cuánto tapan las letras y los trazos en cada punto, desde sus curvas. Las mismas cuentas que `trazo/curvas.blood`.
static const char *const CURVAS = TEXTO(
struct Curva { ax: f32, ay: f32, bx: f32, by: f32, cx: f32, cy: f32 }
struct Figura { lleva_x: f32, lleva_y: f32, escala_x: f32, escala_y: f32, x0: f32, y0: f32, x1: f32, y1: f32, tabla: u32, bandas: u32, alto: f32, modo: u32 }
struct Tapar { ancho: u32, alto: u32, fila: u32, figuras: u32, x: f32, y: f32, filtro: f32, n0: u32 }
struct Vista { x0: f32, x1: f32, x2: f32, y0: f32, y1: f32, y2: f32 }
@group(0) @binding(0) var<storage, read> curvas: array<Curva>;
@group(0) @binding(1) var<storage, read> indices: array<u32>;
@group(0) @binding(3) var<storage, read> figuras: array<Figura>;
@group(0) @binding(6) var<storage, read_write> salida: array<f32>;
@group(0) @binding(8) var<uniform> aj: Tapar;

fn donde(p0: f32, p1: f32, p2: f32, v: f32) -> f32 {
  let sube = p2 > p0;
  if (sube) {
    if (v <= p0) { return 0.0; }
    if (v >= p2) { return 1.0; }
  } else {
    if (v >= p0) { return 0.0; }
    if (v <= p2) { return 1.0; }
  }
  let a = (p0 - p1) + (p2 - p1);
  let b = p1 - p0;
  let c = p0 - v;
  let raiz = sqrt(max(b * b - a * c, 0.0));
  let d = select(b - raiz, b + raiz, sube);
  if (d == 0.0) { return 0.0; }
  return clamp(-c / d, 0.0, 1.0);
}
fn en(p0: f32, p1: f32, p2: f32, t: f32) -> f32 { return (p0 * (1.0 - t) + p1 * t) * (1.0 - t) + (p1 * (1.0 - t) + p2 * t) * t; }
fn pendiente(c: Vista, g: f32) -> f32 {
  return clamp(en(c.x0, c.x1, c.x2, g), 0.0, 1.0) * 2.0 * ((c.y1 - c.y0) * (1.0 - g) + (c.y2 - c.y1) * g);
}
fn aporte(c: Vista, alto: f32) -> f32 {
  let desde = clamp(c.y0, 0.0, alto);
  let hasta = clamp(c.y2, 0.0, alto);
  if (desde == hasta || max(c.x0, c.x2) <= 0.0) { return 0.0; }
  if (min(c.x0, c.x2) >= 1.0) { return hasta - desde; }
  let ta = donde(c.y0, c.y1, c.y2, desde);
  let tb = donde(c.y0, c.y1, c.y2, hasta);
  let u = clamp(donde(c.x0, c.x1, c.x2, 0.0), ta, tb);
  let v = clamp(donde(c.x0, c.x1, c.x2, 1.0), ta, tb);
  let m0 = min(u, v);
  let m1 = max(u, v);
  let mitad = (m1 - m0) * 0.5;
  let centro = (m1 + m0) * 0.5;
  var s = mitad * (pendiente(c, centro - mitad * 0.5773502691896258) + pendiente(c, centro + mitad * 0.5773502691896258));
  if (c.x2 > c.x0) {
    if (m1 < tb) { s += hasta - en(c.y0, c.y1, c.y2, m1); }
  } else {
    if (m0 > ta) { s += en(c.y0, c.y1, c.y2, m0) - desde; }
  }
  return s;
}
fn llena(w: f32, par: bool) -> f32 {
  let a = abs(w);
  if (!par) { return min(a, 1.0); }
  let r = a - 2.0 * floor(a * 0.5);
  return select(r, 2.0 - r, r > 1.0);
}
fn borde(f: Figura, k: u32) -> f32 { return select(f.y0 + f32(k) * f.alto, f.y1, k >= f.bandas); }
fn vista(i: u32, px: f32, ya: f32, ancho: f32, alto: f32) -> Vista {
  let c = curvas[indices[i]];
  return Vista((c.ax - px) / ancho, (c.bx - px) / ancho, (c.cx - px) / ancho, (c.ay - ya) / alto, (c.by - ya) / alto, (c.cy - ya) / alto);
}
fn renglon(inicio: u32, fin: u32, px: f32, ya: f32, ancho: f32, alto: f32, y: f32, par: bool) -> f32 {
  var xs: array<f32, 32>;
  var ds: array<f32, 32>;
  var n = 0u;
  var w = 0.0;
  for (var vuelta = inicio; vuelta < fin; vuelta++) {
    let c = vista(vuelta, px, ya, ancho, alto);
    if (max(c.x0, c.x2) <= 0.0) { break; }
    let sube = c.y0 <= y && y < c.y2;
    if (!sube && !(c.y2 <= y && y < c.y0)) { continue; }
    let d = select(-1.0, 1.0, sube);
    let x = en(c.x0, c.x1, c.x2, donde(c.y0, c.y1, c.y2, y));
    if (x <= 0.0) { continue; }
    if (x >= 1.0 || n == 32u) { w += d; continue; }
    var k = n;
    while (k > 0u && xs[max(k, 1u) - 1u] < x) { xs[k] = xs[k - 1u]; ds[k] = ds[k - 1u]; k = k - 1u; }
    xs[k] = x;
    ds[k] = d;
    n = n + 1u;
  }
  var s = 0.0;
  var antes = 1.0;
  for (var vuelta = 0u; vuelta < n; vuelta++) { s += (antes - xs[vuelta]) * llena(w, par); w += ds[vuelta]; antes = xs[vuelta]; }
  return s + antes * llena(w, par);
}
fn proximo(x: f32, y: f32, antes: f32) -> f32 { return select(antes, x, x > y + 0.00001 && x < antes); }
fn siguiente(inicio: u32, fin: u32, px: f32, ya: f32, ancho: f32, alto: f32, y: f32, tope: f32) -> f32 {
  var s = tope;
  for (var vuelta = inicio; vuelta < fin; vuelta++) {
    let c = vista(vuelta, px, ya, ancho, alto);
    if (max(c.x0, c.x2) <= 0.0) { break; }
    if (min(c.x0, c.x2) >= 1.0) { continue; }
    s = proximo(c.y0, y, s);
    s = proximo(c.y2, y, s);
    s = proximo(en(c.y0, c.y1, c.y2, donde(c.x0, c.x1, c.x2, 0.0)), y, s);
    s = proximo(en(c.y0, c.y1, c.y2, donde(c.x0, c.x1, c.x2, 1.0)), y, s);
  }
  return s;
}
fn tapa(f: Figura, x: f32, y: f32) -> f32 {
  let ancho = aj.filtro / abs(f.escala_x);
  let alto = aj.filtro / abs(f.escala_y);
  let px = (x - f.lleva_x) / f.escala_x - select(0.0, ancho, f.escala_x < 0.0);
  let py = (y - f.lleva_y) / f.escala_y - select(0.0, alto, f.escala_y < 0.0);
  if (px >= f.x1 || px + ancho <= f.x0 || py >= f.y1 || py + alto <= f.y0) { return 0.0; }
  let ultima = f.bandas - 1u;
  var desde = min(u32(clamp((py - f.y0) / f.alto, 0.0, 64.0)), ultima);
  let hasta = min(u32(clamp((py + alto - f.y0) / f.alto, 0.0, 64.0)) + 1u, ultima);
  if (desde > 0u) { desde = desde - 1u; }
  let par = (f.modo & 1u) != 0u;
  let encima = (f.modo & 2u) != 0u;
  var vueltas = 0.0;
  var suma = 0.0;
  for (var vuelta = desde; vuelta <= hasta; vuelta++) {
    let ya = max(py, borde(f, vuelta));
    let yb = min(py + alto, borde(f, vuelta + 1u));
    if (yb <= ya) { continue; }
    let tope = (yb - ya) / alto;
    let inicio = indices[f.tabla + 2u * vuelta];
    let fin = inicio + indices[f.tabla + 2u * vuelta + 1u];
    var cerca = false;
    var w = 0.0;
    for (var i = inicio; i < fin; i++) {
      let c = vista(i, px, ya, ancho, alto);
      if (max(c.x0, c.x2) <= 0.0) { break; }
      w += aporte(c, tope);
      if (min(c.x0, c.x2) < 1.0 && min(c.y0, c.y2) < tope && max(c.y0, c.y2) > 0.0) { cerca = true; }
    }
    vueltas += w;
    if (!encima) { continue; }
    if (!cerca) { suma += llena(floor(w / tope + 0.5), par) * tope; continue; }
    var va = 0.0;
    for (var t = 0u; t < 24u; t++) {
      var sigue = tope;
      if (t < 23u) { sigue = siguiente(inicio, fin, px, ya, ancho, alto, va, tope); }
      let salto = sigue - va;
      suma += salto * 0.17392742256872692 * renglon(inicio, fin, px, ya, ancho, alto, va + salto * 0.06943184420297371, par);
      suma += salto * 0.32607257743127307 * renglon(inicio, fin, px, ya, ancho, alto, va + salto * 0.33000947820757187, par);
      suma += salto * 0.32607257743127307 * renglon(inicio, fin, px, ya, ancho, alto, va + salto * 0.6699905217924281, par);
      suma += salto * 0.17392742256872692 * renglon(inicio, fin, px, ya, ancho, alto, va + salto * 0.9305681557970263, par);
      va = sigue;
      if (va >= tope) { break; }
    }
  }
  if (encima) { return clamp(suma, 0.0, 1.0); }
  return llena(vueltas, par);
}
@compute @workgroup_size(8, 8)
fn tapar_curvas(@builtin(global_invocation_id) id: vec3u) {
  let j = id.y + aj.fila;
  if (id.x >= aj.ancho || j >= aj.alto) { return; }
  let corre = 0.5 - aj.filtro * 0.5;
  let x = aj.x + f32(id.x) + corre;
  let y = aj.y + f32(j) + corre;
  var s = 0.0;
  for (var vuelta = 0u; vuelta < aj.figuras; vuelta++) { s = min(s + tapa(figuras[vuelta], x, y), 1.0); }
  salida[j * aj.ancho + id.x] = s;
}
);
