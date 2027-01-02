// Los mundos y su aire. De aquí sale también `pantalla/orbes.blood`, lo mismo para el procesador: lo traduce `a_blood.py`.
static const char *const PLANETA = TEXTO(
// De dónde le da el sol, en los ejes del planeta (cero si no hay), y cuánto mide un punto de la imagen en radios.
struct Astro { sol: vec3f, pixel: f32, frente: f32 }

// Un mundo entero sale de estos números. Los colores cambian de papel según la clase: en un gaseoso, los cuatro primeros son sus franjas.
struct Orbe {
  mar: vec3f, costa: vec3f, verde: vec3f, seco: vec3f, roca: vec3f, nieve: vec3f, nube: vec3f, brasa: vec3f,
  clase: u32, semilla: u32, agua: f32, montes: f32, crateres: f32, grietas: f32, hielo: f32, vida: f32, nubes: f32, tormentas: f32,
  turbulencia: f32, bandas: f32, mancha: f32, calina: f32, lava: f32, volcanes: f32, ciudades: f32, aurora: f32, instante: f32,
  anillo: vec3f, forma: f32, largo: f32
}
fn grano_orbe(x: u32, y: u32, z: u32, s: u32) -> u32 {
  var h = (x * 0x8da6b343u) ^ (y * 0xd8163841u) ^ (z * 0xcb1ab31fu) ^ (s * 0x9e3779b9u);
  h = (h ^ (h >> 15u)) * 0x2c1b3c6du;
  h = (h ^ (h >> 12u)) * 0x297a2d39u;
  return h ^ (h >> 15u);
}
fn suerte(i: u32, s: u32) -> f32 { return f32(grano_orbe(i, 7u, 13u, s) >> 8u) * 5.9604644775390625e-8; }
fn pendiente_orbe(h: u32) -> vec3f { return vec3f(f32(h & 1023u), f32((h >> 10u) & 1023u), f32((h >> 20u) & 1023u)) * 0.001955034213098729 - vec3f(1.0); }
// Ruido de pendientes: el valor en `x` y hacia dónde sube en lo demás.
fn onda(p: vec3f, s: u32) -> vec4f {
  let c = floor(p); let g = p - c;
  let f = g * g * g * (g * (g * 6.0 - 15.0) + 10.0); let df = g * g * (g * (g - 2.0) + 1.0) * 30.0;
  let x = u32(i32(c.x) + 1048576); let y = u32(i32(c.y) + 1048576); let z = u32(i32(c.z) + 1048576);
  var valor = 0.0; var sube = vec3f(0.0);
  for (var i = 0u; i < 8u; i++) {
    let a = i & 1u; let b = (i >> 1u) & 1u; let e = i >> 2u; let lado = vec3f(f32(a), f32(b), f32(e));
    let k = pendiente_orbe(grano_orbe(x + a, y + b, z + e, s)); let v = dot(k, g - lado);
    let w = mix(vec3f(1.0) - f, f, lado); let dw = mix(-df, df, lado);
    valor += v * w.x * w.y * w.z;
    sube += k * (w.x * w.y * w.z) + vec3f(dw.x * w.y * w.z, w.x * dw.y * w.z, w.x * w.y * dw.z) * v;
  }
  return vec4f(valor, sube) * 1.25;
}
fn vuelca(q: vec3f) -> vec3f { return vec3f(q.z, 0.8 * q.x - 0.6 * q.y, 0.6 * q.x + 0.8 * q.y); }
// Lo que no cabe en un punto de la imagen se apaga: `cabe` va de 1 a 0.
fn cabe(paso: f32) -> f32 { return 1.0 - escalar(0.4, 0.9, paso); }
fn monton(p: vec3f, frecuencia: f32, s: u32, cantidad: u32, caida: f32, pixel: f32) -> f32 {
  var paso = frecuencia * pixel; var q = p; var peso = 0.5; var total = 0.0;
  for (var vuelta = 0u; vuelta < cantidad; vuelta++) {
    if (paso >= 0.9) { break; }
    total += peso * cabe(paso) * onda(q, s + vuelta).x;
    q = vuelca(q) * 2.03 + vec3f(6.1, 3.7, 8.3); paso *= 2.03; peso *= caida;
  }
  return total;
}
// Crestas con cañadas: donde ya hay mucha pendiente, el detalle fino pesa menos, como en un cerro lavado por la lluvia.
fn crestas(p: vec3f, frecuencia: f32, s: u32, cantidad: u32, pixel: f32) -> f32 {
  var paso = frecuencia * pixel; var q = p; var peso = 0.5; var total = 0.0; var cae = 0.0;
  for (var vuelta = 0u; vuelta < cantidad; vuelta++) {
    if (paso >= 0.9) { break; }
    let g = onda(q, s + vuelta); let filo = 1.0 - min(1.0, abs(g.x) * 2.6);
    cae += dot(g.yzw, g.yzw) * peso * 0.5;
    total += peso * cabe(paso) * filo * filo / (1.0 + cae);
    q = vuelca(q) * 2.1 + vec3f(1.7, 9.2, 4.4); paso *= 2.1; peso *= 0.55;
  }
  return total;
}
// Arrastra un punto por remolinos dentro de remolinos: cada escala gira sobre la anterior.
fn fluir(d: vec3f, s: u32, frecuencia: f32, fuerza: f32, cantidad: u32, instante: f32, pixel: f32) -> vec3f {
  var q = d; var f = frecuencia; var a = fuerza / frecuencia;
  for (var vuelta = 0u; vuelta < cantidad; vuelta++) {
    if (f * pixel >= 0.9) { break; }
    let g = onda(q * f + vec3f(3.1, 1.7, 5.3) * f32(vuelta) + vec3f(0.11, 0.07, 0.13) * (instante * (1.0 + 0.4 * f32(vuelta))), s + vuelta).yzw;
    q = normalize(q + cross(q, g) * (a * cabe(f * pixel)));
    f *= 1.95; a *= 0.56;
  }
  return q;
}
fn instante_de(m: Orbe, i: u32) -> f32 { return m.instante * (0.004 + 0.003 * suerte(6u, m.semilla + i)); }
struct Remolino { q: vec3f, cubre: f32, mancha: f32, estira: f32 }
// Tormentas en sitios al azar. El aire gira más cerca del centro, así las franjas se enrollan solas en espiral.
fn remolinos(d: vec3f, m: Orbe, pixel: f32) -> Remolino {
  var r = Remolino(d, 0.0, 0.0, 1.0);
  let cuantos = u32(m.tormentas + 0.5);
  for (var vuelta = 0u; vuelta < cuantos; vuelta++) {
    let s = m.semilla + 5000u + vuelta * 17u; let gas = m.clase == 1u;
    let ancha = suerte(1u, s); let vira = 6.283185307179586 * suerte(2u, s) + instante_de(m, vuelta);
    var alta = (0.16 + 0.62 * suerte(3u, s)) * select(-1.0, 1.0, suerte(4u, s) > 0.5);
    var radio = 0.12 + 0.3 * ancha * ancha;
    if (gas) { radio = 0.05 + 0.09 * ancha * ancha; }
    if (gas && vuelta == 0u) { radio = 0.32 * m.mancha; alta = -0.36; }
    if (radio < 0.004) { continue; }
    let llano = sqrt(1.0 - alta * alta); let eje = vec3f(llano * cos(vira), llano * sin(vira), alta);
    if (dot(d, eje) < 1.0 - 0.5 * radio * radio * 2.6) { continue; }
    let este = normalize(vec3f(-eje.y, eje.x, 0.0)); let norte = cross(eje, este);
    var x = dot(d, este); var y = dot(d, norte);
    if (gas) { y *= 1.75; }
    let lejos = sqrt(x * x + y * y) / radio;
    if (lejos >= 1.0) { continue; }
    let borde = (1.0 - lejos) * (1.0 - lejos) * (1.0 + 2.0 * lejos); let gira = select(-1.0, 1.0, alta > 0.0);
    let vuelve = gira * borde * select(-log(lejos + 0.035) * 2.3, 5.5 * (1.0 - lejos), gas);
    let co = cos(vuelve); let se = sin(vuelve);
    let u = (co * x - se * y); var v = (se * x + co * y);
    if (gas) { v /= 1.75; }
    r.q = normalize(eje * dot(d, eje) + este * u + norte * v);
    r.estira = 1.0 + 2.0 * borde;
    if (gas) { r.mancha = escalar(1.0, 0.62, lejos); r.cubre = lejos; break; }
    // Centro espeso, ojo chico y una o dos bandas que se abren hacia fuera.
    let angulo = atan2(v, u); let brazos = select(1.0, 2.0, abs(alta) < 0.45);
    let banda = 0.5 + 0.5 * cos(brazos * angulo + 6.0 * suerte(5u, s) + 5.0 * onda(d * 5.0, s).x);
    let centro = escalar(0.44, 0.1, lejos); let ojo = escalar(0.055, 0.02, lejos) * select(0.35, 1.0, abs(alta) < 0.45);
    r.cubre = borde * (0.55 * centro + 0.62 * banda * escalar(0.95, 0.4, lejos) - 0.3 * (1.0 - banda) * (1.0 - centro)) - 1.6 * ojo;
    break;
  }
  return r;
}
// Cuánta nube hay hacia `d` y qué tan espesa es.
fn nubes_de_mundo(d: vec3f, m: Orbe, pixel: f32) -> vec2f {
  if (m.nubes <= 0.0) { return vec2f(0.0); }
  let s = m.semilla + 900u;
  let r = remolinos(d, m, pixel); let ancho = pixel * r.estira;
  let q = fluir(r.q, s, 2.1, 0.2 * m.turbulencia, 4u, m.instante, ancho);
  let z = abs(q.z);
  // Lluvia en el ecuador, cielo seco a media altura y frentes cerca de los polos.
  let franja = 0.2 * exp(-z * z * 60.0) - 0.26 * exp(-(z - 0.36) * (z - 0.36) * 42.0) + 0.17 * exp(-(z - 0.72) * (z - 0.72) * 26.0);
  let zona_ = monton(vec3f(q.xy * 1.5, q.z * 2.6), 2.6, s + 20u, 4u, 0.55, ancho);
  // Lo grande va con la corriente; lo fino se rompe en su sitio, si no parece seda.
  let suave = normalize(mix(r.q, q, 0.35));
  let trama = monton(vec3f(suave.xy * 9.0, suave.z * 12.0), 12.0, s + 30u, 9u, 0.68, ancho);
  let masa = zona_ * 1.55 + franja + (m.nubes - 0.5) * 1.3 + r.cubre;
  let cerca = escalar(-0.42, 0.0, masa);
  // Copos: bolas apretadas que solo salen donde el aire ya trae algo de nube.
  let copo = crestas(suave * 38.0, 38.0, s + 50u, 5u, ancho) - 0.3;
  let densa = masa + trama * (0.75 + 0.55 * cerca) + copo * 0.75 * cerca * escalar(0.6, 0.0, masa);
  let hebra = monton(vec3f(q.xy * 7.0, q.z * 26.0), 26.0, s + 70u, 6u, 0.66, ancho);
  let velo = 0.34 * escalar(0.02, 0.55, hebra * 0.8 + trama * 0.5 + 0.45 * masa);
  return vec2f(max(velo, escalar(0.0, 0.3, densa)), escalar(-0.05, 1.5, densa));
}
// Golpes en una escala: lo hondo en `x` y lo claro que salpicó en `y`.
fn golpes(d: vec3f, frecuencia: f32, s: u32, parte: f32, pixel: f32) -> vec2f {
  let p = d * frecuencia; let base = floor(p - vec3f(0.5)); var hondo = 0.0; var claro = 0.0;
  for (var i = 0u; i < 8u; i++) {
    let c = base + vec3f(f32(i & 1u), f32((i >> 1u) & 1u), f32(i >> 2u));
    let h = grano_orbe(u32(i32(c.x) + 1048576), u32(i32(c.y) + 1048576), u32(i32(c.z) + 1048576), s);
    if (f32(h >> 8u) * 5.9604644775390625e-8 > parte) { continue; }
    let k = pendiente_orbe(h * 0x2c1b3c6du); let tamano = 0.14 + 0.3 * abs(k.x * k.y);
    let v = p - (c + vec3f(0.5) + k * 0.2); let cruda = length(v) / tamano; if (cruda >= 2.3) { continue; }
    // Unos son nuevos y filosos; los viejos, llanos y con la orilla comida.
    let edad = 0.25 + 0.75 * abs(k.y); let r = cruda * (1.0 + 0.16 * onda(p * 2.6 + k, s).x + 0.05 * onda(p * 9.0, s).x);
    if (r >= 2.0) { continue; }
    let taza = select(0.0, r * r * r * r - 1.0, r < 1.0); let labio = exp(-(r - 1.0) * (r - 1.0) * 22.0);
    hondo += tamano * edad * (0.62 * max(taza, -0.8) + 0.4 * labio * (0.7 + 0.6 * onda(p * 5.0, s + 1u).x));
    claro += escalar(2.0, 0.9, r) * select(0.0, 1.0, k.z > 0.7) * (0.6 + 1.2 * onda(normalize(v) * 5.0 + k, s).x);
  }
  return vec2f(hondo / frecuencia, claro);
}
// Una raya de ancho parejo donde el ruido cruza por cero.
fn raya(p: vec3f, frecuencia: f32, s: u32, ancho: f32, pixel: f32) -> f32 {
  let g = onda(p * frecuencia, s); let lejos = abs(g.x) / (max(length(g.yzw), 0.25) * frecuencia);
  return (1.0 - escalar(ancho, ancho + 1.5 * pixel + ancho, lejos)) * min(1.0, ancho * 2.0 / max(pixel, 0.000001));
}
// Piedras sueltas sobre un cuerpo sin aire: muchas chicas, pocas grandes, con caras planas. Lo alto en `x` y su tono en `y`.
fn piedras(p: vec3f, frecuencia: f32, s: u32, parte: f32, pixel: f32) -> vec2f {
  var f = frecuencia; var alto = 0.0; var tono = 0.0;
  for (var vuelta = 0u; vuelta < 6u; vuelta++) {
    if (f * pixel >= 0.4) { break; }
    let x = p * f; let base = floor(x - vec3f(0.5)); let ve = 1.0 - escalar(0.15, 0.4, f * pixel);
    for (var i = 0u; i < 8u; i++) {
      let c = base + vec3f(f32(i & 1u), f32((i >> 1u) & 1u), f32(i >> 2u));
      let h = grano_orbe(u32(i32(c.x) + 1048576), u32(i32(c.y) + 1048576), u32(i32(c.z) + 1048576), s + vuelta);
      if (f32(h >> 8u) * 5.9604644775390625e-8 > parte) { continue; }
      let k = pendiente_orbe(h * 0x2c1b3c6du); let k2 = pendiente_orbe(h * 0x297a2d39u); let v = x - (c + vec3f(0.5) + k * 0.2); let tamano = 0.12 + 0.26 * k2.x * k2.x;
      let cara = max(max(abs(dot(v, normalize(k + vec3f(0.01)))), abs(dot(v, normalize(k2 + vec3f(0.01))))), length(v) * 0.86) / tamano;
      if (cara >= 1.0) { continue; }
      let sube = tamano * 0.8 * min(1.0, (1.0 - cara) * 2.6) / f * ve;
      if (sube > alto) { alto = sube; tono = 0.3 * k.z * ve + 0.12 * ve; }
    }
    f *= 1.9;
  }
  return vec2f(alto, tono);
}
// Placas de costra: qué tan lejos queda la junta más cercana entre dos placas.
fn placas(p: vec3f, s: u32) -> f32 {
  let base = floor(p); var uno = 9.0; var dos = 9.0;
  for (var i = 0u; i < 27u; i++) {
    let c = base + vec3f(f32(i % 3u) - 1.0, f32(i / 3u % 3u) - 1.0, f32(i / 9u) - 1.0); let h = grano_orbe(u32(i32(c.x) + 4096), u32(i32(c.y) + 4096), u32(i32(c.z) + 4096), s);
    let v = p - c - vec3f(0.5) - pendiente_orbe(h) * 0.45; let l = length(v);
    if (l < uno) { dos = uno; uno = l; } else { dos = min(dos, l); }
  }
  return dos - uno;
}
struct Corteza { nivel: f32, tierra: f32, monte: f32, alto: f32, claro: f32, grieta: f32, calor: f32, costra: f32 }
fn corteza(d: vec3f, m: Orbe, pixel: f32) -> Corteza {
  let s = m.semilla;
  let q = fluir(d, s + 300u, 1.7, 0.13, 3u, 0.0, pixel);
  // Lo grande va torcido; el detalle de la costa no, porque estirado sale recto. Hay costas rotas y costas parejas.
  let forma = monton(q * 1.6, 1.6, s, 3u, 0.55, pixel) * 1.5; let rota = 0.55 + 0.9 * escalar(-0.3, 0.3, onda(d * 3.7, s + 31u).x);
  let nivel = forma + rota * (0.3 * monton(d * 7.0, 7.0, s + 33u, 9u, 0.6, pixel) + 0.1 * (crestas(d * 9.0, 9.0, s + 45u, 6u, pixel) - 0.32)) + 0.42 - m.agua;
  let ancho = 0.004 + 0.8 * pixel;
  var c = Corteza(nivel, select(1.0, escalar(-ancho, ancho, nivel), m.agua > 0.0), 0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
  let dentro = select(1.0, escalar(0.0, 0.16, nivel), m.agua > 0.0);
  if (m.montes > 0.0 && dentro > 0.0) {
    let cinta = escalar(0.02, 0.3, monton(q * 2.3, 2.3, s + 40u, 3u, 0.5, pixel) + 0.12);
    c.monte = crestas(normalize(mix(d, q, 0.3)) * 6.5, 6.5, s + 60u, 9u, pixel) * dentro * (0.22 + 0.78 * cinta);
    c.alto = 0.016 * m.montes * c.monte;
  }
  c.alto += 0.004 * dentro * nivel;
  if (m.crateres > 0.0) {
    var f = 3.1; let seco = c.tierra;
    for (var vuelta = 0u; vuelta < 8u; vuelta++) {
      if (f * pixel >= 0.45) { break; }
      let g = golpes(d, f, s + 100u + vuelta, m.crateres * 0.75, pixel); let ve = 1.0 - escalar(0.2, 0.45, f * pixel);
      c.alto += 0.3 * g.x * ve * seco; c.claro += g.y * ve * seco * (0.5 - 0.06 * f32(vuelta));
      f *= 1.87;
    }
  }
  if (m.grietas > 0.0) {
    var t = fluir(d, s + 340u, 2.0, 0.07, 3u, 0.0, pixel); var f = 1.9;
    for (var vuelta = 0u; vuelta < 7u; vuelta++) {
      t = vuelca(t); c.grieta = max(c.grieta, raya(t, f, s + 200u + vuelta, 0.0032 / (1.0 + 0.45 * f32(vuelta)), pixel) * (1.0 - 0.13 * f32(vuelta)));
      f *= 1.45;
    }
    c.grieta *= min(1.0, 2.0 * m.grietas); c.alto += 0.0006 * c.grieta;
  }
  // La lava corre por lo bajo: ríos que serpentean entre cerros y cuencas con costra partida en placas. Lo que está quieto ya se enfrió.
  if (m.lava > 0.0) {
    let viva = escalar(-0.3, 0.3, monton(d * 2.2, 2.2, s + 215u, 4u, 0.55, pixel) + 0.9 * (m.lava - 0.4));
    let cauce = abs(monton(d * 3.6 + vec3f(4.0), 3.6, s + 210u, 9u, 0.54, pixel)); let ancho_rio = (0.012 + 0.05 * viva) * escalar(0.5, 0.2, c.monte);
    let rio = escalar(ancho_rio + 1.5 * pixel, 0.0, cauce);
    let cuenca = escalar(0.02, -0.1, forma + 0.2 * monton(d * 8.0, 8.0, s + 218u, 6u, 0.6, pixel) + 0.42 - 0.6 * m.lava);
    var junta = 0.0;
    if (cuenca > 0.0) {
      let p = d + 0.012 * onda(d * 21.0, s + 219u).yzw;
      junta = max(escalar(0.16, 0.0, placas(p * 13.0, s + 221u)) * cabe(26.0 * pixel), 0.7 * escalar(0.2, 0.0, placas(p * 37.0, s + 222u)) * cabe(74.0 * pixel)) * (0.25 + 0.75 * viva);
    }
    c.calor = max(rio * (0.25 + 0.75 * viva), cuenca * junta); c.costra = max(cuenca, escalar(ancho_rio * 4.0 + 0.03, ancho_rio, cauce));
    c.alto += 0.0016 * c.costra * (1.0 - cuenca) - 0.0035 * cuenca - 0.0022 * c.calor;
  }
  return c;
}
// Lo que se ve de un mundo hacia `d`: su acabado y la luz que da por sí mismo.
struct Faz { t: Toca, luz: vec3f }
fn suelo_de_mundo(d: vec3f, m: Orbe, c: Corteza, pixel: f32) -> Toca {
  let s = m.semilla; let lat = abs(d.z);
  let veta = monton(d * 9.0, 9.0, s + 70u, 7u, 0.62, pixel);
  let clima = monton(d * 2.4, 2.4, s + 80u, 5u, 0.55, pixel);
  let hondo = mix(m.mar, m.costa, escalar(-0.05, 0.004, c.nivel) * escalar(-0.1, 0.35, clima + 0.1) * 0.75);
  // Verde donde llueve, seco a media altura.
  let lluvia = escalar(-0.16, 0.2, clima - 0.42 * exp(-(lat - 0.4) * (lat - 0.4) * 30.0) + 0.22 * exp(-lat * lat * 14.0) + 0.3 * veta + m.vida - 0.5);
  let arido = mix(m.seco, m.roca, escalar(-0.34, 0.4, veta * 0.75 + 1.9 * monton(d * 2.3 + vec3f(8.0), 2.3, s + 90u, 6u, 0.52, pixel)));
  // Un desierto lleva mares de dunas, mesetas oscuras y cauces secos.
  let seca = escalar(-0.05, 0.25, monton(d * 5.0, 5.0, s + 92u, 6u, 0.6, pixel)); let cauce = crestas(d * 17.0, 17.0, s + 94u, 6u, pixel);
  let duna = onda(vec3f(d.x * 60.0, d.y * 60.0, d.z * 210.0) + vec3f(6.0 * veta), s + 96u).x * cabe(210.0 * pixel);
  let suelo_seco = mix(arido * (1.0 + 0.16 * duna * (1.0 - seca)), m.roca * (0.75 + 0.6 * veta), seca * 0.55) * (1.0 - 0.38 * escalar(0.5, 0.8, cauce));
  var piso = mix(suelo_seco, m.verde * (0.8 + 0.9 * escalar(-0.3, 0.4, veta)), lluvia * escalar(0.0, 0.15, m.vida) * escalar(0.95, 0.6, lat));
  piso = mix(piso, m.roca, escalar(0.16, 0.5, c.monte) * 0.7) * (0.88 + 0.75 * veta);
  let cumbre = escalar(0.56, 0.7, c.monte + 0.36 * lat + 0.12 * veta + 0.9 * min(0.0, m.agua - 0.25)) * step(0.001, m.hielo);
  piso = mix(piso, m.nieve, cumbre);
  piso = piso * (1.0 + 0.55 * c.claro);
  let helado = select(0.0, escalar(-0.03, 0.05, m.hielo + lat - 1.0 + 0.13 * veta + 0.1 * clima + 0.05 * (c.tierra - 1.0)), m.hielo >= 0.001);
  var color = mix(mix(hondo, piso, c.tierra), m.nieve * (0.93 + 0.18 * veta), helado);
  color = mix(color, m.brasa, c.grieta * 0.8 + 0.55 * min(m.grietas, 1.0) * escalar(0.05, 0.4, clima + 0.5 * veta));
  var aspereza = 1.0;
  let agua = (1.0 - c.tierra) * (1.0 - helado);
  if (agua > 0.0) {
    let ola = monton(vec3f(43.0 * d.x, 119.0 * d.y, 85.0 * d.z), 119.0, s + 170u, 4u, 0.56, pixel);
    aspereza = mix(1.0, 0.42 + 0.16 * ola, agua);
  }
  return Toca(color, 0.0, aspereza, c.alto);
}
// Rizos: el gas se enrosca en muchos remolinos chicos que giran para un lado y para otro.
fn rizada(p: vec3f, d: vec3f, hay: f32, s: u32, cuanto: f32, instante: f32) -> vec3f {
  let q = p * hay; let base = floor(q); var suma = vec3f(0.0);
  for (var i = 0u; i < 27u; i++) {
    let g = base + vec3f(f32(i % 3u) - 1.0, f32(i / 3u % 3u) - 1.0, f32(i / 9u) - 1.0); let h = grano_orbe(u32(i32(g.x) + 4096), u32(i32(g.y) + 4096), u32(i32(g.z) + 4096), s);
    let rel = q - g - vec3f(suerte(h, s + 1u), suerte(h, s + 2u), suerte(h, s + 3u)); let mide = 0.3 + 0.55 * suerte(h, s + 4u); let l = dot(rel, rel) / (mide * mide);
    if (l > 1.0) { continue; }
    let cae = (1.0 - l) * (1.0 - l); let giro = (suerte(h, s + 5u) - 0.5) * 2.0; let ang = cuanto * (5.0 * giro + 2.2 * sin(instante * 0.05 * (0.5 + suerte(h, s + 6u)))) * cae;
    suma += rel * (cos(ang) - 1.0) + cross(d, rel) * sin(ang);
  }
  return p + suma / hay;
}
// Un gas que se ve por dentro: cortinas, rizos y filos encendidos. Con `vida` en 0 no se usa.
fn gas_rizado(d: vec3f, m: Orbe, pixel: f32) -> vec4f {
  let s = m.semilla + 2100u; let corre = m.instante * 0.004; let g = vec3f(d.x * cos(corre) - d.y * sin(corre), d.x * sin(corre) + d.y * cos(corre), d.z);
  var q = fluir(g, s, 2.6, 0.13 * m.turbulencia, 5u, m.instante, pixel);
  q = rizada(q, d, 5.0, s + 20u, 0.6 * m.vida, m.instante); q = rizada(q, d, 11.0, s + 30u, m.vida, m.instante); q = rizada(q, d, 24.0, s + 40u, m.vida, m.instante);
  // Lo hondo va borroso y oscuro; encima flotan jirones finos, que no siguen del todo al rizo y por eso se ven de aire.
  let hondo = monton(q * 2.4, 2.4, s + 50u, 5u, 0.5, pixel * 2.0); let suave = mix(q, g, 0.35);
  let a = monton(vec3f(q.xy * 4.5, q.z * 7.0), 7.0, s + 55u, 9u, 0.6, pixel * 2.0); let b = monton(suave * 9.0 + vec3f(5.0), 9.0, s + 60u, 9u, 0.7, pixel * 1.5);
  let filo = crestas(vec3f(q.xy * 6.0, q.z * 9.0) + vec3f(0.9 * b), 9.0, s + 70u, 7u, pixel * 2.0); let jiron = escalar(-0.15, 0.5, a + 0.45 * b);
  var color = mix(m.mar, m.costa, escalar(-0.4, 0.3, hondo + 0.3 * a)); color = mix(color, m.seco, 0.55 * escalar(0.0, 0.4, hondo - 0.4 * a));
  color = mix(color, m.verde, 0.85 * jiron * escalar(-0.35, 0.25, hondo + 0.3 * b)); color = mix(color, m.nube, 0.6 * filo * filo * filo * filo * (0.3 + jiron));
  return vec4f(color * max(0.12, 0.72 + 0.9 * hondo + 0.8 * b), hondo * 0.6 + 0.6 * a + 0.4 * b);
}
// Las luces de un gas: calor que sube de muy adentro y relámpagos que prenden una nube entera por dentro.
fn luz_de_gas(d: vec3f, m: Orbe, grueso: f32, pixel: f32) -> vec3f {
  let s = m.semilla + 2300u; var luz = vec3f(0.0);
  if (m.lava > 0.0) {
    let zona = escalar(0.2, 0.95, onda(d * 1.9, s).x + 0.05 + 0.3 * m.lava + 0.35 * grueso); let hebra = 0.35 + 1.5 * escalar(-0.2, 0.55, grueso);
    luz += m.brasa * (zona * zona * hebra * m.lava * 0.9);
  }
  if (m.volcanes > 0.0) {
    for (var i = 0u; i < 10u; i++) {
      let reloj = m.instante * 1.6 + 7.0 * suerte(i, s + 1u); let vez = u32(floor(reloj)); let va = reloj - floor(reloj); let k = s + vez % 100000u * 31u;
      if (suerte(i, k + 2u) > m.volcanes) { continue; }
      let z = 2.0 * suerte(i, k + 3u) - 1.0; let an = 6.2831853 * suerte(i, k + 4u); let w = sqrt(1.0 - z * z); let lejos = d - vec3f(w * cos(an), w * sin(an), z); let mide = 0.03 + 0.07 * suerte(i, k + 5u);
      let destello = exp(-va * 5.0) * (0.6 + 0.4 * cos(va * 40.0)); luz += mix(vec3f(0.7, 0.8, 1.0), m.nube, 0.3) * (exp(-dot(lejos, lejos) / (mide * mide)) * destello * (0.3 + 2.0 * escalar(-0.3, 0.5, grueso)) * 2.5);
    }
  }
  return luz;
}
fn aurora_de(d: vec3f, m: Orbe, noche: f32, pixel: f32) -> vec3f {
  let q = fluir(d, m.semilla + 280u, 5.0, 0.5, 3u, m.instante * 3.0, pixel); let anillo = abs(q.z) - 0.89;
  let cortina = exp(-anillo * anillo * 900.0) * (0.4 + 1.6 * max(0.0, monton(vec3f(q.xy * 22.0, q.z * 4.0), 22.0, m.semilla + 290u, 4u, 0.6, pixel) + 0.25));
  return mix(vec3f(0.12, 1.0, 0.42), vec3f(0.75, 0.2, 0.7), escalar(0.0, 0.04, anillo)) * (cortina * m.aurora * 0.5 * (0.1 + 0.9 * noche));
}
fn gas_de_mundo(d: vec3f, m: Orbe, pixel: f32) -> vec3f {
  let s = m.semilla + 1700u;
  let r = remolinos(d, m, pixel); let ancho = pixel * r.estira; let polo = escalar(0.62, 0.9, abs(d.z));
  // Las franjas corren de lado y su orilla se riza; hacia los polos ya no hay franjas, solo remolinos.
  let a = r.q; let corre = m.instante * 0.004 * sin(a.z * m.bandas * 2.1);
  let g = vec3f(a.x * cos(corre) - a.y * sin(corre), a.x * sin(corre) + a.y * cos(corre), a.z);
  let q = fluir(g, s, 4.6, m.turbulencia * (0.26 + 0.75 * polo), 8u, m.instante, ancho);
  let roce = rizada(rizada(q, d, 7.0, s + 110u, 0.4 * m.turbulencia, m.instante), d, 17.0, s + 120u, 0.3 * m.turbulencia, m.instante);
  let z = mix(a.z, q.z, 0.17 + 0.75 * polo) + (roce.z - q.z) * 0.32 + 0.02 * monton(vec3f(q.xy * 3.0, q.z * 9.0), 9.0, s + 20u, 3u, 0.5, ancho);
  let b1 = onda(vec3f(0.37, 2.1, z * m.bandas), s + 30u).x; let b2 = onda(vec3f(5.2, 0.8, z * m.bandas * 2.7), s + 31u).x;
  let b3 = onda(vec3f(1.9, 7.7, z * m.bandas * 8.0), s + 32u).x * cabe(m.bandas * 8.0 * ancho);
  let hilo = monton(vec3f(q.xy * 4.0, mix(z, q.z, 0.35) * 34.0), 34.0, s + 40u, 6u, 0.64, ancho);
  let tono = b1 * 1.5 + b2 * 1.1 + b3 * 0.6 + hilo * 0.5 + (q.z - a.z) * 1.6;
  var color = mix(m.mar, m.costa, escalar(-0.75, -0.2, tono));
  color = mix(color, m.verde, escalar(-0.2, 0.22, tono));
  color = mix(color, m.seco, escalar(0.25, 0.75, tono));
  let rizo = monton(vec3f(q.xy * 7.0, z * 16.0), 16.0, s + 60u, 6u, 0.62, ancho);
  color = mix(color, m.roca * (1.0 + 1.1 * rizo), polo * 0.85);
  color = mix(color, m.brasa * (1.0 + 0.9 * rizo), r.mancha * 0.9);
  color = color * (1.0 + 0.6 * hilo + 0.45 * rizo) * mix(0.62, 1.04, escalar(-0.7, 0.35, tono));
  // Nubes claras y sueltas, estiradas por el viento.
  let suelta = monton(vec3f(q.xy * 3.0, z * 26.0), 26.0, s + 80u, 6u, 0.6, ancho) + 0.35 * onda(q * 2.6, s + 90u).x;
  return mix(color, m.nube, 0.85 * escalar(0.36 - 0.5 * m.nubes, 0.85 - 0.5 * m.nubes, suelta) * step(0.001, m.nubes));
}
fn estrella_de_mundo(d: vec3f, m: Orbe, astro: Astro) -> vec3f {
  let s = m.semilla + 2600u; let pixel = astro.pixel;
  let q = fluir(d, s, 9.0, 0.1 * m.turbulencia, 3u, m.instante * 2.0, pixel);
  // Lo que ya no cabe en el píxel vale su promedio: si no, la orilla se apaga.
  let celda = mix(crestas(q * 34.0, 34.0, s + 20u, 5u, pixel), 0.38, escalar(0.12, 0.8, 34.0 * pixel)); let zona = monton(d * 3.0, 3.0, s + 40u, 6u, 0.6, pixel);
  let mancha = escalar(0.34, 0.48, zona + 0.1 * celda) * m.mancha; let llama = escalar(0.1, 0.5, -zona + 0.5 * (celda - 0.3));
  var brillo_ = 0.3 + 1.5 * celda + 1.1 * llama * llama; brillo_ *= 1.0 - 0.85 * mancha;
  let orilla_ = 0.35 + 0.65 * sqrt(clamp(astro.frente, 0.0, 1.0));
  return mix(m.mar, m.seco, escalar(0.5, 2.2, brillo_)) * (brillo_ * brillo_ * orilla_ * 3.2);
}
// Un asteroide: `p` va en veces su radio y no tiene que ser una esfera.
fn asteroide(m: Orbe, p: vec3f, pixel: f32, solo: bool) -> Toca {
  let s = m.semilla + 3300u; var alto = 0.0; var claro = 0.0; var f = 1.7;
  for (var vuelta = 0u; vuelta < 6u; vuelta++) {
    if (m.crateres <= 0.0 || f * pixel >= 0.45) { break; }
    let g = golpes(p, f, s + vuelta, m.crateres * 0.8, pixel); alto += g.x * 0.8; claro += g.y * 0.15; f *= 1.9;
  }
  let bulto = crestas(p * 2.2, 2.2, s + 20u, 10u, pixel); let grano_ = monton(p * 14.0, 14.0, s + 40u, 8u, 0.72, pixel);
  // El polvo llena lo hondo y ahí casi no hay piedras.
  let llano = escalar(0.06, -0.12, alto * 6.0 + (bulto - 0.3) * 0.7 + 0.2 * grano_);
  let y = piedras(p, 5.0, s + 60u, m.montes * (0.62 - 0.45 * llano), pixel);
  alto += 0.055 * m.montes * bulto + 0.012 * grano_ * (1.0 - 0.75 * llano) + y.x;
  if (solo) { return Toca(vec3f(0.0), 0.0, 1.0, alto); }
  let zona = monton(p * 1.6, 1.6, s + 80u, 5u, 0.6, pixel);
  var color = mix(m.seco, m.roca, escalar(-0.3, 0.35, zona + 0.5 * grano_)) * (1.0 + 0.55 * grano_ + claro + y.y * 1.6);
  color = mix(color, m.costa, 0.55 * llano);
  return Toca(clamp(color, vec3f(0.0), vec3f(1.0)), 0.0, 1.0, alto);
}
// La forma de una roca: cuántos radios mide hacia `d`. Un cuerpo alargado, con caras gastadas y uno o dos golpes que casi lo parten.
fn forma_de_roca(d: vec3f, m: Orbe) -> f32 {
  let s = m.semilla + 3500u; let eje = normalize(pendiente_orbe(grano_orbe(1u, 2u, 3u, s)) + vec3f(0.01)); let va = dot(d, eje);
  let largo = 1.0 / sqrt((1.0 - va * va) * (1.0 + m.largo) * (1.0 + m.largo) + va * va);
  let q = d * 1.25 + vec3f(3.7, 1.9, 5.1); let bola = onda(q, s).x * 0.62 + onda(q * 2.1, s + 1u).x * 0.24 + onda(q * 4.3, s + 2u).x * 0.09;
  var hondo = 0.0;
  for (var vuelta = 0u; vuelta < 5u; vuelta++) {
    let c = normalize(pendiente_orbe(grano_orbe(vuelta, 5u, 9u, s)) + vec3f(0.01)); let ancho = 0.28 + 0.45 * suerte(vuelta + 20u, s) * suerte(vuelta + 40u, s);
    let lejos = length(d - c) / ancho; if (lejos >= 1.35) { continue; }
    hondo += ancho * (0.42 * max(0.0, 1.0 - lejos * lejos) - 0.07 * escalar(0.72, 1.0, lejos) * escalar(1.35, 1.0, lejos));
  }
  return largo * (1.0 + m.forma * (bola - hondo));
}
// Un anillo a `r` radios del centro: cuánto tapa en `x` y qué tan claro es en `y`. `a` lleva dónde empieza, dónde acaba y cuánto tapa.
fn anillo_en(r: f32, a: vec3f, s: u32, pixel: f32) -> vec2f {
  let x = (r - a.x) / max(a.y - a.x, 0.001); if (x <= 0.0 || x >= 1.0 || a.z <= 0.0) { return vec2f(0.0, 0.0); }
  var n = 0.0; var f = 3.0; var peso = 0.6; let ancho = pixel / max(a.y - a.x, 0.001);
  for (var vuelta = 0u; vuelta < 6u; vuelta++) { n += peso * cabe(f * ancho) * onda(vec3f(x * f, 0.37, 5.1), s + 3700u + vuelta).x; f *= 2.7; peso *= 0.72; }
  let g = (x - 0.62 - 0.1 * suerte(3u, s)) / 0.02; let hueco = 1.0 - 0.93 * exp(-g * g);
  let lleno = mix(0.22, 0.92, escalar(0.05, 0.38, x)) * escalar(0.0, 0.03, x) * escalar(1.0, 0.985, x);
  return vec2f(clamp(lleno * hueco * (1.0 + 0.9 * n), 0.0, 0.97) * min(a.z, 1.0), 0.78 + 0.55 * n);
}
// El anillo que cruza la mirada antes de `t`: la luz que manda en `xyz` y cuánto tapa en `w`. `n` es su eje, `hacia` va al sol y `tono` es la luz del sol.
fn anillo_visto(o: vec3f, d: vec3f, t: f32, centro: vec3f, n: vec3f, radio: f32, a: vec3f, color: vec3f, s: u32, hacia: vec3f, tono: vec3f, punto: f32) -> vec4f {
  let nada = vec4f(0.0, 0.0, 0.0, 0.0); let baja = dot(d, n); if (a.z <= 0.0 || abs(baja) < 0.0001) { return nada; }
  let k = dot(centro - o, n) / baja; if (k <= 0.0 || k >= t) { return nada; }
  let p = (o + d * k - centro) * (1.0 / radio); let x = anillo_en(length(p), a, s, k * punto / (radio * max(abs(baja), 0.05)));
  if (x.x <= 0.0) { return nada; }
  // De lado se cruza más hielo. A contraluz brilla lo que deja pasar.
  let tapa = 1.0 - pow(1.0 - x.x, 1.0 / max(abs(baja), 0.12)); let sol = dot(n, hacia); let mismo = baja * sol < 0.0;
  let pasa = max(dot(d, hacia), 0.0); let brillo_ = select(0.42 * (1.0 - 0.75 * x.x), 1.0, mismo) + 1.6 * pow(pasa, 24.0);
  let va = dot(p, hacia); let lado = length(p - hacia * va); let sombra = select(1.0, escalar(0.985, 1.015, lado), va < 0.0);
  return vec4f(color * tono * (x.y * tapa * brillo_ * sombra * (0.12 + 0.88 * sqrt(abs(sol))) * 0.32), tapa);
}
// Lo que se ve alrededor de una estrella: `d` va del centro a donde pasa la mirada y `alto`, en radios, es lo que falta para tocarla.
fn corona_de(d: vec3f, alto: f32, tono: vec3f, s: u32, instante: f32, pixel: f32) -> vec3f {
  let raya_ = onda(d * 5.0, s + 3800u).x + 0.5 * onda(d * 13.0, s + 3801u).x; let lejos = 1.0 + alto * 3.0;
  let q = d * (7.0 + 5.0 * alto) + vec3f(0.0, 0.0, instante * 0.3); let arco = crestas(q, 9.0, s + 3810u, 5u, pixel);
  let llama = escalar(0.46, 0.8, arco) * escalar(0.05, 0.35, onda(d * 2.6, s + 3820u).x) * exp(-alto * 16.0);
  return tono * (exp(-alto * 22.0) * 0.9 + 0.2 * (1.0 + 1.1 * raya_) / (lejos * lejos * lejos) + llama * 3.0);
}
fn cara_de_mundo(m: Orbe, d: vec3f, astro: Astro, solo: bool) -> Faz {
  let pixel = astro.pixel; let nada = vec3f(0.0); var franja = 1.0;
  if (m.anillo.z > 0.0 && !solo && d.z * astro.sol.z < 0.0) { let k = -d.z / astro.sol.z; franja = 1.0 - 0.85 * anillo_en(length(d + astro.sol * k), m.anillo, m.semilla, pixel * 2.0).x; }
  if (m.clase == 3u) { return Faz(asteroide(m, d, pixel, solo), nada); }
  if (m.clase == 2u) {
    if (solo) { return Faz(Toca(nada, 0.0, 1.0, 0.0), nada); }
    return Faz(Toca(nada, 0.0, 1.0, 0.0), estrella_de_mundo(d, m, astro));
  }
  if (m.clase == 1u) {
    if (solo) { return Faz(Toca(nada, 0.0, 1.0, 0.0), nada); }
    var color = gas_de_mundo(d, m, pixel); var grueso = dot(color, vec3f(0.3, 0.6, 0.1)) - 0.3; var luz = nada;
    if (m.vida > 0.0) { let x = gas_rizado(d, m, pixel); color = mix(color, x.xyz, min(1.0, m.vida * 1.5)); grueso = x.w; }
    if (m.lava > 0.0 || m.volcanes > 0.0) { luz = luz_de_gas(d, m, grueso, pixel) * (1.0 - m.calina); }
    if (m.aurora > 0.0) { luz += aurora_de(d, m, escalar(0.05, -0.12, dot(d, astro.sol)), pixel); }
    return Faz(Toca(clamp(mix(color, m.nube, m.calina) * franja, nada, vec3f(1.0)), 0.0, 1.0, 0.0), luz);
  }
  let c = corteza(d, m, pixel);
  if (solo) { return Faz(Toca(nada, 0.0, 1.0, c.alto), nada); }
  let h = dot(d, astro.sol); var cielo = vec2f(0.0); var hacia_sol = vec2f(0.0);
  for (var vuelta = 0u; vuelta < 2u; vuelta++) {
    if (m.nubes <= 0.0 || (vuelta == 1u && h <= 0.0)) { break; }
    var hacia = d;
    if (vuelta == 1u) { hacia = normalize(d + (astro.sol - d * h) * (0.006 / max(h, 0.25))); }
    let x = nubes_de_mundo(hacia, m, pixel);
    if (vuelta == 0u) { cielo = x; } else { hacia_sol = x; }
  }
  var t = suelo_de_mundo(d, m, c, pixel);
  let sombra = hacia_sol.x * escalar(0.0, 0.5, hacia_sol.y) * escalar(0.0, 0.1, h);
  t.color = t.color * (1.0 - 0.72 * sombra);
  // La nube del lado del sol le hace sombra a la que sigue: eso le da bulto.
  let bulto = clamp(1.0 + 2.6 * (cielo.y - hacia_sol.y) * step(0.0, h), 0.5, 1.3);
  let blanco = clamp(m.nube * (0.42 + 0.62 * cielo.y) * bulto, nada, vec3f(1.0));
  t.color = clamp(mix(mix(t.color, blanco, cielo.x * escalar(-0.2, 0.35, cielo.y)), m.nube, m.calina) * franja, nada, vec3f(1.0));
  t.aspereza = mix(t.aspereza, 1.0, escalar(0.0, 0.25, max(max(cielo.x, sombra), m.calina)));
  let noche = escalar(0.05, -0.12, h); var luz = nada; let tapa = (1.0 - 0.9 * cielo.x) * (1.0 - m.calina);
  if (m.lava > 0.0) {
    // Del amarillo en el centro al rojo oscuro en la orilla, sobre una costra casi negra.
    t.color = t.color * (1.0 - 0.72 * c.costra * tapa); let k = c.calor;
    luz += m.brasa * vec3f(1.0, 0.3 + 1.0 * k, 0.15 + 1.6 * k * k) * ((k * k * 3.2 + 0.008 * c.costra) * tapa);
  }
  if (m.volcanes > 0.0) {
    let g = golpes(d, 5.0, m.semilla + 240u, m.volcanes * 0.6, pixel); let boca = escalar(-0.002, -0.012, g.x + 0.006 * onda(d * 31.0, m.semilla).x);
    t.color = mix(mix(t.color, m.brasa, g.y * 0.75), vec3f(0.03, 0.025, 0.02), boca * 0.9 * tapa);
  }
  if (m.ciudades > 0.0 && noche > 0.0) {
    let junta = escalar(0.02, 0.4, monton(d * 7.0, 7.0, m.semilla + 260u, 4u, 0.6, pixel) + 0.2 * escalar(0.12, 0.0, c.nivel));
    let foco = crestas(d * 60.0, 60.0, m.semilla + 270u, 4u, pixel);
    luz += vec3f(1.0, 0.58, 0.24) * (junta * foco * foco * foco * c.tierra * noche * m.ciudades * 3.0 * tapa);
  }
  if (m.aurora > 0.0) { luz += aurora_de(d, m, noche, pixel); }
  return Faz(t, luz);
}
fn planeta_sencillo(m: Hecha, base: Toca, d: vec3f, solo: bool) -> Toca {
  let s = m.semilla; let t = base;
  let tuerce = vec3f(nubes(d * 2.1, 3u, s + 30u), nubes(d * 2.1, 3u, s + 40u), nubes(d * 2.1, 3u, s + 50u));
  let c = nubes(d * 1.55 + tuerce * 0.7, 7u, s) + 0.02;
  let tierra = escalar(0.0, 0.012, c);
  let fino = nubes(d * 9.0, 6u, s + 60u);
  let giro = nubes(d * 2.4 + tuerce * 1.6, 6u, s + 80u);
  let banda = nubes(vec3f(d.x * 1.3, d.y * 1.3, d.z * 5.0), 3u, s + 90u);
  let nube = escalar(0.02, 0.36, giro + 0.35 * banda);
  let alto = m.escala * (tierra * (0.004 + 0.02 * max(c, 0.0) + 0.012 * fino) * (1.0 - nube) + 0.012 * nube);
  if (solo) { return Toca(t.color, t.metal, t.aspereza, alto); }
  let seco = escalar(-0.12, 0.22, nubes(d * 2.6, 4u, s + 70u) + 0.25 - abs(d.z) * 0.5);
  let suelo = mix(vec3f(0.045, 0.085, 0.03), m.otro, seco) * (0.8 + 0.9 * fino);
  let costa = escalar(-0.07, 0.0, c);
  let mar = mix(t.color, t.color * 2.0 + vec3f(0.0, 0.03, 0.035), costa * costa);
  let hielo = escalar(0.8, 0.88, abs(d.z) + 0.16 * fino);
  let sale = mix(mix(mar, suelo, tierra), vec3f(0.75), hielo);
  return Toca(mix(sale, vec3f(0.82), nube * 0.94), t.metal, mix(mix(0.32, 0.95, max(tierra, hielo)), 1.0, nube), alto);
}
// El material en `q`, medido desde el centro, y lo alto a un paso de ahí por cada lado. `radio` es el de la pieza: una roca no es redonda.
struct Globo { t: Toca, luz: vec3f, hu: f32, hv: f32 }
fn globo(m: Hecha, orbe: Orbe, base: Toca, q: vec3f, radio: f32, eu: vec3f, ev: vec3f, paso: f32, astro: Astro) -> Globo {
  var g = Globo(base, vec3f(0.0), 0.0, 0.0);
  for (var vuelta = 0u; vuelta < 3u; vuelta++) {
    if (vuelta > 0u && paso <= 0.0) { break; }
    var p = q;
    if (vuelta == 1u) { p += eu * paso; }
    if (vuelta == 2u) { p += ev * paso; }
    let d = normalize(p); let solo = vuelta > 0u;
    var t = base;
    if (m.clase == 16u) {
      let x = cara_de_mundo(orbe, select(d, p * (1.0 / radio), orbe.clase == 3u), astro, solo);
      t = x.t; t.alto *= select(length(q), radio, orbe.clase == 3u);
      if (vuelta == 0u) { g.luz = x.luz; }
    } else if (m.clase == 15u) { t = planeta_de_cine(m, base, d, AstroCine(astro.sol, astro.pixel), solo); }
    else { t = planeta_sencillo(m, base, d, solo); }
    t.alto *= m.relieve;
    if (vuelta == 0u) { g.t = t; }
    if (vuelta == 1u) { g.hu = t.alto; }
    if (vuelta == 2u) { g.hv = t.alto; }
  }
  return g;
}
// La luz del sol que llega al suelo: con el sol bajo llega menos y más roja.
fn atardecer(alto: f32) -> vec3f {
  let aire = 1.0 / (max(alto, 0.0) + 0.05) - 1.0 / 1.05;
  return exp(vec3f(-0.07, -0.11, -0.18) * aire);
}
);
