// Humo, vapor, nube, gas y nebulosa dentro de una caja, una bola o un cono. Las mismas cuentas que `Medio` en `pantalla/volumen.blood`.
// Solo lo lleva el programa `exponer_humo`: las escenas sin humo no cambian ni tardan más.
static const char *const VOLUMEN = TEXTO(
struct Medio {
  x: vec3f, y: vec3f, z: vec3f, o: vec3f, mitad: vec3f, forma: u32, tipo: u32, detalle: u32, semilla: vec2u,
  tope: f32, escala: f32, borde: f32, remolino: f32, funde: f32, segundo: f32, salto: vec3f, corre: vec3f, tono: vec3f, luz: vec3f, hacia: f32,
  denso: vec3f, luz_densa: vec3f, curva: vec3f, ventana: vec2f
}
// `a` y `b` en mm; vacío si `a` no es menor que `b`.
struct Recorte { a: f32, b: f32 }

// El dibujo lleva una semilla de 64 bits, así que no sirve `sal_de`.
fn suma64(a: vec2u, b: u32) -> vec2u { let x = a.x + b; return vec2u(x, a.y + select(0u, 1u, x < a.x)); }
fn ruido_de(p: vec3f, s: vec2u) -> f32 {
  let c = floor(clamp(p, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g = clamp(p - c, vec3f(0.0), vec3f(1.0));
  let f = g * g * (3.0 - 2.0 * g);
  let sal = por64(s, vec2u(0x7f4a7c15u, 0x9e3779b9u));
  let x0 = casilla(c.x); let x1 = casilla(c.x + 1.0);
  let y0 = casilla(c.y); let y1 = casilla(c.y + 1.0);
  let z0 = casilla(c.z); let z1 = casilla(c.z + 1.0);
  let a = mix(mix(celda(x0, y0, z0, sal), celda(x1, y0, z0, sal), f.x), mix(celda(x0, y1, z0, sal), celda(x1, y1, z0, sal), f.x), f.y);
  let b = mix(mix(celda(x0, y0, z1, sal), celda(x1, y0, z1, sal), f.x), mix(celda(x0, y1, z1, sal), celda(x1, y1, z1, sal), f.x), f.y);
  return mix(a, b, f.z) * 2.0 - 1.0;
}
fn nubes_de(p: vec3f, capas: u32, s: vec2u) -> f32 {
  var suma = 0.0; var peso = 0.5; var q = p;
  for (var vuelta = 0u; vuelta < capas; vuelta++) {
    suma += ruido_de(q, suma64(s, vuelta)) * peso;
    peso *= 0.5;
    q = vec3f(q.x * 1.62 + q.y * 1.18 + 7.3, q.y * 1.62 - q.x * 1.18 + 3.1, q.z * 2.03 + 1.7);
  }
  return suma;
}

// Un vector del mundo en los ejes del volumen.
fn en_ejes(m: Medio, v: vec3f) -> vec3f { return vec3f(dot(v, m.x), dot(v, m.y), dot(v, m.z)); }
// 0 caja, 1 bola, 2 cono. En estos ejes la caja va de -1 a 1.
fn cubierta(m: Medio, p: vec3f) -> f32 {
  let q = abs(p); let b = m.borde;
  if (q.x > 1.0 || q.y > 1.0 || q.z > 1.0) { return 0.0; }
  if (m.forma == 0u) {
    if (b == 0.0) { return 1.0; }
    return escalar(0.0, b, 1.0 - q.x) * escalar(0.0, b, 1.0 - q.y) * escalar(0.0, b, 1.0 - q.z);
  }
  let radio = (1.0 - p.z) * 0.5;
  var queda = 1.0 - dot(p, p);
  if (m.forma == 2u) { queda = radio * radio - q.x * q.x - q.y * q.y; }
  if (queda < 0.0) { return 0.0; }
  if (b == 0.0) { return 1.0; }
  let lado = escalar(0.0, b * (2.0 - b), queda);
  if (m.forma == 1u) { return lado; }
  return lado * escalar(0.0, b, p.z + 1.0);
}
// 0 humo, 1 vapor, 2 nube, 3 gas, 4 nebulosa.
fn dibujo(m: Medio, p: vec3f) -> f32 {
  var q = p;
  if (m.remolino > 0.0) {
    let r = p * 0.65 + vec3f(0.0, 0.0, m.segundo * 0.37);
    q += vec3f(ruido_de(r, suma64(m.semilla, 8u)), ruido_de(r, suma64(m.semilla, 9u)), ruido_de(r, suma64(m.semilla, 10u))) * m.remolino;
  }
  if (m.tipo == 1u) { q.z *= 0.45; }
  let a = nubes_de(q, m.detalle, m.semilla);
  if (m.tipo == 3u) { return 0.65 + 0.35 * a; }
  if (m.tipo == 2u) { return escalar(-0.24, 0.25, a); }
  if (m.tipo == 1u) { return escalar(-0.2, 0.65, a); }
  if (m.tipo == 4u) { return escalar(0.38, 0.0, abs(a)); }
  return escalar(-0.55, 0.55, a);
}
// Lo que ya corrió el dibujo llega restado desde el procesador, con todas sus cifras.
fn campo_de_humo(m: Medio, p: vec3f, factor: f32) -> f32 {
  let local = en_ejes(m, p - m.o);
  let tope = factor * cubierta(m, local / m.mitad);
  if (tope == 0.0 || m.detalle == 0u) { return tope; }
  let q = local / m.escala - m.corre;
  // Dos tramos se funden antes de agotar la rejilla.
  let veces = select(1u, 2u, m.funde > 0.0); var a = 0.0;
  for (var vuelta = 0u; vuelta < veces; vuelta++) {
    let x = dibujo(m, q + m.salto * f32(vuelta));
    if (vuelta == 0u) { a = x; } else { a += (x - a) * m.funde; }
  }
  return tope * clamp(a, 0.0, 1.0);
}

// Corte, suavidad y exponente. Sin aspecto se conserva el orden de los productos.
fn espesura(m: Medio, p: vec3f) -> f32 {
  if (m.curva.z == 0.0) { return campo_de_humo(m, p, m.tope); }
  let x = campo_de_humo(m, p, 1.0);
  if (x <= m.curva.x) { return 0.0; }
  if (m.curva.y == 0.0) { return m.tope; }
  return m.tope * suave01(min(1.0, (x - m.curva.x) / m.curva.y));
}

struct TintaHumo { tono: vec3f, luz: vec3f }
fn en_choque(m: Medio, p: vec3f) -> TintaHumo {
  if (m.curva.z == 0.0) { return TintaHumo(m.tono, m.luz); }
  let x = campo_de_humo(m, p, 1.0);
  let tono = mix(m.tono, m.denso, pow(x, m.curva.z));
  if (x < m.ventana.x || x > m.ventana.y) { return TintaHumo(tono, vec3f(0.0)); }
  let u = (x - m.ventana.x) / (m.ventana.y - m.ventana.x);
  return TintaHumo(tono, mix(m.luz, m.luz_densa, u));
}

// Parte del rayo dentro de la forma, antes de `hasta`. `d` mide 1.
fn recorte(m: Medio, o: vec3f, d: vec3f, hasta: f32) -> Recorte {
  let nada = Recorte(0.0, 0.0);
  let p = en_ejes(m, o - m.o) / m.mitad; let v = en_ejes(m, d) / m.mitad;
  var entra = 0.0; var sale = hasta;
  for (var i = 0u; i < 3u; i++) {
    if (v[i] == 0.0) {
      if (abs(p[i]) > 1.0) { return nada; }
    } else {
      let t = (-1.0 - p[i]) / v[i]; let u = (1.0 - p[i]) / v[i];
      entra = max(entra, min(t, u)); sale = min(sale, max(t, u));
    }
  }
  if (sale <= entra) { return nada; }
  if (m.forma == 0u) { return Recorte(entra, sale); }
  // En la caja, buscar dónde a*t*t + 2*b*t + c es negativa, de 0 a 1.
  let largo = sale - entra; let q = p + v * entra; let h = v * largo;
  var a = dot(h, h); var b = dot(q, h); var c = dot(q, q) - 1.0;
  if (m.forma == 2u) {
    let r = (1.0 - q.z) * 0.5;
    a = h.x * h.x + h.y * h.y - 0.25 * h.z * h.z;
    b = q.x * h.x + q.y * h.y + 0.5 * r * h.z;
    c = q.x * q.x + q.y * q.y - r * r;
  }
  let fin = a + 2.0 * b + c;
  if (c <= 0.0 && fin <= 0.0) { return Recorte(entra, sale); }
  let resto = b * b - a * c;
  if (resto <= 0.0) { return nada; }
  let raiz = sqrt(resto);
  var k = -raiz - b;
  if (b < 0.0) { k = raiz - b; }
  var izq = 0.0; var der = 1.0;
  if (a == 0.0) {
    if (b > 0.0) { der = c / k; } else { izq = c / k; }
  } else {
    let menor = min(k / a, c / k); let mayor = max(k / a, c / k);
    if (a > 0.0) { izq = menor; der = mayor; }
    else if (c <= 0.0) { der = menor; }
    else if (fin <= 0.0) { izq = mayor; }
    else { return nada; }
  }
  izq = max(0.0, izq); der = min(1.0, der);
  if (izq >= der) { return nada; }
  return Recorte(entra + largo * izq, entra + largo * der);
}

// Dos números de 0 a 1 por cada paso.
fn sigue_azar(h: vec2u) -> vec2u { return revolver(h ^ vec2u(0x7f4a7c15u, 0x9e3779b9u)); }
fn dos(h: vec2u) -> vec2f { return vec2f(h >> vec2u(8u)) * 5.9604644775390625e-8; }
fn vuelo_libre(u: f32) -> f32 { return -log(max(u, 2.98023223876953125e-8)); }
// Distancia donde la suma de la espesura alcanza la meta; `fin` si no llega.
fn alcanza(m: Medio, o: vec3f, d: vec3f, inicio: f32, fin: f32, meta: f32) -> f32 {
  let largo = fin - inicio;
  var n = 64.0;
  if (m.detalle > 0u) { n = clamp(ceil(largo * f32(1u << min(m.detalle, 5u)) * 2.0 / m.escala), 64.0, 1024.0); }
  let paso = largo / n; let cuantos = u32(n);
  var suma = 0.0;
  for (var vuelta = 0u; vuelta < cuantos; vuelta++) {
    let t = inicio + paso * f32(vuelta);
    let valor = espesura(m, o + d * (t + paso * 0.5));
    if (valor > 0.0 && suma + valor * paso >= meta) { return t + (meta - suma) / valor; }
    suma += valor * paso;
  }
  return fin;
}
// Henyey-Greenstein por π, porque las lámparas van por π.
fn fase(g: f32, coseno: f32) -> f32 {
  let a = 1.0 + g * g - 2.0 * g * clamp(coseno, -1.0, 1.0);
  return (1.0 - g * g) / (4.0 * a * sqrt(a));
}
);
