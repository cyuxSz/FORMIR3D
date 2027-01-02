// El programa que corre en la tarjeta. Hace las mismas cuentas que `trazo/arbol.blood`, con las mismas tolerancias.
static const char *const RAYOS = TEXTO(
struct Rama { alo: vec3f, a: u32, ahi: vec3f, na: u32, blo: vec3f, b: u32, bhi: vec3f, nb: u32 }
struct Triangulo { p: vec3f, id: u32, u: vec3f, x: u32, v: vec3f, y: u32 }
struct Rayo { o: vec3f, near: f32, d: vec3f, far: f32 }
struct Golpe { id: u32, t: f32, k: u32 }
@group(0) @binding(0) var<storage, read> ramas: array<Rama>;
@group(0) @binding(1) var<storage, read> triangulos: array<Triangulo>;

const LEJOS: f32 = 3.0e38;
const NADA: u32 = 0xffffffffu;
var<private> reverso_agua: bool;
var<private> pila: array<vec2u, 64>;
var<private> lejos: array<f32, 64>;

fn inverso(d: vec3f) -> vec3f {
  let chico = abs(d) <= vec3f(1.0e-20);
  let signo = select(vec3f(1.0e20), vec3f(-1.0e20), d < vec3f(0.0));
  return select(1.0 / select(d, vec3f(1.0), chico), signo, chico);
}
fn entra(lo: vec3f, hi: vec3f, o: vec3f, inv: vec3f, tope: f32) -> f32 {
  let paralelo = abs(inv) >= vec3f(1.0e20);
  let dentro = (o >= lo) & (o <= hi);
  let p = (lo - o) * inv;
  let q = (hi - o) * inv;
  let n = select(min(p, q), select(vec3f(LEJOS), vec3f(-LEJOS), dentro), paralelo);
  let f = select(max(p, q), select(vec3f(-LEJOS), vec3f(LEJOS), dentro), paralelo);
  let cerca = max(max(n.x, n.y), max(n.z, 0.0));
  let fin = min(min(f.x, f.y), min(f.z, tope));
  return select(LEJOS, cerca, cerca < LEJOS && cerca <= fin * 1.00001 + 1.0e-6);
}
fn toca(r: Rayo, k: u32) -> f32 {
  let g = triangulos[k];
  let p = cross(r.d, g.v);
  let det = dot(g.u, p);
  if (!(det > 0.0 || (reverso_agua && det < 0.0))) { return LEJOS; }
  let s = r.o - g.p;
  let x = dot(s, p);
  if (x < min(0.0,det) || x > max(0.0,det)) { return LEJOS; }
  let q = cross(s, g.u);
  let y = dot(r.d, q);
  if ((det > 0.0 && (y < 0.0 || x+y > det)) || (det < 0.0 && (y > 0.0 || x+y < det))) { return LEJOS; }
  let t = dot(g.v, q) / det;
  return select(t, LEJOS, t < r.near || t > r.far);
}

// Lo primero que toca un rayo. `k` es su lugar en `triangulos`.
fn elegir(r: Rayo) -> Golpe {
  let inv = inverso(r.d);
  var m = Golpe(NADA, LEJOS, 0u);
  var alto = 1u;
  pila[0] = vec2u(0u, 0u);
  lejos[0] = 0.0;
  while (alto > 0u) {
    alto -= 1u;
    if (!(lejos[alto] <= m.t * 1.00001 + 1.0e-6)) { continue; }
    let va = pila[alto];
    if (va.y > 0u) {
      for (var i = va.x; i < va.x + va.y; i++) {
        let t = toca(r, i);
        if (t < LEJOS) {
          let id = triangulos[i].id;
          if (t < m.t || (t == m.t && id < m.id)) { m = Golpe(id, t, i); }
        }
      }
      continue;
    }
    let n = ramas[va.x];
    let ca = entra(n.alo, n.ahi, r.o, inv, m.t);
    let cb = entra(n.blo, n.bhi, r.o, inv, m.t);
    let a = vec2u(n.a, n.na);
    let b = vec2u(n.b, n.nb);
    let primero = ca <= cb;
    let cl = select(ca, cb, primero);
    if (cl < LEJOS) { pila[alto] = select(a, b, primero); lejos[alto] = cl; alto += 1u; }
    let cc = select(cb, ca, primero);
    if (cc < LEJOS) { pila[alto] = select(b, a, primero); lejos[alto] = cc; alto += 1u; }
  }
  return m;
}

fn tapa(r: Rayo) -> bool {
  let inv = inverso(r.d);
  var alto = 1u;
  pila[0] = vec2u(0u, 0u);
  while (alto > 0u) {
    alto -= 1u;
    let va = pila[alto];
    if (va.y > 0u) {
      for (var i = va.x; i < va.x + va.y; i++) { if (toca(r, i) < LEJOS) { return true; } }
      continue;
    }
    let n = ramas[va.x];
    if (entra(n.alo, n.ahi, r.o, inv, r.far) < LEJOS) { pila[alto] = vec2u(n.a, n.na); alto += 1u; }
    if (entra(n.blo, n.bhi, r.o, inv, r.far) < LEJOS) { pila[alto] = vec2u(n.b, n.nb); alto += 1u; }
  }
  return false;
}
);

// Los dos pasos de la prueba de rayos.
static const char *const PASOS = TEXTO(
struct Toque { id: u32, t: f32 }
@group(0) @binding(2) var<storage, read> rayos: array<Rayo>;
@group(0) @binding(3) var<storage, read_write> toques: array<Toque>;
@compute @workgroup_size(64)
fn cercano(@builtin(global_invocation_id) g: vec3u) {
  if (g.x >= arrayLength(&rayos)) { return; }
  let m = elegir(rayos[g.x]);
  toques[g.x] = Toque(m.id, m.t);
}
@compute @workgroup_size(64)
fn tapado(@builtin(global_invocation_id) g: vec3u) {
  if (g.x >= arrayLength(&rayos)) { return; }
  toques[g.x] = Toque(select(0u, 1u, tapa(rayos[g.x])), 0.0);
}
);
