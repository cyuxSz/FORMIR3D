// Un grupo por zona, cuatro puntos por hilo. El árbol de sumas tiene orden fijo.
// Los planos son cuenta al retirarse (0 si sigue), aciertos consecutivos,
// máximo de error por raíz de n, memoria del cuadro anterior y lista compacta.
static const char *const ELEGIR = TEXTO(
struct Control { ancho: u32, alto: u32, van: u32, zonas: u32, ruido: f32, ganancia: f32, contraste: f32, blanco: f32 }
@group(0) @binding(8) var<uniform> c: Control;
@group(0) @binding(7) var<storage, read_write> datos: array<f32>;
@group(0) @binding(6) var<storage, read_write> orden: array<atomic<u32>>;
var<workgroup> parcial: array<vec4f, 64>;

// Película y transferencia a pantalla, sin redondear a byte ni añadir grano.
fn visible(l: f32) -> f32 {
  let p = pow(max(l * c.ganancia, 0.0), c.contraste);
  let v = p / (p + c.blanco);
  return select(1.055 * pow(v, 1.0 / 2.4) - 0.055, 12.92 * v, v <= 0.0031308);
}

@compute @workgroup_size(8, 8)
fn estimar(@builtin(global_invocation_id) id: vec3u) {
  let puntos = c.ancho * c.alto;
  let z = (id.y / 8u) * ((c.ancho + 15u) / 16u) + id.x / 8u;
  let base = 15u * puntos + z;
  let hilo = (id.y % 8u) * 8u + id.x % 8u;
  let n = f32(c.van);
  var v = vec4f(0.0);
  if (datos[base] == 0.0) {
    for (var i = 0u; i < 4u; i++) {
      let x = id.x + (id.x / 8u + i % 2u) * 8u;
      let y = id.y + (id.y / 8u + i / 2u) * 8u;
      if (x >= c.ancho || y >= c.alto) { continue; }
      let j = y * c.ancho + x;
      let k = j * 13u;
      let luz = dot(vec3f(datos[k], datos[k + 1u], datos[k + 2u]), vec3f(0.2126, 0.7152, 0.0722));
      let a = datos[13u * puntos + j];
      let pico = datos[14u * puntos + j];
      let e = abs(visible(2.0 * a / n) - visible(2.0 * (luz - a) / n)) * 0.5;
      v.x += e * e;
      v.y += 1.0;
      v.z = max(v.z, e);
      // Un destello que aún explica buena parte de la luz no se diluye en el RMS.
      if (pico > 8.0 * luz / n && pico * c.ganancia > 0.001 * n) {
        v.w = max(v.w, pico / max(luz, 1.0e-20));
      }
    }
  }
  parcial[hilo] = v;
  workgroupBarrier();
  for (var salto = 32u; salto > 0u; salto = salto / 2u) {
    if (hilo < salto) {
      let b = parcial[hilo + salto];
      v.x += b.x; v.y += b.y; v.z = max(v.z, b.z); v.w = max(v.w, b.w);
      parcial[hilo] = v;
    }
    workgroupBarrier();
  }
  if (hilo != 0u || v.y == 0.0) { return; }
  let error = max(max(sqrt(v.x / v.y), v.z / 6.0) / c.ruido, v.w * 8.0);
  // Al guardar e*sqrt(n), la última estimación favorable no borra el
  // trabajo que hizo falta. La memoria solo puede retrasar una retirada.
  let registro = base + 2u * c.zonas;
  datos[registro] = max(datos[registro], min(error, 4.0) * sqrt(n));
  let previo = datos[base + 3u * c.zonas] / sqrt(n);
  let pasa = max(error, 0.5 * error + 0.5 * previo) <= 1.0;
  datos[base + c.zonas] = select(0.0, datos[base + c.zonas] + 1.0, pasa);
}

@compute @workgroup_size(8, 8)
fn compactar(@builtin(global_invocation_id) id: vec3u) {
  let nx = (c.ancho + 15u) / 16u;
  let ny = (c.alto + 15u) / 16u;
  if (id.x >= nx || id.y >= ny) { return; }
  let inicio = 15u * c.ancho * c.alto;
  let z = id.y * nx + id.x;
  if (datos[inicio + z] != 0.0) { return; }
  var racha = 2.0;
  for (var y = max(id.y, 1u) - 1u; y <= min(id.y + 1u, ny - 1u); y++) {
    for (var x = max(id.x, 1u) - 1u; x <= min(id.x + 1u, nx - 1u); x++) {
      racha = min(racha, datos[inicio + c.zonas + y * nx + x]);
    }
  }
  if (racha >= 2.0) { datos[inicio + z] = f32(c.van); return; }
  let turno = atomicAdd(&orden[3], 1u);
  datos[inicio + 4u * c.zonas + turno] = f32(z);
  let filas = (c.zonas + 65534u) / 65535u;
  atomicMax(&orden[0], turno / filas + 1u);
  if (racha >= 1.0) { atomicAdd(&orden[4], 1u); }
}
);
