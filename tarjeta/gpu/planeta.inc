// Los planetas y su aire en la tarjeta. Las mismas cuentas que `pantalla/planeta.blood`, el planeta de `pantalla/materia.blood` y `Plato.aire`.
static const char *const PLANETA = TEXTO(
// De dónde le da el sol, en los ejes del planeta (cero si no hay), y cuánto mide un punto de la imagen en radios.
struct Astro { sol: vec3f, pixel: f32 }

fn capas(p: vec3f, frecuencia: f32, s: u32, cantidad: u32, caida: f32, pixel: f32) -> f32 {
  var paso = frecuencia * pixel; var q = p; var peso = 1.0 - caida; var total = 0.0;
  for (var vuelta = 0u; vuelta < cantidad; vuelta++) {
    if (paso >= 1.0) { break; }
    total += peso * (1.0 - escalar(0.5, 1.0, paso)) * ruido(q, s + vuelta);
    q = vec3f(q.z, 0.8 * q.x - 0.6 * q.y, 0.6 * q.x + 0.8 * q.y) * 2.05 + vec3f(6.1, 3.7, 8.3);
    paso *= 2.05; peso *= caida;
  }
  return total;
}
struct Corteza { nivel: f32, tierra: f32, sierra: f32, alto: f32 }
fn corteza(d: vec3f, s: u32, escala: f32, pixel: f32) -> Corteza {
  let a = capas(d * 2.6, 2.6, s ^ 30u, 3u, 0.5, pixel);
  let b = capas(d * 3.2, 3.2, s ^ 40u, 3u, 0.5, pixel);
  let p = d * 1.85 + vec3f(0.55 * a, 0.48 * b, 0.32 * (a - b));
  let nivel = capas(p, 3.8, s, 9u, 0.54, pixel) - 0.045;
  let ancho = 0.005 + 1.3 * pixel;
  let tierra = escalar(-ancho, ancho, nivel);
  let interior = escalar(0.0, 0.12, nivel);
  var sierra = 0.0;
  if (interior > 0.0) {
    let pliegue = capas(p * 4.7, 18.0, s ^ 60u, 6u, 0.56, pixel);
    let cresta = 1.0 - escalar(0.0, 0.19 + pixel * 5.0, abs(pliegue));
    sierra = interior * cresta * cresta * escalar(0.04, 0.31, nivel + a * 0.24) * (1.0 - escalar(0.25, 0.8, pixel * 18.0));
  }
  return Corteza(nivel, tierra, sierra, escala * (0.0022 * interior * nivel + 0.0016 * sierra));
}
struct Paisaje { color: vec3f, hielo: f32 }
fn paisaje(d: vec3f, s: u32, c: Corteza, fondo_mar: vec3f, arena: vec3f, pixel: f32) -> Paisaje {
  let azul = mix(vec3f(0.004, 0.021, 0.072), fondo_mar, 0.42);
  let bajo = escalar(-0.095, 0.005, c.nivel);
  let mar = mix(azul, vec3f(0.019, 0.34, 0.31), bajo * bajo);
  var suelo = mar;
  let latitud = abs(d.z);
  let veta = capas(d * 13.0, 13.0, s ^ 70u, 6u, 0.57, pixel);
  if (c.tierra > 0.0) {
    let clima = capas(d * 3.5, 3.5, s ^ 80u, 5u, 0.51, pixel);
    let seco = escalar(-0.12, 0.26, clima + 0.19 - 0.95 * abs(latitud - 0.41) + 0.32 * veta);
    let verde = mix(vec3f(0.017, 0.064, 0.023), vec3f(0.115, 0.17, 0.048), escalar(-0.4, 0.45, veta));
    let ocre = mix(vec3f(0.47, 0.26, 0.095), arena, 0.55);
    let roca = mix(vec3f(0.15, 0.115, 0.091), vec3f(0.79), escalar(0.8, 1.4, c.sierra + 0.75 * latitud + 0.3 * veta));
    suelo = mix(mix(verde, ocre, seco), roca, escalar(0.08, 0.72, c.sierra));
    suelo = mix(vec3f(0.44, 0.33, 0.18), suelo, escalar(0.0, 0.019, c.nivel)) * (0.94 + 0.46 * veta);
  }
  let hielo = escalar(0.89, 0.97, latitud + 0.12 * veta);
  return Paisaje(mix(mix(mar, suelo, c.tierra), vec3f(0.69, 0.78, 0.85), hielo), hielo);
}
struct Ciclon { q: vec3f, estira: f32, brazos: f32 }
fn centro_de_ciclon(i: u32) -> vec4f {
  if (i == 0u) { return vec4f(0.86, 0.24, 0.45, 0.49); }
  if (i == 1u) { return vec4f(-0.51, 0.77, -0.39, 0.38); }
  if (i == 2u) { return vec4f(-0.78, -0.31, 0.54, 0.44); }
  if (i == 3u) { return vec4f(0.37, -0.87, -0.34, 0.53); }
  if (i == 4u) { return vec4f(0.18, 0.62, 0.76, 0.26); }
  if (i == 5u) { return vec4f(-0.6, -0.47, -0.65, 0.23); }
  if (i == 6u) { return vec4f(0.87, 0.33, -0.36, 0.22); }
  return vec4f(-0.23, -0.91, 0.35, 0.31);
}
fn ciclon(d: vec3f, pixel: f32) -> Ciclon {
  for (var i = 0u; i < 8u; i++) {
    let c = centro_de_ciclon(i); let radio = c.w;
    let eje = normalize(c.xyz);
    let h = dot(d, eje);
    if (h <= 1.0 - 0.5 * radio * radio || pixel >= radio) { continue; }
    let r = length(d - eje) / radio;
    let fuerza = (1.0 - escalar(0.15, 1.0, pixel / radio)) * 7.4;
    let giro = fuerza * (1.0 - r) * (1.0 - r) * select(-1.0, 1.0, eje.z > 0.0);
    let radial = eje * h;
    let q = radial + (d - radial) * cos(giro) + cross(eje, d) * sin(giro);
    let estira = 1.0 + 2.0 * fuerza * r * (1.0 - r);
    let ancho = 0.14 * radio + pixel * estira;
    let brazo = 1.0 - escalar(0.0, ancho, abs(q.x * eje.y - q.y * eje.x));
    let ojo = 1.0 - escalar(0.02, 0.13, r);
    let forma = (0.53 * brazo - 0.13 - 0.77 * ojo) * (1.0 - escalar(0.52, 1.0, r));
    return Ciclon(q, estira, forma * fuerza / 7.4);
  }
  return Ciclon(d, 1.0, 0.0);
}
// Cuánta nube hay hacia `d` y qué tan espesa es.
fn nubes_de_planeta(d: vec3f, s: u32, pixel: f32) -> vec2f {
  let fase = 6.283185307179586 * fraccion(revolver(@amplio extender(s ^ 917u) @normal vec2u(s ^ 917u, 0u) @finA ));
  let co = cos(fase); let se = sin(fase);
  let c = ciclon(vec3f(co * d.x - se * d.y, se * d.x + co * d.y, d.z), pixel);
  let q = c.q;
  let viento = capas(q * 3.3, 3.3 * c.estira, s ^ 100u, 4u, 0.52, pixel);
  let frente = vec3f(2.7 * q.x + viento, 2.7 * q.y - viento, 7.3 * q.z + 1.45 * viento);
  let banda = capas(frente, 12.0 * c.estira, s ^ 110u, 5u, 0.55, pixel);
  let masa = banda + 0.32 * viento + c.brazos;
  let grupo = escalar(-0.19, 0.16, masa);
  let grumo = capas(q * 48.0 + frente, 60.0 * c.estira, s ^ 130u, 6u, 0.62, pixel);
  let hilo = capas(vec3f(9.0 * q.x, 9.0 * q.y, frente.z * 5.0), 60.0 * c.estira, s ^ 150u, 4u, 0.55, pixel);
  let velo = 0.36 * escalar(0.04, 0.47, hilo + 0.45 * banda);
  let densidad = masa + grupo * (0.61 * grumo + 0.18 * hilo);
  let espesor = escalar(0.07, 0.58, densidad);
  let borde = min(0.18, 3.0 * pixel * c.estira);
  return vec2f(mix(velo, 1.0, escalar(-0.025 - borde, 0.31 + borde, densidad)), espesor);
}
fn planeta_de_cine(m: Hecha, base: Toca, d: vec3f, astro: Astro, solo: bool) -> Toca {
  let s = m.semilla; let pixel = astro.pixel;
  let c = corteza(d, s, m.escala, pixel);
  if (solo) { return Toca(vec3f(0.0), 0.0, 1.0, c.alto); }
  var cielo = vec2f(0.0); var sombra = 0.0; var dia = 1.0;
  let h = dot(d, astro.sol);
  if (dot(astro.sol, astro.sol) > 0.0) { dia = escalar(-0.06, 0.02, h); }
  // Primero las nubes de arriba; después, de día, las que tapan el sol.
  for (var vuelta = 0u; vuelta < 2u; vuelta++) {
    if (vuelta == 1u && h <= 0.0) { break; }
    var hacia = d;
    if (vuelta == 1u) { hacia = normalize(d + astro.sol * (0.012036 / (sqrt(h * h + 0.012036) + h))); }
    let x = nubes_de_planeta(hacia, s, pixel);
    if (vuelta == 0u) { cielo = x; } else { sombra = x.x * escalar(0.0, 0.08, h); }
  }
  let p = paisaje(d, s, c, base.color, m.otro, pixel);
  let blanco = mix(vec3f(0.48, 0.56, 0.66), vec3f(0.97), cielo.y);
  let color = mix(p.color * (1.0 - 0.68 * sombra), blanco, cielo.x);
  var aspereza = 1.0;
  let mar = (1.0 - c.tierra) * (1.0 - p.hielo) * (1.0 - escalar(0.0, 0.23, max(cielo.x, sombra))) * dia;
  if (mar > 0.0) {
    let ola = capas(vec3f(43.0 * d.x, 119.0 * d.y, 85.0 * d.z), 119.0, s ^ 170u, 5u, 0.56, pixel);
    aspereza = mix(1.0, 0.27 + 0.17 * escalar(-0.32, 0.32, ola), mar);
  }
  return Toca(clamp(color * dia, vec3f(0.0), vec3f(1.0)), 0.0, aspereza, c.alto);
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
// El material en `q`, medido desde el centro, y lo alto a un paso de ahí por cada lado.
struct Globo { t: Toca, hu: f32, hv: f32 }
fn globo(m: Hecha, base: Toca, q: vec3f, eu: vec3f, ev: vec3f, paso: f32, astro: Astro) -> Globo {
  var g = Globo(base, 0.0, 0.0);
  for (var vuelta = 0u; vuelta < 3u; vuelta++) {
    if (vuelta > 0u && paso <= 0.0) { break; }
    var p = q;
    if (vuelta == 1u) { p += eu * paso; }
    if (vuelta == 2u) { p += ev * paso; }
    let d = normalize(p); let solo = vuelta > 0u;
    var t = base;
    if (m.clase == 15u) { t = planeta_de_cine(m, base, d, astro, solo); } else { t = planeta_sencillo(m, base, d, solo); }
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
