// Registro de un camino. Solo se escribe en memoria de la imagen lo pedido en marcos[0].
static const char *const CAPAS = TEXTO(
const CON_CAPAS: bool = true;
struct Partes {
  directa: vec3f, rebotes: vec3f, niebla: vec3f, emision: vec3f, fondo: vec3f, sombras: vec3f,
  color: vec3f, pieza: u32, mate: f32, gana: f32, propia: bool, movimiento: vec3f,
  reflejada: u32, objeto: vec3f, sigue: bool
}
var<private> partes: Partes;
fn comenzar_capas() {
  let v = vec3f(0.0);
  partes = Partes(v, v, v, v, v, v, v, 0u, 0.0, 0.0, false, v, 0u, v, false);
}
fn repartir(f: vec3f, b: u32, origen: u32) {
  if (b != 0u) { partes.rebotes += f; }
  else if (origen == 0u) { partes.directa += f; }
  else if (origen == 3u) { partes.emision += f; }
  else { partes.fondo += f; }
}
fn de_capa(i: u32, luz: vec3f, lejos: f32, n: vec3f) -> vec3f {
  if (i == 0u) { return partes.directa; }
  if (i == 1u) { return partes.rebotes; }
  if (i == 2u) { return partes.niebla; }
  if (i == 3u) { return partes.emision; }
  if (i == 4u) { return partes.fondo; }
  if (i == 5u) { return partes.sombras; }
  if (i == 7u) { return partes.color; }
  if (i == 11u) { return vec3f(1.0); }
  if (partes.pieza == 0u) { return vec3f(0.0); }
  if (i == 8u) { return vec3f(lejos); }
  if (i == 9u) { return vec3f(0.5) + n * 0.5; }
  if (i == 10u) {
    let c = partes.pieza * 0x9e3779u;
    return vec3f(f32((c >> 16u) & 255u), f32((c >> 8u) & 255u), f32(c & 255u)) / 255.0;
  }
  if (i == 12u) { return vec3f(partes.mate); }
  if (i == 13u) { return vec3f(partes.gana); }
  if (i == 14u && partes.propia) { return luz - partes.niebla; }
  if (i == 15u) { return partes.movimiento; }
  return vec3f(0.0);
}
);
