// Dos franjas de 25 escalares. La vecina se reemplaza tras acumular su contribución.
// Los índices de punto son locales a la franja; a y b son desplazamientos en escalares.
static const char *const VIDEO = TEXTO(
struct Video {
  w: u32, h: u32, fase: u32, b: u32,
  medias: u32, filas: u32, pose: u32, piezas: u32,
  desde: u32, hasta: u32, inicio: u32, alto: u32,
  otra: u32, fin: u32, base: u32, cantidad: u32,
  muestras: f32, borroso: f32, fuerza: f32, salto: u32,
  directo: u32, ruido: f32, guardar: u32, orilla: u32
}
@group(0) @binding(0) var<storage, read> poses: array<f32>;
@group(0) @binding(6) var<storage, read_write> resultado: array<f32>;
@group(0) @binding(7) var<storage, read_write> v: array<f32>;
@group(0) @binding(8) var<uniform> aj: Video;

fn tres(i: u32) -> vec3f { return vec3f(v[i], v[i+1u], v[i+2u]); }
fn poner(i: u32, c: vec3f) { v[i] = c.x; v[i+1u] = c.y; v[i+2u] = c.z; }
fn brillo(c: vec3f) -> f32 { return dot(c, vec3f(0.2126, 0.7152, 0.0722)); }
fn margen(x: u32, r: u32) -> u32 { return max(x, r) - r; }

// Igual que Zonas.faltan. Hasta terminar el trazado se puede usar
// resultado como máscara. La cuenta negativa indica un píxel terminado.
fn zonas(x: u32, y: u32) {
  let a = select(0u, aj.b, aj.alto != 0u);
  let k = y * aj.w + x;
  let i = a + 25u * k;
  if (aj.fase == 12u) {
    var luz = 0.0;
    var varia = 0.0;
    var hay = 0.0;
    for (var yy = margen(y, 1u); yy < min(y+2u, aj.h); yy++) {
      for (var xx = margen(x, 1u); xx < min(x+2u, aj.w); xx++) {
        let j = a + 25u * (yy * aj.w + xx);
        let n = abs(v[j+24u]);
        let l = brillo(tres(j)) / n;
        let color = brillo(tres(j+3u)) / n + 0.02;
        luz += l;
        varia += max(v[j+10u] * color / n - l*l, 0.0) / n;
        hay += 1.0;
      }
    }
    let mal = sqrt(varia / hay) > aj.ruido * (luz / hay + 0.02);
    resultado[k] = select(0.0, 1.0, mal && v[i+24u] > 0.0);
    return;
  }
  for (var yy = margen(y, 1u); yy < min(y+2u, aj.h); yy++) {
    for (var xx = margen(x, 1u); xx < min(x+2u, aj.w); xx++) {
      if (resultado[yy * aj.w + xx] > 0.0) { return; }
    }
  }
  v[i+24u] = -abs(v[i+24u]);
}

// Reusa las sumas después de leer las dos mitades. 0 luz, 3 tinte, 6 normal,
// 9 inversa, 10 ruido, 11 baja, 12 hechas, 13 pieza, 14 reflejada, 15 objeto.
fn mitades(i: u32) {
  // En las guías de RAM los 13 campos ya se escalaron al tope.
  let hechas = abs(v[i+24u]);
  let n = select(aj.muestras, hechas, aj.directo != 0u);
  let f = smoothstep(1.0, 4.0, aj.borroso * v[i+12u] / n);
  let tinte = mix(max(tres(i+3u) / n, vec3f(0.02)), vec3f(1.0), f);
  let impares = floor(hechas * 0.5);
  let a = tres(i+13u) / (hechas - impares);
  let b = select(a, tres(i+16u) / max(1.0, impares), impares > 0.0);
  let d = (a - b) / tinte;
  poner(i, tres(i) / n);
  poner(i+3u, tinte);
  poner(i+6u, tres(i+6u) / n);
  v[i+9u] /= n;
  // La media de dos poblaciones de tamaños p y q tiene varianza
  // estimada |a-b|² pq/(p+q)². La dispersión geométrica se calcula
  // antes de reutilizar el segundo momento de la distancia inversa.
  let inv = v[i+9u];
  let normal = tres(i+6u);
  let mixta = v[i+11u] / n > 1.0001 * inv * inv || dot(normal, normal) < 0.99;
  // Con cuatro muestras o menos por mitad se conserva la estimación
  // conservadora del procesador. A partir de ahí se reduce la holgura.
  let fiabilidad = smoothstep(8.0, 16.0, hechas);
  let factor = impares * (hechas - impares) / (hechas * hechas);
  v[i+10u] = dot(d, d) * mix(0.25, factor, fiabilidad);
  v[i+11u] = min(brillo(a), brillo(b));
  // El signo queda libre después de la última ronda adaptativa.
  v[i+12u] = select(hechas, -hechas, mixta);
  v[i+13u] = v[i+19u];
  v[i+14u] = v[i+20u];
  poner(i+15u, tres(i+21u));
}
fn misma(i: u32, j: u32, normal: vec3f, inv: f32) -> bool {
  if (v[i+13u] != v[j+13u] || v[i+14u] != v[j+14u]) { return false; }
  let precision_guia = smoothstep(8.0, 16.0, min(abs(v[i+12u]), abs(v[j+12u])));
  if (precision_guia > 0.0 && (v[i+12u] < 0.0) != (v[j+12u] < 0.0)) { return false; }
  if (abs(inv - v[j+9u]) > mix(0.04, 0.01, precision_guia) * max(inv, v[j+9u])) { return false; }
  let d = normal - tres(j+6u);
  return dot(d, d) <= mix(0.08, 0.01, precision_guia);
}
fn compatibles(i: u32, j: u32) -> bool { return misma(i, j, tres(i+6u), v[i+9u]); }

// 18 sale, 21 parte. Nadie escribe sobre un vecino.
fn pico(a: u32, h: u32, x: u32, y: u32, i: u32) {
  poner(i+18u, vec3f(0.0));
  poner(i+21u, vec3f(0.0));
  let b = brillo(tres(i));
  if (b <= 4.0 * v[i+11u] + 0.05) { return; }
  var suma = 0.0;
  var n = 0.0;
  for (var yy = margen(y, 9u); yy < min(y+10u, h); yy++) {
    for (var xx = margen(x, 9u); xx < min(x+10u, aj.w); xx++) {
      let j = a + 25u * (yy * aj.w + xx);
      if (j == i || !compatibles(i, j)) { continue; }
      suma += brillo(tres(j));
      n += 1.0;
    }
  }
  if (n < 2.0 || b <= 4.0 * suma / n + 0.05) { return; }
  let sale = tres(i) * (1.0 - max(v[i+11u], suma / n) / b);
  poner(i+18u, sale);
  poner(i+21u, sale / n);
}
fn preparar(a: u32, h: u32, x: u32, y: u32, i: u32) {
  var suma = 0.0;
  var n = 0.0;
  for (var yy = margen(y, 1u); yy < min(y+2u, h); yy++) {
    for (var xx = margen(x, 1u); xx < min(x+2u, aj.w); xx++) {
      let j = a + 25u * (yy * aj.w + xx);
      if (!compatibles(i, j) || brillo(tres(j+18u)) > 0.0) { continue; }
      suma += v[j+10u];
      n += 1.0;
    }
  }
  // Después de pico, llega solo necesita saber si salió luz. El mínimo
  // de las mitades (11) ya no se usa. No tocar 18..20 hasta la otra fase.
  if (aj.guardar != 0u) { v[i+11u] = select(0.0, 1.0, brillo(tres(i+18u)) > 0.0); }
  v[i+24u] = suma / max(1.0, n);
  poner(i, (tres(i) - tres(i+18u)) / tres(i+3u));
}
fn llega(x: u32, y: u32, i: u32) -> vec3f {
  var extra = vec3f(0.0);
  for (var yy = margen(y, 9u); yy < min(y+10u, aj.alto); yy++) {
    for (var xx = margen(x, 9u); xx < min(x+10u, aj.w); xx++) {
      let j = 25u * (yy * aj.w + xx);
      var sale = v[j+11u] > 0.0;
      if (aj.guardar == 0u) { sale = brillo(tres(j+18u)) > 0.0; }
      if (j != i && sale && compatibles(i, j)) { extra += tres(j+21u); }
    }
  }
  return extra;
}
fn distancia(i: u32, j: u32) -> f32 {
  let d = tres(i) - tres(j);
  return dot(d, d) / (v[i+24u] + v[j+24u] + 0.00000001);
}
fn parche(i: u32, j: u32, x: u32, y: u32, xx: u32, yy: u32, h: u32, hh: u32, factor: f32) -> f32 {
  let centro = distancia(i, j);
  if (centro > 16.0 * aj.fuerza * aj.fuerza) { return 0.0; }
  var suma = 0.0;
  var n = 0.0;
  for (var dy = 0u; dy < 3u; dy++) {
    if (min(y, yy)+dy < 1u || y+dy > h || yy+dy > hh) { continue; }
    for (var dx = 0u; dx < 3u; dx++) {
      if (min(x, xx)+dx < 1u || max(x, xx)+dx > aj.w) { continue; }
      let u = i + 25u * (dy * aj.w + dx) - 25u * (aj.w + 1u);
      let z = j + 25u * (dy * aj.w + dx) - 25u * (aj.w + 1u);
      if (!compatibles(i, u) || !compatibles(j, z)) { continue; }
      suma += distancia(u, z);
      n += 1.0;
    }
  }
  let costo = max(suma / n - 1.0, 0.0) + 0.05 * max(centro - 3.0, 0.0);
  return exp(-costo * factor / (aj.fuerza * aj.fuerza));
}
fn espacial(a: u32, h: u32, x: u32, y: u32, i: u32) -> vec3f {
  // Sumar diferencias conserva exactamente los parches constantes y evita
  // disparar el umbral de aislado por redondeo al dividir dos sumas.
  let origen = tres(i);
  var suma = vec3f(0.0);
  var peso = 1.0;
  var cerca = suma;
  var cuenta = 1.0;
  for (var yy = margen(y, 5u); yy < min(y+6u, h); yy++) {
    for (var xx = margen(x, 5u); xx < min(x+6u, aj.w); xx++) {
      let j = a + 25u * (yy * aj.w + xx);
      if (j == i || !compatibles(i, j)) { continue; }
      let f = parche(i, j, x, y, xx, yy, h, h, 1.0);
      let aporte = (tres(j) - origen) * f;
      suma += aporte;
      peso += f;
      if (xx+2u >= x && x+2u >= xx && yy+2u >= y && y+2u >= yy) {
        cerca += aporte;
        cuenta += f;
      }
    }
  }
  let corta = cerca / cuenta;
  let amplia = suma / peso;
  let d = corta - amplia;
  return origen + select(amplia, corta, dot(d, d) * cuenta > 2.5 * v[i+24u]);
}
fn filtrado(a: u32, h: u32, x: u32, y: u32, i: u32) -> vec3f {
  if (aj.guardar != 0u) { return tres(i+18u); }
  return espacial(a, h, x, y, i);
}
fn mezcla(i: u32) -> f32 {
  // La varianza local estabiliza la estimación de una sola pareja.
  // Sin diferencia entre las mitades de este punto manda el crudo.
  let fiabilidad = smoothstep(8.0, 16.0, abs(v[i+12u]));
  // Una sola pareja se parece por casualidad muchas veces: con ella sola quedaban puntos sin limpiar.
  let ruido = select(v[i+24u], mix(v[i+24u], min(v[i+24u], 4.0 * v[i+10u]), fiabilidad), aj.orilla == 0u);
  let relativa = ruido / (0.000001 + dot(tres(i), tres(i)));
  let medido = select(1.0, min(1.0, 128.0 / abs(v[i+12u])), aj.orilla == 3u);
  return min(1.0, aj.fuerza) * medido * smoothstep(0.000001, 0.0001, relativa * (1.0 + 3.0 * fiabilidad));
}

// Cada pose lleva cámara y luego las bases y orígenes de las piezas.
fn eje(k: u32) -> vec3f { return vec3f(poses[k], poses[k+1u], poses[k+2u]); }
fn girar(p: vec3f, k: u32) -> vec3f {
  let q = aj.pose + k;
  return eje(q) * dot(p, eje(k)) + eje(q+3u) * dot(p, eje(k+3u)) + eje(q+6u) * dot(p, eje(k+6u));
}
fn mover(p: vec3f, k: u32) -> vec3f { return eje(aj.pose+k+9u) + girar(p - eje(k+9u), k); }
fn vecina(i: u32, x: u32, y: u32, m: u32) {
  if (mezcla(i) <= 0.0) { return; }
  let cx = 0.5 * f32(aj.w);
  let cy = 0.5 * f32(aj.h);
  let sx = f32(x) + 0.5 - cx;
  let sy = f32(y) + 0.5 - cy;
  let escala = poses[12u] / cy;
  let rayo = normalize(eje(3u) + eje(6u) * (sx * escala) - eje(9u) * (sy * escala));
  var rumbo = rayo;
  var normal = -rayo;
  var inv = 0.0;
  var ax = 0.0;
  var ay = 0.0;
  let b = aj.pose;
  if (v[i+9u] > 0.0) {
    let pieza = u32(v[i+13u]);
    let reflejada = u32(v[i+14u]);
    let agua = reflejada == 16777215u;
    if (pieza == 0u || pieza > aj.piezas || (!agua && reflejada > aj.piezas)) { return; }
    let k = 13u + 12u * (pieza - 1u);
    normal = girar(tres(i+6u), k);
    let origen = eje(0u) + rayo / v[i+9u];
    var punto = mover(origen, k);
    if (agua) { punto = origen + tres(i+15u) * (poses[b+k+9u] - poses[k+9u]); }
    rumbo = punto - eje(b);
    if (!agua && reflejada > 0u) {
      // Compensa el desplazamiento del primer rayo y sigue la imagen virtual.
      if (length(normal) == 0.0) { return; }
      let antes = normalize(tres(i+6u));
      let obj = tres(i+15u);
      let inicial = obj - antes * (2.0 * dot(obj - origen, antes)) - eje(0u);
      let fondo = dot(inicial, eje(3u));
      if (fondo <= 0.0) { return; }
      ax = sx - dot(inicial, eje(6u)) / (escala * fondo);
      ay = sy + dot(inicial, eje(9u)) / (escala * fondo);
      let objeto = mover(obj, 13u + 12u * (reflejada - 1u));
      let cara = normalize(normal);
      let hacia = objeto - cara * (2.0 * dot(objeto - punto, cara)) - eje(b);
      if (abs(dot(hacia, cara)) < 0.000001) { return; }
      let u = dot(rumbo, cara) / dot(hacia, cara);
      if (u <= 0.0 || u >= 1.0) { return; }
      rumbo = hacia * u;
    }
    if (length(rumbo) < 0.001) { return; }
    inv = 1.0 / length(rumbo);
  }
  let z = dot(rumbo, eje(b+3u));
  if (z <= 0.0) { return; }
  let f = cy / (z * poses[b+12u]);
  let px = cx + ax + dot(rumbo, eje(b+6u)) * f;
  let py = cy + ay - dot(rumbo, eje(b+9u)) * f;
  if (px < 0.0 || px >= f32(aj.w) || py < f32(aj.otra) || py >= f32(aj.fin)) { return; }
  let xx = u32(px);
  let yy = u32(py) - aj.base;
  let j = aj.b + 25u * (yy * aj.w + xx);
  if (!misma(i, j, normal, inv) || distancia(i, j) > 8.0) { return; }
  let peso = parche(i, j, x, y-aj.inicio, xx, yy, aj.alto, aj.cantidad, 0.2);
  if (peso <= 0.0) { return; }
  let luz = filtrado(aj.b, aj.cantidad, xx, yy, j);
  let delta = tres(m) - luz;
  let aislado = tres(m) - tres(i);
  let limite = select(0.75, 3.0, dot(aislado, aislado) < 3.0e-16);
  if (dot(delta, delta) > limite * (v[i+24u] + v[j+24u]) + 0.00000001) { return; }
  poner(m+3u, tres(m+3u) + luz * peso);
  v[m+6u] += peso;
}

fn terminar(i: u32, m: u32, k: u32) {
  let crudo = tres(i);
  let limpio = tres(m+3u) / v[m+6u];
  let cambio = limpio - crudo;
  // Si la corrección excede el error de muestreo, su exceso estima
  // el sesgo del filtro. El 24 ya solo promedia puntos compatibles: en una
  // silueta no trae ruido del fondo.
  var margen2 = 4.0 * v[i+24u];
  if (aj.orilla == 0u) {
    let mixta = v[i+12u] < 0.0;
    let error2 = select(0.75 * v[i+24u] + 0.25 * v[i+10u], v[i+10u], mixta);
    margen2 = select(2.0, 0.5, mixta) * error2;
  }
  let confianza = select(min(1.0, margen2 / max(dot(cambio, cambio), 1.0e-16)), 1.0, aj.orilla >= 2u);
  let fiabilidad = smoothstep(8.0, 16.0, abs(v[i+12u]));
  let c = crudo + cambio * (mezcla(i) * mix(1.0, confianza, fiabilidad));
  let tinte = tres(i+3u);
  let extra = tres(m+7u);
  let luz = c * tinte + extra;
  resultado[3u*k] = luz.x;
  resultado[3u*k+1u] = luz.y;
  resultado[3u*k+2u] = luz.z;
  resultado[3u*aj.w*aj.h+k] = brillo(tres(i) * tinte + extra);
}
// Reducción en dos niveles, en orden fijo.
fn fila(y: u32) {
  var entrada = 0.0;
  var salida = 0.0;
  for (var x = 0u; x < aj.w; x++) {
    let k = y * aj.w + x;
    entrada += resultado[3u*aj.w*aj.h+k];
    salida += brillo(vec3f(resultado[3u*k], resultado[3u*k+1u], resultado[3u*k+2u]));
  }
  v[aj.filas+2u*y] = entrada;
  v[aj.filas+2u*y+1u] = salida;
}
fn compensar() {
  var entrada = 0.0;
  var salida = 0.0;
  for (var y = 0u; y < aj.h; y++) {
    entrada += v[aj.filas+2u*y];
    salida += v[aj.filas+2u*y+1u];
  }
  var escala = 1.0;
  if (salida > 0.0) {
    let q = entrada / salida;
    escala = clamp(1.0, 0.997 * q, 1.003 * q);
  }
  v[aj.filas] = escala;
}

@compute @workgroup_size(8, 8)
fn limpiar_video(@builtin(global_invocation_id) id: vec3u) {
  let x = id.x;
  let y = id.y + aj.salto;
  if (x >= aj.w || y >= aj.h) { return; }
  if (aj.fase >= 14u) {
    // Las guías directas ocupan todo el cuadro. Incluso un píxel sin
    // mezcla propia puede ser la proyección de otro con ruido.
    let a = select(0u, aj.b, aj.fase == 15u);
    let i = a + 25u * (y * aj.w + x);
    poner(i+18u, espacial(a, aj.h, x, y, i));
    return;
  }
  if (aj.fase >= 12u) { zonas(x, y); return; }
  if (aj.fase == 9u) { if (x == 0u) { fila(y); } return; }
  if (aj.fase == 10u) { if (x+y == 0u) { compensar(); } return; }
  if (aj.fase == 11u) {
    let o = 3u * (y * aj.w + x);
    for (var k = 0u; k < 3u; k++) { resultado[o+k] *= v[aj.filas]; }
    return;
  }
  if (aj.fase < 6u) {
    let a = select(0u, aj.b, aj.fase >= 3u);
    let h = select(aj.alto, aj.cantidad, aj.fase >= 3u);
    if (y >= h) { return; }
    let p = a + 25u * (y * aj.w + x);
    if (aj.fase % 3u == 0u) { mitades(p); }
    if (aj.fase % 3u == 1u) { pico(a, h, x, y, p); }
    if (aj.fase % 3u == 2u) { preparar(a, h, x, y, p); }
    return;
  }
  let linea = y + aj.desde;
  if (linea >= aj.hasta) { return; }
  let local_y = linea - aj.inicio;
  let i = 25u * (local_y * aj.w + x);
  let m = aj.medias + 10u * (y * aj.w + x);
  if (aj.fase == 6u) {
    var centro = tres(i);
    if (mezcla(i) > 0.0) { centro = filtrado(0u, aj.alto, x, local_y, i); }
    poner(m, centro);
    poner(m+3u, centro);
    v[m+6u] = 1.0;
    poner(m+7u, llega(x, local_y, i));
  }
  if (aj.fase == 7u) { vecina(i, x, linea, m); }
  if (aj.fase == 8u) { terminar(i, m, linea * aj.w + x); }
}
);
