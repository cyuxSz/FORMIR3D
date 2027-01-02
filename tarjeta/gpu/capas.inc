// Las capas de una superficie, mezcladas como `Plato.chocar_fino` en `pantalla/detalles.blood`. Lo incluye `camino.inc` con IMAGEN, detrás de `vestir`.
// Cada capa ocupa nueve vec4u: tinta, cantidad, borde, hueco | pendiente, alturas | con alturas, manchas, tamaño, fino | semilla, medio,
// lo que suben de más | 17 promedios.
TEXTO(
fn ca_lejos(i: u32, cob: f32) -> f32 {
  let x = clamp(cob, 0.0, 1.0) * 16.0; let j = min(u32(x), 15u); let p = (i + 4u) * 4u + j;
  return mix(im_dato(p), im_dato(p + 1u), x - f32(j));
}
// Cuánto cubre la capa en `q`, con sus manchas y sus reglas. `n` va en los ejes de la pieza.
fn ca_cubre(i: u32, q: vec3f, n: vec3f, canto: f32) -> f32 {
  let a = bitcast<vec4f>(banco_luz[i]); let b = bitcast<vec4f>(banco_luz[i + 1u]); let c = bitcast<vec4f>(banco_luz[i + 2u]);
  var va = a.y;
  if (c.y > 0.0) { let s = banco_luz[i + 3u]; base_sal = s.xy; va += c.y * nubes(q / c.z, 3u, s.x); }
  if (b.x > 0.0 || b.y < 180.0) {
    let g = atan2(length(n.xy), n.z) * 57.29577951308232;
    if (b.x > 0.0) { va *= escalar(b.x - 6.0, b.x + 6.0, g); }
    if (b.y < 180.0) { va *= 1.0 - escalar(b.y - 6.0, b.y + 6.0, g); }
  }
  if (c.x > 0.0) {
    let suave = (b.w - b.z) * 0.08;
    va *= escalar(b.z - suave, b.z + suave, q.z) * (1.0 - escalar(b.w - suave, b.w + suave, q.z));
  }
  if (a.w > 0.0) { va *= mix(1.0, clamp(-canto, 0.0, 1.0), a.w); }
  if (a.w < 0.0) { va *= mix(1.0, clamp(canto, 0.0, 1.0), -a.w); }
  return clamp(va, 0.0, 1.0);
}
// Cuánto tapa donde lo de abajo mide `abajo` y ella `suya`. Cuando el dibujo ya no cabe en un punto queda su promedio.
fn ca_peso(i: u32, abajo: f32, suya: f32, cob: f32, ancho: f32) -> f32 {
  if (cob >= 1.0) { return 1.0; }
  let borde = im_dato(4u * i + 2u); let fino = im_dato(4u * i + 11u); let medio = im_dato(4u * i + 14u); let sube = im_dato(4u * i + 15u);
  let w = escalar(-borde, borde, suya - abajo - sube + (2.0 * cob - 1.0) * (medio + borde));
  let lejos = escalar(0.3, 1.5, ancho / fino);
  if (lejos > 0.0) { return mix(w, ca_lejos(i, cob), lejos); }
  return w;
}
struct Pisa { p: vec3f, canto: f32, n: vec3f, n0: u32, q: vec3f, n1: u32, local: vec3f, n2: u32 }
fn pisar(f: Triangulo, o: vec3f, d: vec3f, lejos: f32) -> Pisa {
  // El mismo punto que calcula `vestir`, antes de que ningún material lo incline.
  let g = cross(f.u, f.v); let cara = normalize(g); let gg = dot(g, g);
  var ap = o - f.p + d * lejos; ap -= cara * dot(ap, cara);
  let wb = clamp(dot(cross(ap, f.v), g) / gg, 0.0, 1.0); let wc = clamp(dot(cross(f.u, ap), g) / gg, 0.0, 1.0);
  let grupo = normales[f.id >> 8u]; let junto = normales[grupo + (f.id & 255u)]; let valores = grupo + 256u + ((junto >> 30u) << 8u);
  let na = normal_de(valores + (junto & 1023u) * 3u); let nb = normal_de(valores + ((junto >> 10u) & 1023u) * 3u); let nc = normal_de(valores + ((junto >> 20u) & 1023u) * 3u);
  let n = normalize(na * (1.0 - wb - wc) + nb * wb + nc * wc);
  let canto = con_bisel(clamp((1.0 - max(dot(n, na), max(dot(n, nb), dot(n, nc)))) * 9.0, 0.0, 1.0), filo_de(grupo, f.id, junto));
  let p = f.p + ap; let marco = en_reposo(f, p);
  let q = vuelve(marco, p - marco.o); let local = vuelve(marco, n);
  return Pisa(p, canto, n, 0u, q, 0u, local, 0u);
}
// Solo la luz propia de ese punto, con lo que tapan en promedio sus capas: lo que da `chocar` sin veta, sin calcular el resto.
fn luz_en(k: u32, o: vec3f, d: vec3f, lejos: f32) -> vec3f {
  let f = triangulos[k]; let capas = banco_luz[banco_luz[1].z + 4u * f.x + 1u]; let x0 = pisar(f, o, d, lejos);
  var luz = vec3f(0.0);
  for (var vuelta = 0u; vuelta <= capas.y; vuelta++) {
    var tinta = f.x; var w = 1.0;
    if (vuelta > 0u) {
      let ficha = capas.x + 9u * (vuelta - 1u); tinta = banco_luz[ficha].x;
      w = ca_lejos(ficha, ca_cubre(ficha, x0.q, x0.local, x0.canto));
      if (w <= 0.0) { continue; }
    }
    luz = mix(luz, pintadas[tinta].luz * im_lectura(f, x0.p, x0.n, f.x, tinta, false).color, w);
  }
  base_sal = vec2u(0u);
  return luz;
}
fn chocar(k: u32, o: vec3f, d: vec3f, lejos: f32, veta: bool, relieve: bool, h: vec2u, dado: u32) -> Choque {
  let f = triangulos[k]; let tabla = banco_luz[1].z;
  let capas = banco_luz[tabla + 4u * f.x + 1u];
  let x0 = pisar(f, o, d, lejos); let q = x0.q; let local = x0.local; let canto = x0.canto;
  var c: Choque; var alto = 0.0;
  // Una sola copia de `vestir`: la vuelta cero es la superficie y las demás, sus capas de abajo hacia arriba.
  for (var vuelta = 0u; vuelta <= capas.y; vuelta++) {
    var tinta = f.x; var cob = 1.0; var w = 1.0;
    let ficha = capas.x + 9u * (max(vuelta, 1u) - 1u);
    if (vuelta > 0u) {
      tinta = banco_luz[ficha].x;
      cob = ca_cubre(ficha, q, local, canto);
      // En la luz que rebota basta lo que tapa en promedio.
      if (!veta) { w = ca_lejos(ficha, cob); }
      if (cob <= 0.0 || w <= 0.0) { continue; }
    }
    let x = vestir(k, o, d, lejos, veta, relieve, h, dado, tinta);
    var suya = 0.0;
    if (banco_luz[tabla + 4u * tinta + 3u].w != 0u) { suya = x.t.alto; }
    if (vuelta > 0u && veta) {
      w = ca_peso(ficha, alto, suya, cob, lejos * aj.punto);
      if (w <= 0.0) { continue; }
    }
    if (w >= 1.0) {
      let clase = select(x.clase, c.clase, vuelta > 0u);
      c = x; c.clase = clase; alto = suya;
      continue;
    }
    // Entre dos superficies nunca sale más luz que de la más clara: todo se promedia.
    c.t.color = mix(c.t.color, x.t.color, w); c.t.metal = mix(c.t.metal, x.t.metal, w); c.t.aspereza = mix(c.t.aspereza, x.t.aspereza, w);
    c.n = normalize(mix(c.n, x.n, w)); c.luz = mix(c.luz, x.luz, w); c.gana = mix(c.gana, x.gana, w);
    if (c.varia.x + c.varia.z == 0.0) { c.eu = x.eu; c.ev = x.ev; }
    c.varia = mix(c.varia, x.varia, w); alto = mix(alto, suya, w);
  }
  base_sal = vec2u(0u);
  return c;
}
)
