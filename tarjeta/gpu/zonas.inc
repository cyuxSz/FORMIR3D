// Solo se añade a CAMINO si hay reparto. Tras los 13 campos por punto van la
// suma de brillo A, el máximo individual y cinco planos de una palabra por zona.
static const char *const POR_ZONAS = TEXTO(
@compute @workgroup_size(8, 8)
fn por_zonas(@builtin(global_invocation_id) id: vec3u) {
  let puntos = aj.ancho * aj.alto;
  let columnas = (aj.ancho + 15u) / 16u;
  let total = columnas * ((aj.alto + 15u) / 16u);
  var x = id.x;
  var fila = id.y + aj.fila;
  if (aj.fila == 0xffffffffu) {
    // Cuatro grupos 8x8 por zona. Varias filas si no cabe en Dispatch.x.
    let turno = (id.x / 8u) * ((total + 65534u) / 65535u) + id.y / 32u;
    if (turno >= aj.filas) { return; }
    let z = u32(suma[15u * puntos + 4u * total + turno]);
    x = (z % columnas) * 16u + id.x % 8u + ((id.y / 8u) % 2u) * 8u;
    fila = (z / columnas) * 16u + id.y % 8u + ((id.y / 16u) % 2u) * 8u;
  } else if (id.y >= aj.filas) { return; }
  if (x >= aj.ancho || fila >= aj.alto) { return; }
  let lugar = fila * aj.ancho + x;
  let base = por64(vec2u(lugar, 0u), vec2u(0x7f4a7c15u, 0x9e3779b9u)) ^ aj.semilla;
  let ha = revolver(base);
  let hb = revolver(base ^ vec2u(0xa86719b5u, 0xd48e1f23u));
  var mitad = suma[13u * puntos + lugar];
  var pico = suma[14u * puntos + lugar];
  var va: array<f32, 13>;
  for (var i = 0u; i < 13u; i++) { va[i] = suma[lugar * 13u + i]; }
  for (var indice = aj.van; indice < aj.van + aj.cuantas; indice++) {
    let es_a = (indice & 1u) == 0u;
    let h = select(hb, ha, es_a);
    let k = indice / 2u;
    let corre_borde = par(h, k, 0u);
    let px = ((f32(x) + 0.5 + borde_de(corre_borde.x) * 0.85) / f32(aj.ancho) * 2.0 - 1.0) * aj.aspecto * aj.alza;
    let py = (1.0 - (f32(fila) + 0.5 + borde_de(corre_borde.y) * 0.85) / f32(aj.alto) * 2.0) * aj.alza;
    var d = aj.frente + aj.derecha * px + aj.arriba * py;
    var o = aj.desde;
    if (aj.boca > 0.0) { let q = disco(par(h, k, 1u)) * aj.boca; let sale = aj.derecha * q.x + aj.arriba * q.y; o += sale; d -= sale / aj.foco; }
    let r = camino(o, normalize(d), h, k);
    let bien = brillo(r.luz);
    if ((bitcast<u32>(bien) & 0x7fffffffu) >= 0x7149f2cau) { continue; }
    if (es_a) { mitad += bien; }
    pico = max(pico, bien);
    // Una sonda por cada 16 caminos, escalonada entre puntos. Cuánta luz
    // podría pasar por una rendija, aun si las dos series dieron sombra.
    // Solo puede alargar el muestreo. No se suma al color ni lanza rayos.
    if ((indice & 15u) == (ha.x & 15u) && r.lejos < 1.0e6) {
      let dir = normalize(d);
      let p = o + dir * r.lejos;
      let reflejo = dir - 2.0 * dot(dir, r.mira) * r.mira;
      for (var j = 0u; j < aj.luces; j++) {
        let l = desde_luz(lamparas[j], p, vec2f(0.0));
        let mate = max(dot(r.mira, l.mira), 0.0) * brillo(r.color * l.tono);
        let pulido = select(0.0, brillo(l.tono), dot(reflejo, l.mira) > 0.995);
        pico = max(pico, max(mate, pulido));
      }
      if (aj.claros > 0u) { pico = max(pico, brillo(fondo(reflejo))); }
    }
    let cerca = 1.0 / clamp(r.lejos, 0.001, 1.0e6);
    va[0] += r.luz.x; va[1] += r.luz.y; va[2] += r.luz.z;
    va[3] += r.color.x; va[4] += r.color.y; va[5] += r.color.z;
    va[6] += r.mira.x; va[7] += r.mira.y; va[8] += r.mira.z;
    va[9] += cerca; va[10] += bien * bien / max(brillo(r.color), 0.02); va[11] += cerca * cerca; va[12] += abs(1.0 - aj.foco * cerca);
  }
  for (var i = 0u; i < 13u; i++) { suma[lugar * 13u + i] = va[i]; }
  suma[13u * puntos + lugar] = mitad;
  suma[14u * puntos + lugar] = pico;
}
);
