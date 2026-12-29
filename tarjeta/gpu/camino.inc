// El camino de la luz completo en la tarjeta: rayo, material, lámpara, sombra y rebote, sin volver a la RAM entre pasos.
// Las mismas cuentas y los mismos números al azar que `Plato.exponer` y `Plato.camino` en `pantalla/trazador.blood`.
static const char *const CAMINO = TEXTO(
struct Pintada { m: Hecha, color: vec3f, metal: f32, luz: vec3f, aspereza: f32 }
struct Marco { x: vec3f, n0: u32, y: vec3f, n1: u32, z: vec3f, n2: u32, o: vec3f, n3: u32, centro: vec3f, n4: u32 }
struct Lampara { lugar: vec3f, radio: f32, hacia: vec3f, dentro: f32, tono: vec3f, fuera: f32, sol: u32, n0: u32, n1: u32, n2: u32 }
struct Claro { hacia: vec3f, lejos: f32, tono: vec3f, cerca: f32 }
struct Ajustes {
  desde: vec3f, alza: f32, frente: vec3f, aspecto: f32, derecha: vec3f, boca: f32, arriba: vec3f, foco: f32,
  ancho: u32, alto: u32, van: u32, cuantas: u32, fila: u32, filas: u32, luces: u32, claros: u32,
  semilla: vec2u, rebotes: u32, sin_mezcla: u32, punto: f32, tope: f32, densidad: f32, estrellas: f32,
  @si horizonte: vec3f, nebulosa: f32, cielo: vec3f, aires: u32, suelo: vec3f, primer_aire: u32, niebla: vec3f, nitido: u32
  @no horizonte: vec3f, nebulosa: f32, cielo: vec3f, n2: f32, suelo: vec3f, n3: f32, niebla: vec3f, n4: f32 @fin
}
@group(0) @binding(2) var<storage, read> normales: array<vec4f>;
@group(0) @binding(3) var<storage, read> pintadas: array<Pintada>;
@group(0) @binding(4) var<storage, read> marcos: array<Marco>;
@group(0) @binding(5) var<storage, read> lamparas: array<Lampara>;
@group(0) @binding(6) var<storage, read> claros: array<Claro>;
@group(0) @binding(7) var<storage, read_write> suma: array<f32>;
@group(0) @binding(8) var<uniform> aj: Ajustes;

const PI: f32 = 3.141592653589793;
struct Ejes { a: vec3f, b: vec3f }
fn ejes(n: vec3f) -> Ejes { let a = normalize(cross(select(vec3f(1.0, 0.0, 0.0), vec3f(0.0, 1.0, 0.0), abs(n.x) > 0.7), n)); return Ejes(a, cross(n, a)); }
fn disco(p: vec2f) -> vec2f { let g = 2.0 * PI * p.y; return sqrt(p.x) * vec2f(cos(g), sin(g)); }
fn brillo(c: vec3f) -> f32 { return dot(c, vec3f(0.2126, 0.7152, 0.0722)); }
fn margen(p: vec3f) -> f32 { return 0.0004 + 0.000002 * (abs(p.x) + abs(p.y) + abs(p.z)); }
fn smith(c: f32, alfa2: f32) -> f32 { return 2.0 * c / (c + sqrt(alfa2 + (1.0 - alfa2) * c * c)); }

struct Llega { mira: vec3f, largo: f32, tono: vec3f }
fn manda_luz(b: Lampara, mira: vec3f, largo: f32) -> vec3f {
  if (b.sol != 0u) { return b.tono; }
  let cerca = 100.0 / max(largo, 1.0);
  var cae = cerca * cerca;
  if (b.dentro > -1.5) { cae *= escalar(b.fuera, b.dentro, -dot(mira, b.hacia)); }
  return b.tono * cae;
}
fn desde_luz(b: Lampara, p: vec3f, azar: vec2f) -> Llega {
  let q = disco(azar) * b.radio;
  if (b.sol != 0u) { let e = ejes(b.hacia); return Llega(normalize(b.hacia + e.a * q.x + e.b * q.y), 1.0e30, b.tono); }
  let va = b.lugar - p; let e = ejes(normalize(va));
  let d = va + e.a * q.x + e.b * q.y;
  let largo = max(length(d), 0.001); let mira = d / largo;
  return Llega(mira, largo, manda_luz(b, mira, largo));
}
// Menos que 0 si el rayo no la cruza.
fn cruza(b: Lampara, p: vec3f, d: vec3f) -> f32 {
  if (b.sol != 0u) {
    let k = dot(d, b.hacia); if (k <= 0.0) { return -1.0; }
    let q = d / k - b.hacia; return select(-1.0, 1.0e30, dot(q, q) <= b.radio * b.radio);
  }
  let va = b.lugar - p; let k = dot(d, va); if (k <= 0.0) { return -1.0; }
  let largo = dot(va, va) / k; let q = d * largo - va;
  return select(-1.0, largo, dot(q, q) <= b.radio * b.radio);
}
fn densidad_luz(b: Lampara, p: vec3f, d: vec3f) -> f32 {
  let area = PI * b.radio * b.radio;
  if (!(area > 0.0)) { return 0.0; }
  if (b.sol != 0u) { let k = dot(d, b.hacia); return 1.0 / (area * k * k * k); }
  let va = b.lugar - p; let lejos2 = dot(va, va); let k = max(dot(d, va) / sqrt(lejos2), 0.000001);
  return lejos2 / (area * k * k * k);
}
fn peso_lampara(de_lampara: f32, de_rebote: f32) -> f32 { if (de_lampara > 0.0) { return de_lampara / (de_lampara + de_rebote / PI); } return 1.0; }

struct Superficie { n: vec3f, nv: f32, v: vec3f, alfa2: f32, difusa: vec3f, sale: f32, f0: vec3f }
struct Manda { mate: vec3f, seguido: f32, reflejo: vec3f }
fn manda(s: Superficie, hacia: vec3f, parte: f32) -> Manda {
  let nl = dot(s.n, hacia);
  if (nl <= 0.0) { return Manda(vec3f(0.0), 0.0, vec3f(0.0)); }
  let h = normalize(s.v + hacia);
  let t = 1.0 - clamp(dot(s.v, h), 0.0, 1.0);
  let fresnel = s.f0 + (1.0 - s.f0) * (t * t * t * t * t);
  // Con el seno se pierden menos cifras que con 1 menos el coseno: importa en lo muy pulido.
  let c = cross(s.n, h); let sen2 = clamp(dot(c, c), 0.0, 1.0);
  let d = s.alfa2 + (1.0 - s.alfa2) * sen2;
  let visto = s.alfa2 / (d * d) * s.sale / (4.0 * s.nv);
  return Manda(s.difusa * (1.0 - fresnel) * nl, parte * visto + (1.0 - parte) * nl, fresnel * (visto * smith(nl, s.alfa2)));
}
fn cara_vista(v: vec3f, alfa: f32, p: vec2f) -> vec3f {
  let e = normalize(vec3f(v.xy * alfa, v.z));
  let z = (1.0 - p.x) * (1.0 + e.z) - e.z;
  let r = sqrt(max(1.0 - z * z, 0.0)); let g = 2.0 * PI * p.y;
  return normalize(vec3f((r * cos(g) + e.x) * alfa, (r * sin(g) + e.y) * alfa, max(z + e.z, 0.0)));
}
fn fondo(d: vec3f) -> vec3f {
  var c = aj.horizonte + (select(aj.suelo, aj.cielo, d.z > 0.0) - aj.horizonte) * sqrt(abs(d.z));
  for (var i = 0u; i < aj.claros; i++) { let x = claros[i]; c += x.tono * escalar(x.lejos, x.cerca, dot(d, x.hacia)); }
  return c;
}
fn libre(p: vec3f, hacia: vec3f, largo: f32) -> bool { let e = margen(p); return !tapa(Rayo(p, e, hacia, min(largo - e, 1.0e30))); }

@si
// La receta de un material con historia también va al final de `pintadas`: primero el material sin tocar, con cuántos pasos lleva en `semilla`,
// y luego los pasos: `clase` es el tipo, `u` el eje, `v` la tinta, `escala` el ancho, `desgaste` la fuerza, `relieve` la profundidad y `semilla` la sal.
fn paso_en(i: u32) -> Paso { let m = pintadas[i].m; return Paso(m.u, m.clase, m.v, m.escala, m.desgaste, m.relieve, m.semilla); }
fn de_fabrica(receta: u32) -> Estado {
  let x = pintadas[receta]; let t = limitar(Toca(x.color, x.metal, x.aspereza, 0.0));
  return Estado(t, t, 0.0, 0.0, 0.0, 0u);
}
// Reconstruye el metal descubierto cuesta arriba.
fn escurrir(receta: u32, l: Lugar, fin: u32, e: Estado) -> f32 {
  let cuesta = l.arriba - l.n * dot(l.n, l.arriba); let paso = paso_en(fin);
  if (length(cuesta) < 0.001 || !desnudo(e) || dosis(paso) == 0.0) { return 0.0; }
  var aporte = 0.0;
  for (var k = 1u; k < 7u; k++) {
    var q = l;
    q.p = l.p + normalize(cuesta) * (paso.ancho * f32(k) * 0.5);
    var origen = de_fabrica(receta);
    for (var j = receta + 1u; j < fin; j++) { origen = aplicar(origen, q, paso_en(j), 0.0); }
    if (!desnudo(origen)) { break; }
    aporte = max(aporte, curva((intensidad(q, paso) - 0.42) * 2.0) * (1.0 - f32(k) / 7.0));
  }
  return aporte * length(cuesta);
}
fn historia(m: Hecha, q: vec3f, n: vec3f, arriba: vec3f, canto: f32) -> Toca {
  let k = m.escala / 50.0;
  let l = Lugar(q / k, clamp(canto, 0.0, 1.0), n, clamp(-canto, 0.0, 1.0), arriba);
  var e = de_fabrica(m.n1);
  let fin = m.n1 + 1u + pintadas[m.n1].m.semilla;
  for (var i = m.n1 + 1u; i < fin; i++) {
    let paso = paso_en(i);
    var aporte = 0.0;
    if (paso.tipo == 11u) { aporte = escurrir(m.n1, l, i, e); }
    e = aplicar(e, l, paso, aporte);
  }
  return Toca(e.visible.color, e.visible.metal, e.visible.aspereza, e.altura * k * m.relieve);
}

// El relieve que no cabe en un punto de la imagen: su pendiente media y cuánto varía ahí dentro. Ver `Zona.pendientes`.
const FINO: f32 = 0.015;
struct Varia { media: vec2f, xx: f32, xy: f32, yy: f32 }
fn proyectar(rayo: vec3f, paso: vec3f) -> vec2f { return paso.xy - rayo.xy * (paso.z / rayo.z); }
// La aspereza que da el mismo reflejo con esa variación; `v` ya lleva la fuerza.
fn ensanchar(base: f32, v: vec3f) -> f32 {
  if (v.x == 0.0 && v.y == 0.0 && v.z == 0.0) { return base; }
  let a = base * base * base * base;
  let xx = a + 2.0 * v.x; let yy = a + 2.0 * v.z; let xy = 2.0 * v.y;
  let mitad = (xx - yy) * 0.5; let largo = sqrt(mitad * mitad + xy * xy); let medio = (xx + yy) * 0.5;
  return sqrt(sqrt((clamp(medio + largo, 0.0, 1.0) + clamp(medio - largo, 0.0, 1.0)) * 0.5));
}
// La aspereza sobre una dirección después de sumarle lo que varía la pendiente hacia allá.
fn abierta(r: f32, v: vec3f, x: f32, y: f32) -> f32 {
  let suma = v.x * x * x + 2.0 * v.y * x * y + v.z * y * y;
  if (suma <= 0.0) { return r; }
  return min(sqrt(sqrt(r * r * r * r + 2.0 * suma)), 1.0);
}
@fin

@si
fn fondo_de_camara(d: vec3f) -> vec3f {
  var c = fondo(d);
  if (aj.nebulosa > 0.0) { c += nebulosa(d) * aj.nebulosa; }
  if (aj.estrellas > 0.0) { c += estrellas(d) * aj.estrellas; }
  return c;
}
@fin

struct Choque { p: vec3f, cara: vec3f, n: vec3f, t: Toca, luz: vec3f @si , clase: u32, pieza: u32, gana: f32, varia: vec3f, eu: vec3f, ev: vec3f @fin }
fn gira(m: Marco, v: vec3f) -> vec3f { return m.x * v.x + m.y * v.y + m.z * v.z; }
fn vuelve(m: Marco, v: vec3f) -> vec3f { return vec3f(dot(v, m.x), dot(v, m.y), dot(v, m.z)); }
@si
fn astro_de(m: Marco, desde_centro: vec3f, n: vec3f, d: vec3f, lejos: f32) -> Astro {
  var sol = vec3f(0.0);
  for (var i = 0u; i < aj.luces; i++) { if (lamparas[i].sol != 0u) { sol = normalize(vuelve(m, lamparas[i].hacia)); break; } }
  return Astro(sol, lejos * aj.punto / (max(0.05, abs(dot(n, d))) * max(0.000001, length(desde_centro))));
}
// El aire de los planetas que cruza la mirada. Cada uno va al final de `marcos`: `o` es su centro, `x` su radio y su grueso y `n0` su pieza.
fn aire(o: vec3f, d: vec3f, t: f32) -> vec3f {
  var luz = vec3f(0.0);
  if (aj.luces == 0u) { return luz; }
  for (var i = 0u; i < aj.aires; i++) {
    let a = marcos[aj.primer_aire + i]; let radio = a.x.x; let grueso = a.x.y;
    let hasta = a.o - o; let va = dot(hasta, d);
    if (va <= 0.0 || t < va - radio * 1.05) { continue; }
    let pasa = d * va - hasta; let alto = length(pasa) - radio;
    var espesor = 0.0; var donde = vec3f(0.0);
    if (alto > 0.0 || t > va) { espesor = exp(-max(alto, 0.0) / grueso); donde = normalize(pasa); }
    else {
      let entra = va - sqrt(max(radio * radio - (alto + radio) * (alto + radio), 0.0));
      donde = normalize(d * entra - hasta);
      espesor = min(1.0, 0.06 + pow(1.0 - clamp(-dot(donde, d), 0.0, 1.0), 3.2));
    }
    if (espesor < 0.0005) { continue; }
    let x = desde_luz(lamparas[0], a.o + donde * radio, vec2f(0.0, 0.0));
    let sol = dot(donde, x.mira);
    let tarde = escalar(0.25, -0.1, sol);
    luz += vec3f(0.16 + 0.35 * tarde, 0.4 + 0.05 * tarde, 1.0 - 0.45 * tarde) * x.tono * (espesor * escalar(-0.22, 0.5, sol) * 0.42);
  }
  return luz;
}
@fin
fn chocar(k: u32, o: vec3f, d: vec3f, lejos: f32, veta: bool, relieve: bool @si , h: vec2u, dado: u32 @fin ) -> Choque {
  let f = triangulos[k];
  let g = cross(f.u, f.v); let cara = normalize(g);
  var ap = o - f.p + d * lejos;
  ap -= cara * dot(ap, cara);
  let gg = dot(g, g);
  let wb = clamp(dot(cross(ap, f.v), g) / gg, 0.0, 1.0);
  let wc = clamp(dot(cross(f.u, ap), g) / gg, 0.0, 1.0);
  let na = normales[f.id * 3u].xyz; let nb = normales[f.id * 3u + 1u].xyz; let nc = normales[f.id * 3u + 2u].xyz;
  var n = normalize(na * (1.0 - wb - wc) + nb * wb + nc * wc);
  let p = f.p + ap;
  let pinta = pintadas[f.x];
  let base = Toca(pinta.color, pinta.metal, pinta.aspereza, 0.0);
  var t = base;
  @si
  // `gana` es la aspereza que suma el relieve lejano; lo que varía la pendiente va en `varia` sobre `eu` y `ev`.
  var gana = 0.0; var varia = vec3f(0.0); var eu = cara; var ev = cara;
  if ((pinta.m.clase == 6u || pinta.m.clase == 15u) && veta) {
    let marco = marcos[f.y];
    let q = vuelve(marco, p - marco.o) - marco.centro; let local = vuelve(marco, n); let e = ejes(local);
    let paso = select(0.0, max(lejos * aj.punto * 0.8, 0.015), relieve && pinta.m.relieve > 0.0);
    let g = globo(pinta.m, base, q, e.a, e.b, paso, astro_de(marco, q, n, d, lejos));
    t = g.t;
    if (paso > 0.0) { n = gira(marco, normalize(local - e.a * clamp((g.hu - t.alto) / paso, -1.5, 1.5) - e.b * clamp((g.hv - t.alto) / paso, -1.5, 1.5))); }
  } else
  @fin
  if (pinta.m.clase != 0u && veta) {
    let marco = marcos[f.y];
    var q = vuelve(marco, p - marco.o);
    let canto = clamp((1.0 - max(dot(n, na), max(dot(n, nb), dot(n, nc)))) * 9.0, 0.0, 1.0);
    let local = vuelve(marco, n);
    if (pinta.m.clase == 9u @si || pinta.m.clase == 7u || pinta.m.clase == 14u @fin) { q -= marco.centro; }
    @si
    // El material se mira en una sola vuelta: primero el punto y luego lo que hace falta para su pendiente. Así el programa lleva
    // una copia de cada material y se prepara antes. `n2` y `n3` de cada pieza son los puntos y la fuerza del relieve lejano.
    let e = ejes(local); let arriba = vuelve(marco, vec3f(0.0, 0.0, 1.0)); let hay = relieve && pinta.m.relieve > 0.0;
    let ancho = lejos * aj.punto; var pasa = 0.0; var paso = max(ancho * 0.8, FINO); var veces = select(1u, 3u, hay);
    var dx = vec2f(0.0, 0.0); var dy = vec2f(0.0, 0.0); var giro = 0.0;
    if (hay && marco.n2 != 0u) { pasa = bitcast<f32>(marco.n3) * escalar(0.02, 0.08, ancho); }
    let atajos = pinta.m.clase != 14u && (pinta.m.n1 & 1u) != 0u;
    let deriv = deriva(pinta.m);
    let azar32 = pinta.m.clase != 14u && (pinta.m.n1 & 4u) != 0u;
    // Con relieve lejano la vuelta cero solo pinta. Cada punto de la
    // huella aporta una pendiente, calculada en una o tres vueltas.
    let juntas = hay && (deriv || atajos);
    let por_punto = select(3u, 1u, juntas);
    if (juntas) { veces = 1u; }
    if (pasa > 0.0) {
      paso = FINO; veces = 1u + marco.n2 * por_punto; giro = par(h, dado, 1100u).x;
      let va = vuelve(marco, d); let mira = ejes(va);
      var rayo = vec3f(dot(va, e.a), dot(va, e.b), dot(va, local));
      if (abs(rayo.z) < 0.08) { rayo.z = select(0.08, -0.08, rayo.z < 0.0); }
      dx = proyectar(rayo, vec3f(dot(mira.a, e.a), dot(mira.a, e.b), dot(mira.a, local)) * ancho);
      dy = proyectar(rayo, vec3f(dot(mira.b, e.a), dot(mira.b, e.b), dot(mira.b, local)) * ancho);
    }
    var r = Varia(vec2f(0.0, 0.0), 0.0, 0.0, 0.0); var lugar = q; var alto = 0.0; var hu = 0.0;
    for (var vuelta = 0u; vuelta < veces; vuelta++) {
      var i = 0u; var cual = vuelta;
      if (pasa > 0.0 && vuelta > 0u) {
        i = (vuelta - 1u) / por_punto; cual = vuelta - 1u - i * por_punto;
        if (cual == 0u) {
          let sale = sqrt(-2.0 * log(max(1.0 - (f32(i) + par(h, dado, 1101u + i).x) / f32(marco.n2), 1.0e-9))) * 0.2886751345948129;
          let g = 2.0 * PI * (giro + f32(i) * 0.6180339887498949);
          let corre = (dx * cos(g) + dy * sin(g)) * sale;
          lugar = q + e.a * corre.x + e.b * corre.y;
        }
      }
      var va = vec2f(0.0);
      if (juntas && (pasa == 0.0 || vuelta > 0u)) {
        if (deriv) {
          let tg = en_grad(pinta.m, base, lugar, local, n.z, canto, vuelta > 0u);
          if (vuelta == 0u) { t = tg.t; }
          va = vec2f(clamp(dot(tg.grad, e.a), -1.5, 1.5), clamp(dot(tg.grad, e.b), -1.5, 1.5));
        } else {
          let g3 = en3_atajos(pinta.m, base, lugar, lugar + e.a * paso, lugar + e.b * paso, local, n.z, canto, vuelta > 0u);
          if (vuelta == 0u) { t = g3.t; }
          va = vec2f(clamp((g3.hu - g3.t.alto) / paso, -1.5, 1.5), clamp((g3.hv - g3.t.alto) / paso, -1.5, 1.5));
        }
      } else {
        var aqui = lugar;
        if (cual == 1u) { aqui += e.a * paso; }
        if (cual == 2u) { aqui += e.b * paso; }
        var x = base;
        if (pinta.m.clase == 14u) { x = historia(pinta.m, aqui, local, arriba, canto); }
        else if (atajos || azar32) { x = en_atajos(pinta.m, base, aqui, local, n.z, canto, vuelta > 0u); }
        else { x = en(pinta.m, base, aqui, local, n.z, canto, vuelta > 0u); }
        if (vuelta == 0u) { t = x; }
        if (cual == 0u) { alto = x.alto; continue; }
        if (cual == 1u) { hu = clamp((x.alto - alto) / paso, -1.5, 1.5); continue; }
        va = vec2f(hu, clamp((x.alto - alto) / paso, -1.5, 1.5));
      }
      let antes = va - r.media; r.media += antes / f32(i + 1u);
      let queda = va - r.media;
      r.xx += antes.x * queda.x; r.xy += antes.x * queda.y; r.yy += antes.y * queda.y;
    }
    if (hay) { n = gira(marco, normalize(local - e.a * r.media.x - e.b * r.media.y)); }
    if (pasa > 0.0) {
      varia = vec3f(r.xx, r.xy, r.yy) * (pasa / f32(marco.n2)); eu = gira(marco, e.a); ev = gira(marco, e.b);
      let propia = max(t.aspereza, 0.045);
      t.aspereza = ensanchar(propia, varia); gana = t.aspereza - propia;
    }
    @no
    if (deriva(pinta.m) && relieve && pinta.m.relieve > 0.0) {
      let e = ejes(local);
      let tg = en_grad(pinta.m, base, q, local, n.z, canto, false);
      t = tg.t;
      let du = clamp(dot(tg.grad, e.a), -1.5, 1.5); let dv = clamp(dot(tg.grad, e.b), -1.5, 1.5);
      n = gira(marco, normalize(local - e.a * du - e.b * dv));
    } else if ((pinta.m.n1 & 1u) != 0u) {
      if (relieve && pinta.m.relieve > 0.0) {
        let paso = max(lejos * aj.punto * 0.8, 0.015);
        let e = ejes(local);
        let g3 = en3_atajos(pinta.m, base, q, q + e.a * paso, q + e.b * paso, local, n.z, canto, false);
        t = g3.t;
        let du = clamp((g3.hu - t.alto) / paso, -1.5, 1.5); let dv = clamp((g3.hv - t.alto) / paso, -1.5, 1.5);
        n = gira(marco, normalize(local - e.a * du - e.b * dv));
      } else { t = en_atajos(pinta.m, base, q, local, n.z, canto, false); }
    } else if ((pinta.m.n1 & 4u) != 0u) {
      t = en_atajos(pinta.m, base, q, local, n.z, canto, false);
      if (relieve && pinta.m.relieve > 0.0) {
        let paso = max(lejos * aj.punto * 0.8, 0.015);
        let e = ejes(local);
        let hu = en_atajos(pinta.m, base, q + e.a * paso, local, n.z, canto, true).alto;
        let hv = en_atajos(pinta.m, base, q + e.b * paso, local, n.z, canto, true).alto;
        let du = clamp((hu - t.alto) / paso, -1.5, 1.5); let dv = clamp((hv - t.alto) / paso, -1.5, 1.5);
        n = gira(marco, normalize(local - e.a * du - e.b * dv));
      }
    } else {
      t = en(pinta.m, base, q, local, n.z, canto, false);
      if (relieve && pinta.m.relieve > 0.0) {
        let paso = max(lejos * aj.punto * 0.8, 0.015);
        let e = ejes(local);
        let hu = en(pinta.m, base, q + e.a * paso, local, n.z, canto, true).alto;
        let hv = en(pinta.m, base, q + e.b * paso, local, n.z, canto, true).alto;
        let du = clamp((hu - t.alto) / paso, -1.5, 1.5); let dv = clamp((hv - t.alto) / paso, -1.5, 1.5);
        n = gira(marco, normalize(local - e.a * du - e.b * dv));
      }
    }
    @fin
  }
  let de_frente = -dot(n, d);
  if (de_frente < 0.02) { n = normalize(n - d * (0.02 - de_frente)); }
  return Choque(p, cara, n, t, pinta.luz @si , pinta.m.clase, f.y, gana, varia, eu, ev @fin );
}

@si
// El brillo de una pieza va al final de `pintadas`, con otros nombres: `clase` es cuál (1 cepillado, 2 raso, 3 tela, 4 cera), `u` el eje,
// `v` el tono, `w` el alcance, `escala` el hilo, `semilla` si da vuelta, `relieve` la fuerza, `desgaste` la parte y `polvo` el barniz.
fn lustre_de(m: Hecha, marco: Marco, c: Choque) -> Lustre {
  let n = c.n; let p = c.p; let t = c.t;
  var hilo = m.u;
  if (m.semilla != 0u) { hilo = cross(m.u, vuelve(marco, p - marco.o) - marco.centro); }
  hilo = gira(marco, hilo);
  var x = hilo - n * dot(hilo, n);
  if (length(x) > 0.0001) { x = normalize(x); } else { x = ejes(n).a; }
  let r = max(t.aspereza - c.gana, 0.045); let k = sqrt(sqrt(1.0 - 0.96 * m.escala)); let y = cross(n, x);
  let rx = abierta(r * k, c.varia, dot(x, c.eu), dot(x, c.ev)); let ry = abierta(min(r / k, 1.0), c.varia, dot(y, c.eu), dot(y, c.ev));
  let color = clamp(t.color, vec3f(0.0), vec3f(1.0));
  var b = Lustre(x, m.relieve, y, m.desgaste, m.v, 0.0, color, m.polvo, vec3f(0.0), 0u, anchos_de(rx, ry));
  // Donde asoma pintura u óxido no hay metal que cepillar.
  if (m.clase == 1u) { b.con = m.relieve * clamp(t.metal, 0.0, 1.0); b.parte = 1.0; b.f0 = color; b.color = vec3f(0.0); b.espejo = 1u; }
  if (m.clase == 3u) { b.parte = 0.0; b.pelo = m.desgaste; b.tono = m.v; }
  return b;
}
fn dentro_de(b: Lustre, n: vec3f, d: vec3f) -> vec3f { return vec3f(dot(d, b.x), dot(d, b.y), dot(d, n)); }
fn manda_piel(b: Lustre, s: Superficie, hacia: vec3f, parte: f32) -> Manda {
  if (b.con == 0.0) { return manda(s, hacia, parte); }
  if (dot(s.n, hacia) <= 0.0) { return Manda(vec3f(0.0), 0.0, vec3f(0.0)); }
  let suyo = lustre_manda(b, dentro_de(b, s.n, s.v), dentro_de(b, s.n, hacia));
  var m = Manda(vec3f(0.0), 0.0, vec3f(0.0));
  if (b.con < 1.0) { m = manda(s, hacia, parte); }
  let resto = 1.0 - b.con;
  m = Manda(m.mate * resto, m.seguido * resto + suyo.seguido * b.con, m.reflejo * resto);
  if (b.espejo != 0u) { m.reflejo += suyo.luz * b.con; } else { m.mate += suyo.luz * b.con; }
  return m;
}
@fin

struct Prueba { mira: vec3f, hasta: f32, tono: vec3f, peso: f32 }
struct Camino { luz: vec3f, lejos: f32, color: vec3f, mira: vec3f }
var<private> pruebas: array<Prueba, 8>;
var<private> cruzadas: array<Prueba, 8>;
fn topar(c: vec3f) -> vec3f { let m = max(c.x, max(c.y, c.z)); if (m > aj.tope) { return c * (aj.tope / m); } return c; }
fn aporta(c: vec3f, b: u32) -> vec3f { if (b == 0u) { return c; } return topar(c); }

fn camino(desde: vec3f, hacia: vec3f, h: vec2u, k: u32) -> Camino {
  var o = desde; var d = hacia; var luz = vec3f(0.0);
  var s = Camino(vec3f(0.0), 1.0e6, vec3f(1.0), -hacia);
  var paso = vec3f(1.0); var luce = vec3f(1.0); var espejo = true; var cuantas_cruza = 0u;
  let n = aj.luces;
  for (var b = 0u; b <= aj.rebotes; b++) {
    let golpe = elegir(Rayo(o, select(margen(o), 0.001, b == 0u), d, LEJOS));
    let hay = golpe.id != NADA;
    let lejos = select(1.0e30, golpe.t, hay);
    if (b == 0u && aj.densidad > 0.0) {
      let largo = min(lejos, 3000.0); let azar = par(h, k, 2u); let va = azar.x * largo; let p = o + d * va;
      if (n > 0u) {
        let cual = min(u32(azar.y * f32(n)), n - 1u);
        let x = desde_luz(lamparas[cual], p, par(h, k, 3u));
        if (brillo(x.tono) > 0.0001 && libre(p, x.mira, x.largo)) {
          let motas = 1.0 + 0.8 * nubes(p * 0.035, 3u, 400u);
          luz += aj.niebla * x.tono * (aj.densidad * largo * motas * exp(-aj.densidad * va) * 0.3 * f32(n));
        }
      }
      paso *= exp(-aj.densidad * largo);
    }
    @si
    if (b == 0u && aj.aires > 0u) { luz += aire(o, d, lejos); }
    @fin
    var es_foco = false;
    for (var i = 0u; i < cuantas_cruza; i++) {
      let x = cruzadas[i];
      if (hay && lejos <= x.hasta - margen(o)) { continue; }
      luz += aporta(x.tono, b - 1u);
      if (lejos - x.hasta < x.peso) { es_foco = true; }
    }
    cuantas_cruza = 0u;
    if (!hay) {
      @si
      if (b == 0u) { luz += paso * fondo_de_camara(d); break; }
      @fin
      luz += aporta(paso * fondo(d), b); break;
    }
    var c = chocar(golpe.k, o, d, lejos, b == 0u || espejo, b == 0u @si , h, k @fin );
    let brilla = brillo(c.luz) > 0.0;
    if (brilla && !es_foco) { luz += aporta(select(luce, paso, b == 0u) * c.luz, b); }
    let v = -d; var nv = max(dot(c.n, v), 0.0001); let r = max(0.045, c.t.aspereza); let alfa2 = r * r * r * r;
    var f0 = vec3f(0.04 * (1.0 - c.t.metal)) + c.t.color * c.t.metal;
    var sup = Superficie(c.n, nv, v, alfa2, c.t.color * (1.0 - c.t.metal), smith(nv, alfa2), f0);
    if (b == 0u) { s.color = select(sup.difusa + f0, vec3f(1.0), brilla); s.mira = c.n; s.lejos = lejos; }
    var p = c.p; let toca_par = 4u + b * 5u;
    let otras = par(h, k, toca_par + 1u); let decide = par(h, k, toca_par + 3u);
    @si
    var piel = sin_lustre(); var capa = 0.0;
    if (pintadas[triangulos[golpe.k].x].m.n0 != 0u) {
      let suyo = pintadas[pintadas[triangulos[golpe.k].x].m.n0].m;
      capa = par(h, k, toca_par + 4u).y;
      if (suyo.clase == 4u) {
        // Una parte de la luz entra, camina y sale por otro punto. Lo que se refleja encima no cambia.
        let roce = f0 + (1.0 - f0) * quinta(nv);
        let opaca = brillo(sup.difusa);
        var entra = 0.0;
        if (opaca > 0.0001) { entra = suyo.relieve * clamp(opaca / (opaca + brillo(roce)), 0.1, 0.9); }
        if (capa < entra) {
          let va = cera_camina(sup.difusa, suyo.w, capa / entra, par(h, k, 1000u + b));
          paso *= va.luz * (1.0 - roce) * (suyo.relieve / (va.densidad * entra));
          // Busca desde afuera hacia adentro la misma pieza. Si por ahí no hay, sale por donde entró.
          let lados = ejes(c.cara); let alza = length(va.punto) + 0.01; let baja = -c.cara;
          let alto = p + lados.a * va.punto.x + lados.b * va.punto.y + c.cara * alza;
          let pieza = triangulos[golpe.k].y;
          var cerca = 0.0;
          for (var i = 0u; i < 4u; i++) {
            let otro = elegir(Rayo(alto, cerca, baja, 2.0 * alza));
            if (otro.id == NADA) { break; }
            if (triangulos[otro.k].y == pieza) { c = chocar(otro.k, alto, baja, otro.t, false, false, h, k); p = c.p; break; }
            cerca = otro.t + margen(alto);
          }
          if (dot(c.n, c.cara) <= 0.02) { c.n = c.cara; }
          let e = ejes(c.n);
          piel.x = e.a; piel.y = e.b; piel.con = 1.0; piel.color = vec3f(1.0);
          sup = Superficie(c.n, 1.0, c.n, 1.0, vec3f(1.0), 1.0, vec3f(0.0));
          nv = 1.0; f0 = vec3f(0.0);
        } else {
          paso /= 1.0 - entra;
          sup.difusa *= 1.0 - suyo.relieve;
        }
      } else { piel = lustre_de(suyo, marcos[triangulos[golpe.k].y], c); }
    }
    @fin
    let lado = 1.0 - min(nv, 1.0);
    let borde = f0 + (1.0 - f0) * (lado * lado * lado * lado * lado * (1.0 - r * 0.7));
    let mate = brillo(sup.difusa);
    let parte = select(clamp(brillo(borde) / (brillo(borde) + mate), 0.12, 0.9), 1.0, mate <= 0.0001);
    @si
    var con_aire = false; var alza = vec3f(0.0);
    for (var i = 0u; i < aj.aires; i++) { let a = marcos[aj.primer_aire + i]; if (a.n0 == c.pieza) { con_aire = true; alza = normalize(p - a.o); break; } }
    // En el espacio algo chico no le hace sombra a un planeta lejano.
    let lejano = aj.nitido != 0u && (c.clase == 6u || c.clase == 15u);
    @fin
    let mezcla = b < aj.rebotes && aj.sin_mezcla == 0u @si && !con_aire && !lejano @fin;
    let primera_otra = select(0u, 1u, b == 0u);
    var total = 0.0;
    for (var i = 0u; i < n; i++) {
      var azar = otras;
      if (b == 0u && i == 0u) { azar = par(h, k, toca_par); }
      @si
      var x = desde_luz(lamparas[i], p, azar);
      if (con_aire && lamparas[i].sol != 0u) { x.tono *= atardecer(dot(alza, x.mira)); }
      @no
      let x = desde_luz(lamparas[i], p, azar);
      @fin
      pruebas[i].peso = 0.0;
      if (dot(c.n, x.mira) <= 0.0 || dot(c.cara, x.mira) <= 0.0 || brillo(x.tono) < 0.00001) { continue; }
      let sale = @si manda_piel(piel, sup, x.mira, parte) @no manda(sup, x.mira, parte) @fin;
      var llega = paso * (sale.mate + sale.reflejo) * x.tono;
      if (mezcla) { llega *= peso_lampara(densidad_luz(lamparas[i], p, x.mira), sale.seguido); }
      let peso = brillo(llega);
      pruebas[i] = Prueba(x.mira, x.largo, llega, peso);
      if (i >= primera_otra) { total += peso; }
    }
    if (b == 0u && n > 0u && pruebas[0].peso > 0.00001) {
      if ( @si (lejano && lamparas[0].sol != 0u) || @fin libre(p, pruebas[0].mira, pruebas[0].hasta)) { luz += pruebas[0].tono; }
    }
    if (total > 0.00001) {
      var cae = decide.x * total; var cual = n;
      for (var i = primera_otra; i < n; i++) { let peso = pruebas[i].peso; if (peso > 0.0) { cual = i; cae -= peso; if (cae <= 0.0) { break; } } }
      if (cual < n) { let x = pruebas[cual]; if ( @si (lejano && lamparas[cual].sol != 0u) || @fin libre(p, x.mira, x.hasta)) { luz += aporta(x.tono * (total / x.peso), b); } }
    }
    if (b == aj.rebotes) { break; }
    let azar = par(h, k, toca_par + 2u); let e = ejes(c.n);
    @si
    // Primero se ve si toca el brillo propio; lo que queda del número decide lo demás.
    var resta = decide.y; var propio = false;
    if (piel.con > 0.0) {
      propio = decide.y < piel.con;
      if (propio) { resta = decide.y / piel.con; } else { resta = (decide.y - piel.con) / (1.0 - piel.con); }
    }
    espejo = resta < parte;
    @no
    espejo = decide.y < parte;
    @fin
    var rumbo: vec3f;
    @si
    if (propio) {
      espejo = piel.espejo != 0u;
      let q = lustre_rumbo(piel, dentro_de(piel, c.n, sup.v), capa, resta, azar);
      rumbo = normalize(piel.x * q.x + piel.y * q.y + c.n * q.z);
    } else
    @fin
    if (espejo) {
      let ve = vec3f(dot(e.a, v), dot(e.b, v), nv);
      let cara = cara_vista(ve, r * r, azar); let m = cara * (2.0 * dot(ve, cara)) - ve;
      rumbo = normalize(e.a * m.x + e.b * m.y + c.n * m.z);
    } else { let q = disco(azar); rumbo = normalize(e.a * q.x + e.b * q.y + c.n * sqrt(max(1.0 - azar.x, 0.0))); }
    if (dot(c.n, rumbo) <= 0.0 || dot(c.cara, rumbo) <= 0.0) { break; }
    let sale = @si manda_piel(piel, sup, rumbo, parte) @no manda(sup, rumbo, parte) @fin;
    if (!(sale.seguido > 0.0)) { break; }
    if (mezcla) {
      for (var i = 0u; i < n; i++) {
        let l = lamparas[i]; let hasta = cruza(l, p, rumbo);
        if (hasta < 0.0) { continue; }
        let tono = paso * (sale.mate + sale.reflejo) * manda_luz(l, rumbo, hasta) * peso_lampara(densidad_luz(l, p, rumbo), sale.seguido);
        if (brillo(tono) > 0.0) { cruzadas[cuantas_cruza] = Prueba(rumbo, hasta, tono, l.radio * 2.0); cuantas_cruza++; }
      }
    }
    luce = select(vec3f(0.0), paso * sale.reflejo / sale.seguido, r < 0.6);
    espejo = espejo && r < 0.6;
    paso = paso * (sale.mate + sale.reflejo) / sale.seguido;
    d = rumbo; o = p;
    let queda = max(paso.x, max(paso.y, paso.z));
    if (b >= 1u && queda < 0.25) {
      let sigue = max(queda * 4.0, 0.05);
      if (par(h, k, toca_par + 4u).x > sigue) { break; }
      paso /= sigue; luce /= sigue;
      for (var i = 0u; i < cuantas_cruza; i++) { cruzadas[i].tono /= sigue; }
    }
    if (!(queda > 0.0)) { break; }
  }
  s.luz = luz;
  return s;
}
fn borde_de(x: f32) -> f32 { return select(1.0 - sqrt(max(2.0 - 2.0 * x, 0.0)), sqrt(2.0 * x) - 1.0, x < 0.5); }

@compute @workgroup_size(8, 8)
fn exponer(@builtin(global_invocation_id) id: vec3u) {
  let x = id.x; let fila = id.y + aj.fila;
  if (x >= aj.ancho || fila >= aj.alto || id.y >= aj.filas) { return; }
  let lugar = fila * aj.ancho + x;
  let h = revolver(por64(vec2u(lugar, 0u), vec2u(0x7f4a7c15u, 0x9e3779b9u)) ^ aj.semilla);
  // Se sigue la suma que ya había: así el redondeo no depende de en cuántos envíos se repartan las muestras.
  var va: array<f32, 13>;
  for (var i = 0u; i < 13u; i++) { va[i] = suma[lugar * 13u + i]; }
  for (var k = aj.van; k < aj.van + aj.cuantas; k++) {
    let corre_borde = par(h, k, 0u);
    let px = ((f32(x) + 0.5 + borde_de(corre_borde.x) * 0.85) / f32(aj.ancho) * 2.0 - 1.0) * aj.aspecto * aj.alza;
    let py = (1.0 - (f32(fila) + 0.5 + borde_de(corre_borde.y) * 0.85) / f32(aj.alto) * 2.0) * aj.alza;
    var d = aj.frente + aj.derecha * px + aj.arriba * py;
    var o = aj.desde;
    if (aj.boca > 0.0) { let q = disco(par(h, k, 1u)) * aj.boca; let sale = aj.derecha * q.x + aj.arriba * q.y; o += sale; d -= sale / aj.foco; }
    let r = camino(o, normalize(d), h, k);
    let bien = brillo(r.luz);
    // Un infinito o algo que no es número no se suma, como en el procesador.
    if ((bitcast<u32>(bien) & 0x7fffffffu) >= 0x7149f2cau) { continue; }
    let cerca = 1.0 / clamp(r.lejos, 0.001, 1.0e6);
    va[0] += r.luz.x; va[1] += r.luz.y; va[2] += r.luz.z;
    va[3] += r.color.x; va[4] += r.color.y; va[5] += r.color.z;
    va[6] += r.mira.x; va[7] += r.mira.y; va[8] += r.mira.z;
    va[9] += cerca; va[10] += bien * bien / max(brillo(r.color), 0.02); va[11] += cerca * cerca; va[12] += abs(1.0 - aj.foco * cerca);
  }
  for (var i = 0u; i < 13u; i++) { suma[lugar * 13u + i] = va[i]; }
}
);
