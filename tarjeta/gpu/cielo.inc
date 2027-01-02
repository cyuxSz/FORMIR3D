// Lo que solo la cámara ve del cielo. `estrellas` y `nebulosa` son las de `pantalla/trazador.blood`; lo demás lo traduce `a_blood.py` a `pantalla/orbes.blood`.
static const char *const CIELO = TEXTO(
fn estrellas(d: vec3f, punto: f32) -> vec3f {
  let base = floor(d * 70.0);
  var luz = vec3f(0.0);
  for (var i = 0u; i < 27u; i++) {
    let c = base + vec3f(f32(i % 3u) - 1.0, f32(i / 3u % 3u) - 1.0, f32(i / 9u) - 1.0);
    if (dado(c.x, c.y, c.z, 900u) > 0.09) { continue; }
    let donde = c + vec3f(dado(c.x, c.y, c.z, 901u), dado(c.x, c.y, c.z, 902u), dado(c.x, c.y, c.z, 903u));
    if (abs(length(donde) - 70.0) > 0.5) { continue; }
    let lejos = d - normalize(donde);
    let r = dado(c.x, c.y, c.z, 904u); let r2 = r * r; let r4 = r2 * r2;
    let ancho = 0.00042 + 0.0004 * r4;
    let radio = max(ancho, min(0.52 * punto, 0.0023));
    let a = dot(lejos, lejos) / (radio * radio);
    if (a > 9.0) { continue; }
    let calor = dado(c.x, c.y, c.z, 905u);
    luz += vec3f(0.75 + 0.35 * calor, 0.88 + 0.05 * calor, 1.2 - 0.5 * calor) * (exp(-a) * (ancho * ancho / (radio * radio)) * (0.12 + 4.5 * r4 * r2 * r));
  }
  return luz;
}
fn nebulosa(d: vec3f) -> vec3f {
  let banda = dot(d, vec3f(0.25, -0.45, 0.86));
  let g = max(nubes(d * 2.3, 6u, 700u) + 0.35 - 2.2 * banda * banda, 0.0);
  let polvo = escalar(-0.05, 0.4, nubes(d * 5.2, 6u, 720u) + 0.12);
  return vec3f(0.05, 0.045, 0.085) * (g * polvo) + vec3f(0.1, 0.04, 0.035) * (g * g * g * polvo);
}
// Un cielo a la medida. `tipo` 1 es una nebulosa que alumbran estrellas jóvenes, 2 un velo de hilos y 3 la franja de una galaxia vista desde dentro.
struct Boveda {
  uno: vec3f, dos: vec3f, tres: vec3f, hacia: vec3f, tipo: u32, semilla: u32, fuerza: f32, abre: f32, polvo: f32, hilos: f32, instante: f32
}
// `halo` y `contraste` son del agujero negro: su resplandor y cuánto más brilla el lado que viene hacia acá.
// Un astro lejano. `clase` 1 es una galaxia, 2 un agujero negro con su disco y 3 un cometa. `eje` es hacia dónde se inclina o va su cola.
struct Lejano { hacia: vec3f, eje: vec3f, tono: vec3f, otro: vec3f, clase: u32, semilla: u32, tamano: f32, fuerza: f32, ladeo: f32, halo: f32, contraste: f32 }
// Lo que deja una estrella al morir y los gases que brillan solos. 4 es una burbuja con el centro encendido, 5 dos alas, 6 una mano de gas y 7 un velo de color parejo.
fn restos(d: vec3f, c: Boveda, pixel: f32) -> vec4f {
  let s = c.semilla + 7400u; let otro_ = select(vec3f(0.0, 0.0, 1.0), vec3f(0.0, 1.0, 0.0), abs(c.hacia.z) > 0.9); let lado = normalize(cross(otro_, c.hacia)); let arriba = cross(c.hacia, lado);
  let ang = 0.8 * suerte(3u, s) - 0.4; let e1 = lado * cos(ang) + arriba * sin(ang); let e2 = arriba * cos(ang) - lado * sin(ang);
  let frente = dot(d, c.hacia); let u = dot(d, e1) / (0.5 * c.abre); let v = dot(d, e2) / (0.5 * c.abre);
  let q = fluir(d, s, 3.4, 0.07, 5u, c.instante * 0.04, pixel); let nube = monton(q * 4.0, 4.0, s + 20u, 9u, 0.62, pixel);
  if (c.tipo == 7u) {
    // Estar dentro del gas: un color fuerte en todo el cielo, con cortinas y huecos.
    let hondo = monton(q * 1.7, 1.7, s + 30u, 9u, 0.6, pixel); let hebra = crestas(q * 3.2, 3.2, s + 40u, 8u, pixel);
    let cortina = escalar(-0.3, 0.6, hondo + 0.45 * nube); let foco = exp(-(1.0 - frente) * 3.2 / c.abre);
    let luz = mix(c.tres, c.uno, cortina) * (0.1 + 0.5 * cortina * cortina) + c.dos * (foco * (0.04 + 0.55 * cortina * cortina) + c.hilos * 1.3 * hebra * hebra * hebra * hebra * cortina);
    let tapa = clamp(c.polvo * escalar(0.0, 0.4, monton(q * 2.6 + vec3f(4.0), 2.6, s + 60u, 8u, 0.6, pixel) + 0.06), 0.0, 0.95);
    return vec4f(luz * ((1.0 - tapa) * c.fuerza), 1.0 - 0.6 * tapa - 0.25 * cortina);
  }
  if (frente < 0.1) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  let r = sqrt(u * u + v * v); let vira = atan2(v, u); let rueda = vec3f(cos(vira), sin(vira), 0.0);
  if (c.tipo == 4u) {
    // La cáscara es una lámina: brilla donde se ve de canto. Adentro, hilos que salieron del centro.
    let borde = 1.0 + 0.1 * onda(rueda * 1.3 + vec3f(0.4), s + 50u).x + 0.05 * nube; let x = r / borde;
    let canto = select(0.0, 0.2 / sqrt(max(1.0 - x * x, 0.012)), x < 1.0) * escalar(1.0, 0.985, x) + 0.35 * exp(-(x - 1.0) * (x - 1.0) * 900.0);
    let lamina = 0.35 + 1.3 * escalar(-0.35, 0.45, monton(vec3f(rueda.xy * 3.0, x * 9.0) + vec3f(nube * 0.6), 9.0, s + 60u, 7u, 0.6, pixel * 2.0)) * escalar(-0.6, 0.7, onda(rueda * 1.1, s + 66u).x + 0.35);
    let hebra = crestas(vec3f(rueda.xy * 2.2, r * 1.6) + (q - d) * 5.0 + vec3f(0.5 * nube), 7.0, s + 70u, 9u, pixel * 2.0);
    let dentro = escalar(0.8, 0.45, r + 0.5 * nube) * escalar(0.03, 0.24, r) * escalar(0.02, 0.5, abs(sin(vira + 0.8)) + 0.7 * nube);
    let hilo = hebra * hebra * hebra; let luz = c.uno * (canto * lamina * 0.8) + (c.dos * (hilo * 3.4 + 0.07) + c.tres * (0.22 * hebra)) * (dentro * c.hilos) + vec3f(1.0) * (exp(-r * r * 9000.0) * 8.0);
    return vec4f(luz * c.fuerza, 1.0 - clamp(dentro * hebra * c.polvo, 0.0, 0.7));
  }
  if (c.tipo == 5u) {
    // Dos chorros de gas caliente que abren el polvo; en la cintura queda la estrella que los sopla.
    let talle = 0.1 + 0.62 * sqrt(max(abs(u) - 0.02, 0.0)) * escalar(1.9, 0.9, abs(u)); let x = abs(v) / max(talle, 0.02) + 0.3 * nube; let ala = escalar(1.08, 0.55, x) * escalar(1.65, 0.8, abs(u) + 0.35 * nube);
    let muro = exp(-(x - 1.0) * (x - 1.0) * 26.0) * escalar(1.8, 0.7, r); let espuma = crestas(q * 7.0 + vec3f(0.5 * nube), 7.0, s + 80u, 9u, pixel);
    let polvo = clamp(c.polvo * 1.7 * escalar(-0.25, 0.35, nube + 0.1) * escalar(0.5, 1.15, x) * escalar(2.8, 1.0, r), 0.0, 0.97); let llega = 0.1 / (0.06 + r * r);
    let luz = mix(c.uno, vec3f(1.0), 0.3 * escalar(1.0, 0.2, r)) * (ala * (0.12 + 1.9 * espuma * espuma * c.hilos) * (0.5 + 0.5 * llega)) + c.dos * (muro * (0.12 + 0.6 * llega) * (0.6 + 1.4 * espuma)) + c.tres * (polvo * (0.12 + 0.55 * llega) * (0.7 + nube));
    return vec4f((luz + c.dos * (exp(-r * r * 260.0) * 1.6)) * c.fuerza, 1.0 - max(polvo * (1.0 - ala), ala * 0.55));
  }
  // Una mano: cinco dedos de gas azul que salen de una palma muy caliente y alcanzan brasas rojas.
  let palma = exp(-((u + 0.12) * (u + 0.12) * 5.0 + (v + 0.3) * (v + 0.3) * 7.0)); var dedos = 0.0;
  for (var vuelta = 0u; vuelta < 5u; vuelta++) {
    let k = f32(vuelta) - 2.0; let largo = 1.02 - 0.1 * k * k + 0.12 * suerte(vuelta, s + 90u); let y = v + 0.25; let x = u + 0.12 - k * (0.15 + 0.17 * y) - 0.1 * nube * (0.5 + y);
    let grosor = 0.085 * escalar(largo + 0.15, 0.1, y) + 0.012; dedos = max(dedos, exp(-x * x / (grosor * grosor)) * escalar(-0.2, 0.15, y) * escalar(largo, largo - 0.35, y + 0.3 * nube));
  }
  let fibra = crestas(vec3f(u * 6.0, v * 1.6, 0.3) + (q - d) * 6.0 + vec3f(0.35 * nube), 6.0, s + 100u, 9u, pixel * 2.0); let cuerpo = max(palma, dedos * 0.8);
  let brasas = escalar(0.05, 0.4, monton(q * 9.0, 9.0, s + 120u, 8u, 0.66, pixel)) * escalar(0.2, 0.75, v + 0.5 * nube) * escalar(1.6, 0.8, r + 0.5 * nube);
  let luz = c.uno * (cuerpo * (0.18 + 2.2 * fibra * fibra * c.hilos)) + mix(c.uno, vec3f(1.0), 0.75) * (palma * palma * palma * palma * (0.15 + 1.5 * fibra * fibra)) + c.dos * (brasas * (0.12 + 3.4 * fibra * fibra)) + c.tres * (0.12 * exp(-r * r * 1.2) * (1.0 + 1.5 * nube));
  return vec4f(luz * c.fuerza, 1.0 - clamp(cuerpo * 0.5 + brasas * 0.4, 0.0, 0.85));
}
// Estrellas a la medida: `cantidad` de 0 a 1, `picos` es el largo de las puntas de luz de las grandes y `tinte` lleva las cálidas y las frías a un solo color.
fn chispas_en(d: vec3f, cantidad: f32, picos: f32, tinte: vec4f, s: u32, pixel: f32) -> vec3f {
  var luz = vec3f(0.0); if (cantidad <= 0.0) { return luz; }
  for (var vez = 0u; vez < 3u; vez++) {
    let hay = select(select(150.0, 46.0, vez == 1u), 11.0, vez == 2u); let base = floor(d * hay); let grande = vez == 2u; let racimo = select(escalar(-0.5, 0.6, onda(d * 3.3, s + 5u).x + 0.5 * onda(d * 9.0, s + 6u).x), 0.8, grande);
    for (var i = 0u; i < 27u; i++) {
      let g = base + vec3f(f32(i % 3u) - 1.0, f32(i / 3u % 3u) - 1.0, f32(i / 9u) - 1.0); let h = grano_orbe(u32(i32(g.x) + 4096), u32(i32(g.y) + 4096), u32(i32(g.z) + 4096), s + vez);
      if (f32(h & 1023u) > 1023.0 * cantidad * cantidad * racimo * select(0.55, 0.3, grande)) { continue; }
      let donde = g + vec3f(suerte(h, s + 11u), suerte(h, s + 12u), suerte(h, s + 13u)); if (abs(length(donde) - hay) > 0.5) { continue; }
      let c = normalize(donde); let lejos = d - c; let l2 = dot(lejos, lejos); let r = suerte(h, s + 14u); let mide = max(pixel * 0.7, select(0.0005, 0.0011, grande)) * select(0.75 + 0.6 * r * r, 0.6 + 1.3 * r * r * r, grande);
      if (l2 > select(16.0 * mide * mide, 0.02, grande)) { continue; }
      let calor = suerte(h, s + 15u); let propio = select(mix(vec3f(1.0, 0.86, 0.7), vec3f(1.0, 0.45, 0.16), calor * 2.0), mix(vec3f(0.8, 0.92, 1.0), vec3f(0.2, 0.6, 1.0), calor * 2.0 - 1.0), calor > 0.5); let tono = mix(propio, tinte.xyz, tinte.w);
      let a = l2 / (mide * mide); let fuerte = select(0.04 + 2.4 * r * r * r * r * r * r, 1.5 + 11.0 * r * r * r, grande); luz += mix(tono, vec3f(1.0), 0.35 * exp(-a)) * (exp(-a) * fuerte);
      if (grande) {
        // La luz se riega alrededor y, como en un telescopio, hace cuatro puntas.
        let e = normalize(cross(c, vec3f(0.31, 0.22, 0.92))); let f = cross(c, e); let x = dot(lejos, e); let y = dot(lejos, f); let largo = (0.002 + 0.03 * r * r * r * r) * picos;
        let punta = exp(-abs(y) / (mide * 0.45)) * exp(-abs(x) / max(largo, 0.00001)) + exp(-abs(x) / (mide * 0.45)) * exp(-abs(y) / max(largo, 0.00001));
        luz += tono * ((punta * 0.8 * step(0.001, picos) + 0.07 * exp(-sqrt(l2) / 0.006)) * (0.15 + 2.4 * r * r));
      }
    }
  }
  return luz;
}
// La luz en `xyz` y cuánto deja ver de lo que está detrás en `w`.
fn cosmos_en(d: vec3f, c: Boveda, pixel: f32) -> vec4f {
  let s = c.semilla + 7000u; let cerca = dot(d, c.hacia);
  if (c.tipo == 3u) {
    // La franja: `hacia` es su centro, ancho y cálido, y el polvo la parte en ramas.
    let q = fluir(d, s, 3.0, 0.05, 4u, 0.0, pixel); let eje = cross(c.hacia, vec3f(0.52, -0.43, 0.74)); let n = select(normalize(cross(c.hacia, select(vec3f(0.0, 0.0, 1.0), vec3f(0.0, 1.0, 0.0), abs(c.hacia.z) > 0.9))), normalize(eje), length(eje) > 0.000001); let alto = dot(q, n);
    let bulbo = exp(-(1.0 - cerca) * 16.0); let ancho = 0.055 * c.abre * (1.0 + 1.2 * bulbo); let x = alto * alto / (ancho * ancho);
    let nube = monton(q * 6.0, 6.0, s + 20u, 9u, 0.62, pixel);
    let franja = (exp(-x) + 0.25 * exp(-x * 0.2)) * (0.45 + 1.1 * escalar(-0.3, 0.4, nube));
    let rama = monton(q * 8.0 + vec3f(3.0), 8.0, s + 40u, 10u, 0.66, pixel) + 0.55 * (crestas(q * 11.0, 11.0, s + 50u, 8u, pixel) - 0.32);
    let tapa = clamp(c.polvo * 1.2 * escalar(-0.16, 0.42, rama + 0.16 - 0.13 * x) * exp(-x * 0.7), 0.0, 0.96);
    let rosa = escalar(0.2, 0.4, monton(q * 16.0, 16.0, s + 60u, 6u, 0.62, pixel)) * exp(-x * 2.0);
    // Las estrellas que no se separan a la vista son un grano muy fino.
    let polvillo = max(0.0, 0.85 + 0.75 * monton(d * 170.0, 170.0, s + 80u, 4u, 0.85, pixel));
    let calido = clamp(bulbo * 1.3, 0.0, 1.0);
    let luz = mix(c.uno, c.dos, calido) * (franja * polvillo * (0.5 + 1.1 * bulbo)) * mix(vec3f(1.0), vec3f(1.0, 0.62, 0.36), tapa) + c.tres * (rosa * 0.4);
    return vec4f(luz * ((1.0 - tapa) * c.fuerza), 1.0 - tapa * 0.95);
  }
  if (c.tipo == 2u) {
    // Una burbuja que se expande: láminas de gas vistas de canto. Solo brilla su filo.
    let q = fluir(d, s, 2.2, 0.06, 4u, c.instante * 0.05, pixel); var luz = vec3f(0.0);
    let zona = escalar(1.0 - 0.5 * c.abre, 1.0 - 0.12 * c.abre, cerca + 0.12 * onda(d * 3.0, s).x);
    // Las láminas van alrededor del centro: por eso el dibujo se aprieta hacia fuera y se alarga de lado.
    for (var vuelta = 0u; vuelta < 3u; vuelta++) {
      let p = (q * 1.5 + c.hacia * (dot(q, c.hacia) * 7.0)) * (1.0 + 0.35 * f32(vuelta)); let hebra = crestas(p, 9.0, s + 20u + vuelta * 9u, 8u, pixel);
      let sitio = escalar(-0.12, 0.3, monton(d * 3.1, 3.1, s + 60u + vuelta, 4u, 0.6, pixel));
      let tono = select(select(c.uno, c.dos, vuelta == 1u), c.tres, vuelta == 2u);
      luz += tono * (sitio * (0.05 * hebra + 9.0 * hebra * hebra * hebra * hebra));
    }
    return vec4f(luz * (zona * c.fuerza), 1.0);
  }
  if (c.tipo == 8u) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  if (c.tipo > 3u) { return restos(d, c, pixel); }
  // Gas y polvo con fondo, alumbrados por las estrellas que nacieron en medio. Se camina de cerca a lejos.
  var luz = vec3f(0.0); var pasa = 1.0; let largo = 1.9 / 22.0; let estrella = c.hacia * 1.5;
  for (var vuelta = 0u; vuelta < 22u; vuelta++) {
    let p = d * (0.62 + largo * f32(vuelta)); let tuerce = onda(p * 1.9 + vec3f(2.0), s + 12u).yzw; let rel = p - estrella + tuerce * (0.1 * c.abre); let lejos = length(rel) / (0.95 * c.abre);
    if (lejos > 1.25 || pasa < 0.02) { continue; }
    let q = p * 1.7 + vec3f(0.22, 0.0, 0.1) * onda(p * 1.3, s + 10u).x + vec3f(c.instante * 0.01);
    let grueso = monton(q, 1.7, s + 20u, 7u, 0.55, pixel); let nudo = crestas(q * 2.6, 4.4, s + 40u, 4u, pixel) - 0.3;
    // El viento de las estrellas vació el centro y dejó muros alrededor.
    let muro = grueso * 1.5 + nudo * 0.45 * c.hilos + (c.polvo - 0.86) + 0.55 * escalar(0.15, 0.7, lejos) - 1.3 * escalar(0.7, 1.25, lejos) - 0.75 * escalar(0.05, 0.7, -dot(rel, c.hacia) / c.abre);
    let polvo = escalar(0.0, 0.3, muro);
    let hacia_luz = monton(q - normalize(rel) * 0.13, 1.7, s + 20u, 4u, 0.55, pixel);
    let da = clamp(0.5 + 2.4 * (grueso - hacia_luz), 0.0, 1.6); let llega = 0.13 / (0.09 + lejos * lejos);
    let gas = (c.uno * escalar(1.2, 0.1, lejos) + mix(c.uno, vec3f(1.0), 0.45) * (0.16 * llega)) * (0.15 + 1.1 * escalar(-0.3, 0.3, grueso + 0.4 * nudo));
    let orilla_ = polvo * (1.0 - polvo) * 4.0;
    let tinte = mix(c.tres, c.dos, clamp(da * 0.9, 0.0, 1.0)) * (0.05 + da * da * llega * (0.8 + 2.4 * orilla_));
    let tapa = 1.0 - exp(-polvo * 22.0 * largo);
    luz += (tinte * (tapa * 1.7) + gas * (largo * 1.1)) * pasa; pasa *= 1.0 - tapa;
  }
  return vec4f(luz * c.fuerza, pasa);
}
// Dónde cae `d` visto desde el astro, en veces su tamaño.
fn lugar_de(d: vec3f, a: Lejano) -> vec3f {
  let lado = normalize(a.eje - a.hacia * dot(a.eje, a.hacia)); let otro = cross(a.hacia, lado);
  return vec3f(dot(d, lado), dot(d, otro), dot(d, a.hacia)) / a.tamano;
}
fn galaxia(p: vec3f, a: Lejano, pixel: f32) -> vec4f {
  let y = p.y / max(0.12, a.ladeo); let r = sqrt(p.x * p.x + y * y); let lejos = length(p.xy); if (lejos > 1.6) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  let ancho = pixel / a.tamano; let vira = atan2(y, p.x) + 3.4 * log(r + 0.06); let brazo = 0.5 + 0.5 * cos(2.0 * vira);
  let q = vec3f(cos(vira) * r, sin(vira) * r, 0.3) * 6.0; let trama = monton(q, 6.0, a.semilla + 8000u, 8u, 0.62, ancho / max(0.2, a.ladeo));
  let disco = exp(-r * 3.4) * escalar(1.5, 0.7, r); let nudo = escalar(0.12, 0.4, trama) * brazo * escalar(0.12, 0.3, r);
  let bulbo = exp(-(p.x * p.x + p.y * p.y * 1.7) * 90.0); let halo = exp(-lejos * 9.0) * escalar(1.6, 0.8, lejos);
  let polvo = escalar(0.0, 0.3, 0.2 + trama - 0.45 * brazo) * escalar(0.08, 0.2, r) * 0.6;
  let luz = a.otro * (bulbo * 2.6 + halo * 0.8) + mix(a.otro, a.tono, escalar(0.05, 0.35, r)) * (disco * (0.25 + 1.4 * brazo * brazo) * (1.0 + 1.3 * trama) * (1.0 - polvo)) + a.tono * (nudo * disco * 2.2);
  return vec4f(max(luz, vec3f(0.0)) * a.fuerza, 1.0 - clamp(bulbo + disco * 0.5, 0.0, 0.9));
}
// Lo que le pasa a una mirada que cruza un astro: su luz, cuánto deja ver de atrás y hacia dónde sale.
struct Cruza { luz: vec3f, pasa: f32, sigue: vec3f }
// El gas del disco en el radio `r`, medido en radios del horizonte. El dibujo se renueva poco a poco: si no, el giro lo enrollaría sin fin.
fn gas_del_disco(r: f32, vira: f32, s: u32, instante: f32, pixel: f32) -> f32 {
  let ritmo = 0.9 / (r * sqrt(r)) * 1.3; let t = instante / 24.0; var suma = 0.0;
  for (var vez = 0u; vez < 2u; vez++) {
    let fase = t + 0.5 * f32(vez); let vuelta = floor(fase); let va = fase - vuelta; let gira_ = vira - (va + 0.6) * 24.0 * ritmo;
    let q = vec3f(cos(gira_) * 4.2, sin(gira_) * 4.2, r * 3.4 + 0.5 * f32(vez)); let e = s + u32(vuelta) % 1000u * 3u + vez;
    suma += monton(q, 3.4, e, 9u, 0.68, pixel) * 1.1 * (1.0 - abs(2.0 * va - 1.0));
  }
  return suma;
}
// Un agujero negro sin giro: cada mirada se dobla según la gravedad (la órbita de un fotón) y recoge el gas que atraviesa. El tamaño es el de su sombra, 2.6 horizontes.
fn agujero(d: vec3f, p: vec3f, a: Lejano, pixel: f32, instante: f32) -> Cruza {
  let b = length(p.xy) * 2.598; if (b > 24.0) { return Cruza(vec3f(0.0), 1.0, d); }
  let arriba = select(-1.0, 1.0, cross(a.hacia, normalize(a.eje - a.hacia * dot(a.eje, a.hacia))).z >= 0.0);
  // El arco de la parte de atrás queda siempre hacia arriba.
  let n = vec3f(0.0, sqrt(max(0.0, 1.0 - a.ladeo * a.ladeo)) * arriba, -a.ladeo); let ax = vec3f(1.0, 0.0, 0.0); let ay = cross(n, ax);
  var x = vec3f(p.x * 2.598, p.y * 2.598, -26.0); var v = vec3f(0.0, 0.0, 1.0); let giro = cross(x, v); let h2 = dot(giro, giro);
  var luz = vec3f(0.0); var pasa = 1.0; let punto = pixel / a.tamano * 2.598;
  for (var vuelta = 0u; vuelta < 140u; vuelta++) {
    let r = length(x); if (r < 1.02 || pasa < 0.02 || (r > 27.0 && dot(x, v) > 0.0)) { break; }
    let largo = clamp(0.13 * (r - 0.75), 0.04, 1.4); let r2 = r * r;
    let medio = v + x * (-0.75 * h2 / (r2 * r2 * r) * largo); let y = x + medio * largo; let ry = length(y); let ry2 = ry * ry;
    v = medio + y * (-0.75 * h2 / (ry2 * ry2 * ry) * largo);
    let alto = dot(x, n); let baja = dot(y, n);
    if (ry > 2.2 && ry < 14.0) {
      // Tres láminas le dan cuerpo al disco: la de en medio es densa y las otras son jirones.
      for (var capa = 0u; capa < 3u; capa++) {
        let sube = (f32(capa) - 1.0) * 0.024; let h0 = alto - sube * r; let h1 = baja - sube * ry; if (h0 * h1 > 0.0 || h0 == h1) { continue; }
        let q = mix(x, y, h0 / (h0 - h1)); let en = q - n * dot(q, n); let rho = length(en); if (rho < 2.25 || rho > 13.5) { continue; }
        let hilo = gas_del_disco(rho, atan2(dot(en, ay), dot(en, ax)), a.semilla + 8200u + capa * 211u, instante, punto * 2.0);
        // Lo que viene hacia acá se ve más brillante y más azul; lo hondo pierde fuerza al salir.
        let beta = sqrt(0.5 / max(rho - 1.0, 0.6)); let hacia_ = dot(cross(n, en / rho), -normalize(v));
        let corre = mix(1.0, sqrt(max(0.0, 1.0 - 1.0 / rho)) * sqrt(1.0 - beta * beta) * 1.6, a.contraste) / (1.0 - beta * hacia_ * a.contraste);
        let calor = pow(3.0 / rho, 1.35) * escalar(2.25, 2.7, rho) * corre * corre * corre;
        let orilla_ = escalar(12.0, 5.0, rho + 4.5 * hilo); let tupido = select(escalar(0.0, 0.42, hilo), escalar(-0.5, 0.1, hilo), capa == 1u) * orilla_ * escalar(2.25, 2.5, rho);
        let claro = calor * (0.55 + 0.9 * tupido); let tinte = mix(mix(a.tono * 0.4, a.tono, escalar(0.02, 0.14, claro)), a.otro, escalar(0.12, 0.42, claro));
        let brilla = calor * mix(0.2 + 2.4 * escalar(-0.42, 0.5, hilo) * escalar(-0.42, 0.5, hilo), 0.95 + 0.9 * hilo, escalar(5.5, 2.4, rho));
        luz += tinte * (brilla * tupido * pasa * 4.2); pasa *= 1.0 - tupido * 0.72;
      }
      // Un velo tenue de gas caliente arriba y abajo del disco.
      let lejos = abs(baja) / (0.16 * ry); luz += mix(a.tono, a.otro, 0.5) * (exp(-lejos * lejos) * exp(-ry * 0.42) * largo * 0.16 * pasa);
    }
    x = y;
  }
  // El resplandor: la luz del disco se riega en la cámara y aclara hasta la sombra.
  let cerca = b / 2.598; let plano = abs(dot(vec3f(p.xy, 0.0), n)); let ancho_ = length(p.xy);
  luz += mix(a.otro, vec3f(0.8, 0.95, 1.0), 0.45) * (a.halo * (0.1 * exp(-max(cerca - 1.3, 0.0) * 1.1) * (0.55 + 0.45 * min(cerca / 1.3, 1.0)) + 0.07 * exp(-plano * 3.5 - ancho_ * 0.55)));
  let sale = length(x); if (sale < 1.6 && dot(x, v) < 0.5 * sale) { return Cruza(luz * a.fuerza, 0.0, d); }
  // `v` vuelve al cielo: de su marco al de la toma. Lejos del astro la curva se apaga sin escalón.
  let lado = normalize(a.eje - a.hacia * dot(a.eje, a.hacia)); let otro = cross(a.hacia, lado); let w = normalize(v); let apaga = escalar(24.0, 14.0, b);
  return Cruza(luz * a.fuerza, pasa * escalar(2.6, 6.5, b), normalize(d + (lado * w.x + otro * w.y + a.hacia * (w.z - 1.0)) * apaga));
}
fn cometa(p: vec3f, a: Lejano, pixel: f32, instante: f32) -> vec4f {
  let r = length(p.xy); let ancho = pixel / a.tamano; var luz = a.otro * (exp(-r * r * 5200.0) * 6.0 + exp(-r * 26.0) * 0.9);
  if (p.x > 0.0 && p.x < 1.3) {
    // Dos colas: la de gas, recta y con hebras, y la de polvo, ancha y curva.
    let x = p.x; let cae = escalar(1.3, 0.15, x) * escalar(0.0, 0.02, x);
    let hebra = monton(vec3f(x * 3.0 - instante * 0.6, p.y / (0.02 + 0.12 * x) * 2.0, 1.0), 14.0, a.semilla + 8400u, 5u, 0.6, ancho);
    let v = p.y / (0.012 + 0.05 * x); luz += a.tono * (exp(-v * v) * cae * (0.45 + 0.9 * hebra) * exp(-x * 1.6));
    let w = (p.y - 0.34 * x * x) / (0.016 + 0.13 * x); luz += a.otro * (exp(-w * w) * cae * exp(-x * 2.3) * 0.55);
  }
  return vec4f(max(luz, vec3f(0.0)) * a.fuerza, 1.0);
}
// Una galaxia con barra: el centro es un huso y de sus puntas salen los brazos.
fn barrada(p: vec3f, a: Lejano, pixel: f32) -> vec4f {
  let y = p.y / max(0.12, a.ladeo); let r = sqrt(p.x * p.x + y * y); let lejos = length(p.xy); if (lejos > 1.6) { return vec4f(0.0, 0.0, 0.0, 1.0); }
  let ancho = pixel / a.tamano / max(0.2, a.ladeo); let bx = 0.82 * p.x + 0.57 * y; let by = 0.82 * y - 0.57 * p.x;
  let vira = atan2(by, bx) + 2.3 * log(max(r, 0.24) / 0.24); let ola = 0.5 + 0.5 * cos(2.0 * vira); let brazo = ola * ola * ola * escalar(0.16, 0.3, r) + 0.3 * exp(-(r - 0.3) * (r - 0.3) * 260.0);
  let q = vec3f(p.x, y, 0.7) * 7.0 + vec3f(cos(vira), sin(vira), 0.0) * (r * 1.5); let trama = monton(q, 8.0, a.semilla + 8600u, 9u, 0.68, ancho);
  let hebra = crestas(vec3f(p.x, y, 0.4) * 9.0 + vec3f(trama), 9.0, a.semilla + 8640u, 6u, ancho) - 0.3;
  let disco = exp(-r * 2.1) * escalar(1.4, 0.7, r); let barra = exp(-(bx * bx * 11.0 + by * by * 95.0)); let bulbo = exp(-r * r * 420.0);
  let polvo = clamp(escalar(0.1, 0.5, hebra + 0.25 * (0.5 + 0.5 * cos(2.0 * vira + 1.1))) * escalar(0.05, 0.2, r) * 0.75, 0.0, 0.9);
  // Racimos de estrellas nuevas, azules, y nubes rosas donde nacen.
  let racimo = escalar(0.2, 0.55, monton(vec3f(p.x, y, 2.0) * 30.0, 30.0, a.semilla + 8660u, 4u, 0.8, ancho)) * brazo;
  let rosa = escalar(0.38, 0.6, monton(vec3f(p.x, y, 5.0) * 24.0, 24.0, a.semilla + 8680u, 3u, 0.7, ancho)) * brazo;
  let luz = a.otro * (barra * 0.8 + exp(-lejos * 7.0) * 0.25) + vec3f(1.0, 0.98, 0.95) * (bulbo * 3.0) + (mix(a.otro, a.tono, escalar(0.1, 0.4, r)) * (disco * (0.05 + 0.75 * brazo) * max(0.25, 1.0 + 1.3 * trama)) + a.tono * (racimo * disco * 5.0) + vec3f(1.0, 0.16, 0.3) * (rosa * disco * 5.0)) * (1.0 - polvo);
  return vec4f(max(luz, vec3f(0.0)) * a.fuerza, 1.0 - clamp(barra + bulbo + disco * 0.5, 0.0, 0.9));
}
fn lejano_en(d: vec3f, a: Lejano, pixel: f32, instante: f32) -> Cruza {
  if (dot(d, a.hacia) < 0.2) { return Cruza(vec3f(0.0), 1.0, d); }
  let p = lugar_de(d, a);
  if (a.clase == 2u) { return agujero(d, p, a, pixel, instante); }
  var x = vec4f(0.0, 0.0, 0.0, 1.0);
  if (a.clase == 1u) { x = galaxia(p, a, pixel); } else if (a.clase == 4u) { x = barrada(p, a, pixel); } else { x = cometa(p, a, pixel, instante); }
  return Cruza(x.xyz, x.w, d);
}
);
