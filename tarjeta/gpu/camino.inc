// El camino de la luz completo en la tarjeta: rayo, material, lámpara, sombra y rebote, sin volver a la RAM entre pasos.
// Las mismas cuentas y los mismos números al azar que `Plato.exponer` y `Plato.camino` en `pantalla/trazador.blood`.
TEXTO(
struct Pintada { m: Hecha, color: vec3f, metal: f32, luz: vec3f, aspereza: f32 }
struct Marco { x: vec3f, n0: u32, y: vec3f, n1: u32, z: vec3f, n2: u32, o: vec3f, n3: u32, centro: vec3f, n4: u32 }
struct Lampara { lugar: vec3f, radio: f32, hacia: vec3f, dentro: f32, tono: vec3f, fuera: f32, sol: u32, n0: u32, n1: u32, n2: u32 }
struct Claro { hacia: vec3f, lejos: f32, tono: vec3f, cerca: f32 }
struct Ajustes {
  desde: vec3f, alza: f32, frente: vec3f, aspecto: f32, derecha: vec3f, boca: f32, arriba: vec3f, foco: f32,
  ancho: u32, alto: u32, van: u32, cuantas: u32, fila: u32, filas: u32, luces: u32, claros: u32,
  semilla: vec2u, rebotes: u32, sin_mezcla: u32, punto: f32, tope: f32, densidad: f32, n0: f32,
  horizonte: vec3f, n1: f32, cielo: vec3f, n2: f32, suelo: vec3f, n3: f32, niebla: vec3f, n4: f32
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
)
#ifdef CONTAR
TEXTO(
var<private> conteo: array<u32, 8>;
)
#endif
TEXTO(
fn libre(p: vec3f, hacia: vec3f, largo: f32) -> bool {
  let e = margen(p);
)
#ifdef CONTAR
TEXTO(
  let libre_de_sombra = !tapa(Rayo(p, e, hacia, min(largo - e, 1.0e30)));
  conteo[2]++;
  if (!libre_de_sombra) { conteo[7]++; }
  return libre_de_sombra;
)
#else
TEXTO(
  return !tapa(Rayo(p, e, hacia, min(largo - e, 1.0e30)));
)
#endif
TEXTO(
}

struct Choque { p: vec3f, cara: vec3f, n: vec3f, t: Toca, luz: vec3f }
fn gira(m: Marco, v: vec3f) -> vec3f { return m.x * v.x + m.y * v.y + m.z * v.z; }
fn vuelve(m: Marco, v: vec3f) -> vec3f { return vec3f(dot(v, m.x), dot(v, m.y), dot(v, m.z)); }
fn chocar(k: u32, o: vec3f, d: vec3f, lejos: f32, veta: bool, relieve: bool) -> Choque {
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
)
#if ESCENA < 3
TEXTO(
  let pinta = pintadas[f.x];
  let base = Toca(pinta.color, pinta.metal, pinta.aspereza, 0.0);
  var t = base;
  if (pinta.m.clase != 0u && veta) {
    let marco = marcos[f.y];
    var q = vuelve(marco, p - marco.o);
    let canto = clamp((1.0 - max(dot(n, na), max(dot(n, nb), dot(n, nc)))) * 9.0, 0.0, 1.0);
    let local = vuelve(marco, n);
    if (pinta.m.clase == 9u) { q -= marco.centro; }
    t = en(pinta.m, base, q, local, n.z, canto, false);
)
#if ESCENA < 2
TEXTO(
    if (relieve && pinta.m.relieve > 0.0) {
      let paso = max(lejos * aj.punto * 0.8, 0.015);
      let e = ejes(local);
      let hu = en(pinta.m, base, q + e.a * paso, local, n.z, canto, true).alto;
      let hv = en(pinta.m, base, q + e.b * paso, local, n.z, canto, true).alto;
      let du = clamp((hu - t.alto) / paso, -1.5, 1.5); let dv = clamp((hv - t.alto) / paso, -1.5, 1.5);
      n = gira(marco, normalize(local - e.a * du - e.b * dv));
    }
)
#endif
TEXTO(
  }
)
#else
TEXTO(
  // Sólo los últimos 32 bytes de Pintada. La tabla conserva su paso de 112.
  let t = Toca(pintadas[f.x].color, pintadas[f.x].metal, pintadas[f.x].aspereza, 0.0);
)
#endif
TEXTO(
  let de_frente = -dot(n, d);
  if (de_frente < 0.02) { n = normalize(n - d * (0.02 - de_frente)); }
)
#if ESCENA < 3
TEXTO(
  return Choque(p, cara, n, t, pinta.luz);
)
#else
TEXTO(
  return Choque(p, cara, n, t, pintadas[f.x].luz);
)
#endif
TEXTO(
}

struct Prueba { mira: vec3f, hasta: f32, tono: vec3f, peso: f32 }
struct Camino { luz: vec3f, lejos: f32, color: vec3f, mira: vec3f }
)
#ifdef BREVE
TEXTO(
// aj.n0 se activa sólo para la ruleta. La compensación va después del tope
// y antes de sumar. Los múltiplos de 1/256 son exactos en los 24 bits de par.
fn sombra(p: vec3f, x: Prueba, aporte: vec3f, h: vec2u, k: u32, indice: u32, principal: bool) -> vec3f {
  var prob = 1.0;
  if (aj.n0 > 0.0) {
    let pico = max(abs(aporte.x), max(abs(aporte.y), abs(aporte.z)));
    if (pico == 0.0) { return vec3f(0.0); }
    if (pico < aj.n0) {
      prob = max(1.0, ceil(256.0 * pico / aj.n0)) / 256.0;
      let azar = par(h, k, indice + 4u);
      // La principal sólo se prueba en b=0, donde no se usa azar.x para terminar.
      if (select(azar.y, azar.x, principal) >= prob) {
)
#ifdef CONTAR
TEXTO(
        conteo[3]++;
)
#endif
TEXTO(
        return vec3f(0.0);
      }
    }
  }
  if (!libre(p, x.mira, x.hasta)) { return vec3f(0.0); }
  return aporte / prob;
}
// Recalcular sólo si sale otra que la última candidata. El orden de las restas importa.
fn probar(i: u32, p: vec3f, azar: vec2f, c: Choque, sup: Superficie, parte: f32, paso: vec3f, mezcla: bool) -> Prueba {
)
#ifdef CONTAR
TEXTO(
  conteo[4]++;
)
#endif
TEXTO(
  let l = lamparas[i];
  let x = desde_luz(l, p, azar);
  if (dot(c.n, x.mira) <= 0.0 || dot(c.cara, x.mira) <= 0.0 || brillo(x.tono) < 0.00001) {
    return Prueba(x.mira, x.largo, vec3f(0.0), 0.0);
  }
  let sale = manda(sup, x.mira, parte);
  var llega = paso * (sale.mate + sale.reflejo) * x.tono;
  if (mezcla) { llega *= peso_lampara(densidad_luz(l, p, x.mira), sale.seguido); }
  return Prueba(x.mira, x.largo, llega, brillo(llega));
}
)
#else
TEXTO(
var<private> pruebas: array<Prueba, 8>;
var<private> cruzadas: array<Prueba, 8>;
)
#endif
TEXTO(
fn topar(c: vec3f) -> vec3f { let m = max(c.x, max(c.y, c.z)); if (m > aj.tope) { return c * (aj.tope / m); } return c; }
fn aporta(c: vec3f, b: u32) -> vec3f { if (b == 0u) { return c; } return topar(c); }

fn camino(desde: vec3f, hacia: vec3f, h: vec2u, k: u32) -> Camino {
  var o = desde; var d = hacia; var luz = vec3f(0.0);
  var s = Camino(vec3f(0.0), 1.0e6, vec3f(1.0), -hacia);
)
#ifdef BREVE
TEXTO(
  var paso = vec3f(1.0); var luce = vec3f(1.0); var espejo = true;
  var factor = vec3f(0.0); var dens = 0.0; var compensa = 1.0;
)
#else
TEXTO(
  var paso = vec3f(1.0); var luce = vec3f(1.0); var espejo = true; var cuantas_cruza = 0u;
)
#endif
TEXTO(
  let n = aj.luces;
  for (var b = 0u; b <= aj.rebotes; b++) {
)
#ifdef CONTAR
TEXTO(
    conteo[0]++;
)
#endif
TEXTO(
    let golpe = elegir(Rayo(o, select(margen(o), 0.001, b == 0u), d, LEJOS));
    let hay = golpe.id != NADA;
    let lejos = select(1.0e30, golpe.t, hay);
)
#if ESCENA < 1
TEXTO(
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
)
#endif
TEXTO(
    var es_foco = false;
)
#ifdef BREVE
TEXTO(
    // Sólo los caminos que sobrevivieron necesitan probar los cruces.
    if (dens > 0.0) {
      for (var i = 0u; i < n; i++) {
)
#ifdef CONTAR
TEXTO(
        conteo[5]++;
)
#endif
TEXTO(
        let l = lamparas[i]; let hasta = cruza(l, o, d);
        if (hasta < 0.0 || (hay && lejos <= hasta - margen(o))) { continue; }
        let tono = factor * manda_luz(l, d, hasta) * peso_lampara(densidad_luz(l, o, d), dens);
        if (brillo(tono) > 0.0) {
          luz += aporta(tono / compensa, b - 1u);
          if (lejos - hasta < l.radio * 2.0) { es_foco = true; }
        }
      }
    }
)
#else
TEXTO(
    for (var i = 0u; i < cuantas_cruza; i++) {
      let x = cruzadas[i];
      if (hay && lejos <= x.hasta - margen(o)) { continue; }
      luz += aporta(x.tono, b - 1u);
      if (lejos - x.hasta < x.peso) { es_foco = true; }
    }
    cuantas_cruza = 0u;
)
#endif
TEXTO(
    if (!hay) { luz += aporta(paso * fondo(d), b); break; }
)
#ifdef CONTAR
TEXTO(
    conteo[1]++;
)
#endif
TEXTO(
    let c = chocar(golpe.k, o, d, lejos, b == 0u || espejo, b == 0u);
    let brilla = brillo(c.luz) > 0.0;
    if (brilla && !es_foco) { luz += aporta(select(luce, paso, b == 0u) * c.luz, b); }
    let v = -d; let nv = max(dot(c.n, v), 0.0001); let r = max(0.045, c.t.aspereza); let alfa2 = r * r * r * r;
    let f0 = vec3f(0.04 * (1.0 - c.t.metal)) + c.t.color * c.t.metal;
    let sup = Superficie(c.n, nv, v, alfa2, c.t.color * (1.0 - c.t.metal), smith(nv, alfa2), f0);
    if (b == 0u) { s.color = select(sup.difusa + f0, vec3f(1.0), brilla); s.mira = c.n; s.lejos = lejos; }
    let p = c.p; let toca_par = 4u + b * 5u;
    let otras = par(h, k, toca_par + 1u); let decide = par(h, k, toca_par + 3u);
    let lado = 1.0 - min(nv, 1.0);
    let borde = f0 + (1.0 - f0) * (lado * lado * lado * lado * lado * (1.0 - r * 0.7));
    let mate = brillo(sup.difusa);
    let parte = select(clamp(brillo(borde) / (brillo(borde) + mate), 0.12, 0.9), 1.0, mate <= 0.0001);
    let mezcla = b < aj.rebotes && aj.sin_mezcla == 0u;
    let primera_otra = select(0u, 1u, b == 0u);
)
#ifdef BREVE
TEXTO(
    if (b == 0u && n > 0u) {
      let x = probar(0u, p, par(h, k, toca_par), c, sup, parte, paso, mezcla);
      if (x.peso > 0.00001) { luz += sombra(p, x, x.tono, h, k, toca_par, true); }
    }
    var pesos: array<f32, 8>;
    var total = 0.0; var ultima = n;
    var elegida = Prueba(vec3f(0.0), 0.0, vec3f(0.0), 0.0);
    for (var i = primera_otra; i < n; i++) {
      let x = probar(i, p, otras, c, sup, parte, paso, mezcla);
      pesos[i] = x.peso;
      total += x.peso;
      if (x.peso > 0.0) { ultima = i; elegida = x; }
    }
    if (total > 0.00001 && ultima < n) {
      var cae = decide.x * total;
      for (var i = primera_otra; i < ultima; i++) {
        if (pesos[i] > 0.0) {
          cae -= pesos[i];
          if (cae <= 0.0) { elegida = probar(i, p, otras, c, sup, parte, paso, mezcla); break; }
        }
      }
      luz += sombra(p, elegida, aporta(elegida.tono * (total / elegida.peso), b), h, k, toca_par, false);
    }
)
#else
TEXTO(
    var total = 0.0;
    for (var i = 0u; i < n; i++) {
      var azar = otras;
      if (b == 0u && i == 0u) { azar = par(h, k, toca_par); }
)
#ifdef CONTAR
TEXTO(
      conteo[4]++;
)
#endif
TEXTO(
      let x = desde_luz(lamparas[i], p, azar);
      pruebas[i].peso = 0.0;
      if (dot(c.n, x.mira) <= 0.0 || dot(c.cara, x.mira) <= 0.0 || brillo(x.tono) < 0.00001) { continue; }
      let sale = manda(sup, x.mira, parte);
      var llega = paso * (sale.mate + sale.reflejo) * x.tono;
      if (mezcla) { llega *= peso_lampara(densidad_luz(lamparas[i], p, x.mira), sale.seguido); }
      let peso = brillo(llega);
      pruebas[i] = Prueba(x.mira, x.largo, llega, peso);
      if (i >= primera_otra) { total += peso; }
    }
    if (b == 0u && n > 0u && pruebas[0].peso > 0.00001) {
      if (libre(p, pruebas[0].mira, pruebas[0].hasta)) { luz += pruebas[0].tono; }
    }
    if (total > 0.00001) {
      var cae = decide.x * total; var cual = n;
      for (var i = primera_otra; i < n; i++) { let peso = pruebas[i].peso; if (peso > 0.0) { cual = i; cae -= peso; if (cae <= 0.0) { break; } } }
      if (cual < n) { let x = pruebas[cual]; if (libre(p, x.mira, x.hasta)) { luz += aporta(x.tono * (total / x.peso), b); } }
    }
)
#endif
TEXTO(
    if (b == aj.rebotes) { break; }
    let azar = par(h, k, toca_par + 2u); let e = ejes(c.n);
    espejo = decide.y < parte;
    var rumbo: vec3f;
    if (espejo) {
      let ve = vec3f(dot(e.a, v), dot(e.b, v), nv);
      let cara = cara_vista(ve, r * r, azar); let m = cara * (2.0 * dot(ve, cara)) - ve;
      rumbo = normalize(e.a * m.x + e.b * m.y + c.n * m.z);
    } else { let q = disco(azar); rumbo = normalize(e.a * q.x + e.b * q.y + c.n * sqrt(max(1.0 - azar.x, 0.0))); }
    if (dot(c.n, rumbo) <= 0.0 || dot(c.cara, rumbo) <= 0.0) { break; }
    let sale = manda(sup, rumbo, parte);
    if (!(sale.seguido > 0.0)) { break; }
)
#ifdef BREVE
TEXTO(
    factor = paso * (sale.mate + sale.reflejo);
    dens = select(0.0, sale.seguido, mezcla);
    compensa = 1.0;
)
#else
TEXTO(
    if (mezcla) {
      for (var i = 0u; i < n; i++) {
)
#ifdef CONTAR
TEXTO(
        conteo[5]++;
)
#endif
TEXTO(
        let l = lamparas[i]; let hasta = cruza(l, p, rumbo);
        if (hasta < 0.0) { continue; }
        let tono = paso * (sale.mate + sale.reflejo) * manda_luz(l, rumbo, hasta) * peso_lampara(densidad_luz(l, p, rumbo), sale.seguido);
        if (brillo(tono) > 0.0) { cruzadas[cuantas_cruza] = Prueba(rumbo, hasta, tono, l.radio * 2.0); cuantas_cruza++; }
      }
    }
)
#endif
TEXTO(
    luce = select(vec3f(0.0), paso * sale.reflejo / sale.seguido, r < 0.6);
    espejo = espejo && r < 0.6;
    paso = paso * (sale.mate + sale.reflejo) / sale.seguido;
    d = rumbo; o = p;
    let queda = max(paso.x, max(paso.y, paso.z));
    if (b >= 1u && queda < 0.25) {
      let sigue = max(queda * 4.0, 0.05);
      if (par(h, k, toca_par + 4u).x > sigue) {
)
#ifdef CONTAR
TEXTO(
        conteo[6]++;
)
#endif
TEXTO(
        break;
      }
      paso /= sigue; luce /= sigue;
)
#ifdef BREVE
TEXTO(
      compensa = sigue;
)
#else
TEXTO(
      for (var i = 0u; i < cuantas_cruza; i++) { cruzadas[i].tono /= sigue; }
)
#endif
TEXTO(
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
)
#ifdef CONTAR
TEXTO(
  for (var j = 0u; j < 8u; j++) { conteo[j] = 0u; }
)
#endif
TEXTO(
  let h = revolver(por64(vec2u(lugar, 0u), vec2u(0x7f4a7c15u, 0x9e3779b9u)) ^ aj.semilla);
  // Se sigue la suma que ya había: así el redondeo no depende de en cuántos envíos se repartan las muestras.
)
#ifdef BREVE
TEXTO(
  var v0 = suma[lugar * 13u + 0u];
  var v1 = suma[lugar * 13u + 1u];
  var v2 = suma[lugar * 13u + 2u];
  var v3 = suma[lugar * 13u + 3u];
  var v4 = suma[lugar * 13u + 4u];
  var v5 = suma[lugar * 13u + 5u];
  var v6 = suma[lugar * 13u + 6u];
  var v7 = suma[lugar * 13u + 7u];
  var v8 = suma[lugar * 13u + 8u];
  var v9 = suma[lugar * 13u + 9u];
  var v10 = suma[lugar * 13u + 10u];
  var v11 = suma[lugar * 13u + 11u];
  var v12 = suma[lugar * 13u + 12u];
)
#else
TEXTO(
  var va: array<f32, 13>;
  for (var i = 0u; i < 13u; i++) { va[i] = suma[lugar * 13u + i]; }
)
#endif
TEXTO(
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
)
#ifdef BREVE
TEXTO(
    v0 += r.luz.x; v1 += r.luz.y; v2 += r.luz.z;
    v3 += r.color.x; v4 += r.color.y; v5 += r.color.z;
    v6 += r.mira.x; v7 += r.mira.y; v8 += r.mira.z;
    v9 += cerca; v10 += bien * bien / max(brillo(r.color), 0.02); v11 += cerca * cerca; v12 += abs(1.0 - aj.foco * cerca);
  }
  suma[lugar * 13u + 0u] = v0;
  suma[lugar * 13u + 1u] = v1;
  suma[lugar * 13u + 2u] = v2;
  suma[lugar * 13u + 3u] = v3;
  suma[lugar * 13u + 4u] = v4;
  suma[lugar * 13u + 5u] = v5;
  suma[lugar * 13u + 6u] = v6;
  suma[lugar * 13u + 7u] = v7;
  suma[lugar * 13u + 8u] = v8;
  suma[lugar * 13u + 9u] = v9;
  suma[lugar * 13u + 10u] = v10;
  suma[lugar * 13u + 11u] = v11;
  suma[lugar * 13u + 12u] = v12;
)
#else
TEXTO(
    va[0] += r.luz.x; va[1] += r.luz.y; va[2] += r.luz.z;
    va[3] += r.color.x; va[4] += r.color.y; va[5] += r.color.z;
    va[6] += r.mira.x; va[7] += r.mira.y; va[8] += r.mira.z;
    va[9] += cerca; va[10] += bien * bien / max(brillo(r.color), 0.02); va[11] += cerca * cerca; va[12] += abs(1.0 - aj.foco * cerca);
  }
  for (var i = 0u; i < 13u; i++) { suma[lugar * 13u + i] = va[i]; }
)
#endif
#ifdef CONTAR
TEXTO(
  let inicio = aj.ancho * aj.alto * 13u + lugar * 8u;
  for (var j = 0u; j < 8u; j++) { suma[inicio + j] += f32(conteo[j]); }
)
#endif
TEXTO(
}
)
