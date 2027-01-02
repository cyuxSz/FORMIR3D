// Lo que lleva de más el programa de imágenes: leer un mapa igual que `Mapa.leer` y saber dónde cae con `Plato.lectura_en`.
// Lo incluye `camino.inc` con IMAGEN. El banco lo arma `pantalla/imagen_tarjeta.blood`: su segunda vec4u dice dónde empieza cada lista,
// x los apoyos de cada triángulo en palabras, y los apoyos, z las tintas y w los mapas en vec4u.
TEXTO(
// Cuánto mide el rayo al llegar: se abre en cada rebote, como `Cono` en `pantalla/apoyo.blood`.
var<private> cono_ancho: f32;
var<private> cono_abre: f32;
var<private> huella: f32;
fn im_dato(i: u32) -> f32 { return bitcast<f32>(palabra_banco(i)); }
// `m` es la ficha del mapa: niveles, tipo (0 color, 1 relieve, 2 gris), dónde están sus niveles y la tabla de sus colores.
fn im_punto(m: vec4u, i: u32) -> vec4f {
  let p = palabra_banco(i);
  let r = p & 255u; let g = (p >> 8u) & 255u; let b = (p >> 16u) & 255u; let largo = f32(p >> 24u) / 255.0;
  if (m.y == 0u) { return vec4f(im_dato(m.w + r), im_dato(m.w + g), im_dato(m.w + b), largo); }
  let c = vec3f(f32(r), f32(g), f32(b));
  if (m.y == 1u) { return vec4f(c / 127.5 - vec3f(1.0), largo); }
  return vec4f(c / 255.0, largo);
}
struct CeldaMapa { a: u32, b: u32, f: f32 }
// El centro del primer punto está a media celda de la unión con la copia anterior.
fn im_celda(u: f32, n: u32) -> CeldaMapa {
  let x = (u - floor(u)) * f32(n) + 0.5; let i = u32(x);
  return CeldaMapa((i + n - 1u) % n, i % n, x - f32(i));
}
fn im_nivel(m: vec4u, cual: u32, uv: vec2f) -> vec4f {
  let n = banco_luz[m.z + cual];
  let x = im_celda(uv.x, n.y); let y = im_celda(uv.y, n.z);
  let a = n.x + y.a * n.y; let b = n.x + y.b * n.y;
  return mix(mix(im_punto(m, a + x.a), im_punto(m, a + x.b), x.f), mix(im_punto(m, b + x.a), im_punto(m, b + x.b), x.f), y.f);
}
// Los tres primeros son el valor y el cuarto, lo que mide la dirección media de un relieve.
fn im_leer(m: vec4u, uv: vec2f, nivel: f32) -> vec4f {
  let i = min(u32(max(nivel, 0.0)), m.x - 1u);
  var c = im_nivel(m, i, uv);
  if (nivel <= 0.0) { c.w = 1.0; return c; }
  if (i + 1u < m.x) { c = mix(c, im_nivel(m, i + 1u, uv), nivel - f32(i)); }
  return c;
}
// Un trozo de la imagen sin repetición: de dónde se lee, cuánto está girado y cuánto pesa. Ver `retazos` en `pantalla/detalles.blood`.
struct Retazo { uv: vec2f, co: f32, se: f32, w: f32 }
fn im_retazo(p: vec2f, forma: vec4f, ca: f32, cb: f32, w: f32, sal: u32, girar: bool) -> Retazo {
  var co = 1.0; var se = 0.0;
  if (girar) { let g = 2.0 * PI * dado(ca, cb, 2.0, sal); co = cos(g); se = sin(g); }
  let x = p.x - (ca + cb * 0.5) * forma.x; let y = p.y - cb * 0.8660254037844386 * forma.x;
  let w3 = w * w * w;
  return Retazo(vec2f(co * x - se * y + dado(ca, cb, 0.0, sal), (se * x + co * y + dado(ca, cb, 1.0, sal)) / forma.y), co, se, w3 * w3);
}
fn im_trozo(m: vec4u, r: Retazo, nivel: f32) -> vec4f {
  if (r.w == 0.0) { return vec4f(0.0); }
  var x = im_leer(m, r.uv, nivel);
  if (m.y == 1u) {
    // El verde apunta hacia arriba y V hacia abajo.
    let y = -x.y;
    x = vec4f(r.co * x.x + r.se * y, r.se * x.x - r.co * y, x.z, x.w);
  }
  return x * r.w;
}
struct Lectura { hay: bool, con_color: bool, color: vec3f, normal: vec3f, largo: f32, aspereza: f32, metal: f32, x: vec3f, y: vec3f }
// Lo que dicen las imágenes de la tinta `tinta` en `p`. `suya` es la tinta de la superficie: las capas usan su apoyo, cada una a su tamaño.
fn im_lectura(f: Triangulo, p: vec3f, n: vec3f, suya: u32, tinta: u32, relieve: bool) -> Lectura {
  var l = Lectura(false, false, vec3f(1.0), vec3f(0.0), 1.0, -1.0, -1.0, vec3f(0.0), vec3f(0.0));
  let donde = banco_luz[1];
  if (donde.x == 0u) { return l; }
  let cual = palabra_banco(donde.x + f.id);
  if (cual == 0u) { return l; }
  l.hay = true;
  let ficha = donde.z + 4u * tinta;
  let canales = banco_luz[ficha]; let forma = bitcast<vec4f>(banco_luz[ficha + 2u]); let extra = banco_luz[ficha + 3u];
  var gu = bitcast<vec4f>(banco_luz[donde.y + 2u * (cual - 1u)]); var gv = bitcast<vec4f>(banco_luz[donde.y + 2u * (cual - 1u) + 1u]);
  if (tinta != suya) { let otra = bitcast<vec4f>(banco_luz[donde.z + 4u * suya + 2u]); gu = gu * (otra.z / forma.z); gv = gv * (otra.w / forma.w); }
  let marco = marcos[f.y]; let q = vuelve(marco, p - marco.o);
  let uv = vec2f(dot(gu.xyz, q) + gu.w, dot(gv.xyz, q) + gv.w);
  let mide_u = length(gu.xyz); let mide_v = length(gv.xyz);
  let roto = forma.x > 0.0;
  var r0 = Retazo(uv, 1.0, 0.0, 1.0); var r1 = Retazo(uv, 1.0, 0.0, 0.0); var r2 = r1; var suma_w = 1.0; var fuerza = 1.0;
  if (roto) {
    base_sal = extra.xy;
    let lugar = vec2f(uv.x, uv.y * forma.y);
    let b = lugar.y / forma.x * 1.1547005383792515; let a = lugar.x / forma.x - b * 0.5;
    let ia = floor(a); let ib = floor(b); let fa = a - ia; let fb = b - ib;
    let abajo = fa + fb < 1.0; let uno = select(1.0, 0.0, abajo);
    r0 = im_retazo(lugar, forma, ia + uno, ib + uno, select(fa + fb - 1.0, 1.0 - fa - fb, abajo), extra.x, extra.z != 0u);
    r1 = im_retazo(lugar, forma, ia + 1.0 - uno, ib + uno, select(1.0 - fa, fa, abajo), extra.x, extra.z != 0u);
    r2 = im_retazo(lugar, forma, ia + uno, ib + 1.0 - uno, select(1.0 - fb, fb, abajo), extra.x, extra.z != 0u);
    suma_w = r0.w + r1.w + r2.w;
    fuerza = suma_w / sqrt(r0.w * r0.w + r1.w * r1.w + r2.w * r2.w);
  }
  // Un solo lector para los cuatro canales: color, relieve, aspereza y metal.
  for (var vuelta = 0u; vuelta < 4u; vuelta++) {
    let k = canales[vuelta];
    if (k == 0u || (vuelta == 1u && !relieve)) { continue; }
    let m = banco_luz[donde.w + 2u * (k - 1u)];
    let primero = banco_luz[m.z];
    let puntos = huella * max(mide_u * f32(primero.y), mide_v * f32(primero.z));
    var nivel = 0.0;
    if (puntos > 1.0) { nivel = min(log2(puntos), f32(m.x - 1u)); }
    var x = vec4f(0.0);
    for (var i = 0u; i < 3u; i++) {
      var r = r0;
      if (i == 1u) { r = r1; }
      if (i == 2u) { r = r2; }
      if (i == 0u || roto) { x += im_trozo(m, r, nivel); }
    }
    if (roto) {
      // Promediar tres trozos quita contraste: lo que se aparta de la media se agranda justo eso.
      x = x / suma_w;
      if (m.y == 1u) { x = vec4f(x.x * fuerza, x.y * fuerza, x.z, x.w); }
      else {
        let media = bitcast<vec4f>(banco_luz[donde.w + 2u * (k - 1u) + 1u]);
        x = vec4f(clamp(media.xyz + (x.xyz - media.xyz) * fuerza, vec3f(0.0), vec3f(1.0)), x.w);
      }
    }
    if (vuelta == 0u) { l.color = x.xyz; l.con_color = true; }
    if (vuelta == 1u) { l.normal = x.xyz; l.largo = x.w; }
    if (vuelta == 2u) { l.aspereza = x.y; }
    if (vuelta == 3u) { l.metal = x.z; }
  }
  if (dot(l.normal, l.normal) > 0.0) {
    // V crece hacia abajo en el archivo. El verde del relieve apunta hacia arriba.
    let cara = cross(gu.xyz, gv.xyz);
    let arriba = cross(n, gira(marco, cross(gv.xyz, cara)));
    let largo = dot(arriba, arriba);
    if (largo > 0.0 && dot(l.normal, l.normal) >= 1.0e-8) {
      let y = arriba / sqrt(largo);
      l.x = cross(y, n); l.y = y * select(-1.0, 1.0, dot(cara, vuelve(marco, n)) < 0.0);
    } else { l.normal = vec3f(0.0); }
  }
  return l;
}
// La rotación mínima de `n` a `base`, aplicada a la dirección de la imagen. Ver `reorientar` en `pantalla/apoyo.blood`.
fn im_reorientar(n: vec3f, base: vec3f, l: Lectura) -> vec3f {
  let t = base + n; let z = dot(t, n); let r = l.normal;
  if (z < 1.0e-8) { return normalize(l.x * r.x - l.y * r.y - n * r.z); }
  let u = n * r.z - l.x * r.x - l.y * r.y;
  return normalize(t * (dot(t, u) / z) - u);
}
)
