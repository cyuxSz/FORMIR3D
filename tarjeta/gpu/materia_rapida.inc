// La derivada del relieve en una sola evaluación (regla de la cadena en octavas giradas y quiebres acotados), en vez de tres.
// Solo la lleva el programa `exponer_rapida`, con el bit 1 (2u) de `Hecha.n1`. El bit 2 (4u) elige el dibujo igual que en `materia.inc`.
static const char *const MATERIA_RAPIDA = TEXTO(
struct TocaGrad { t: Toca, grad: vec3f }
struct EjesPlano { ea: vec3f, eb: vec3f, a: f32, b: f32 }

fn avanza_nube(q: vec3f) -> vec3f {
  return vec3f(q.x * 1.62 + q.y * 1.18 + 7.3, q.y * 1.62 - q.x * 1.18 + 3.1, q.z * 2.03 + 1.7);
}
fn salta_aporta(desgaste: f32, canto: f32) -> bool {
  return desgaste > 0.0 && !(canto > -0.7 && canto < 0.12);
}

fn suave01_d(t: f32) -> vec2f { return vec2f(t * t * (3.0 - 2.0 * t), 6.0 * t * (1.0 - t)); }
fn escalar_d(a: f32, b: f32, x: f32) -> vec2f {
  let u = (x - a) / (b - a);
  if (u <= 0.0) { return vec2f(0.0, 0.0); }
  if (u >= 1.0) { return vec2f(1.0, 0.0); }
  return vec2f(u * u * (3.0 - 2.0 * u), 6.0 * u * (1.0 - u) / (b - a));
}
fn orilla_d(x: f32, a: f32) -> vec2f {
  let t = x - floor(x / a) * a;
  let d = select(-1.0, 1.0, t < a - t);
  let ds = select(d, 0.0, t == 0.0 || t == a - t);
  return vec2f(min(t, a - t), ds);
}
fn signo0(x: f32) -> f32 {
  if (x == 0.0) { return 0.0; }
  return select(-1.0, 1.0, x > 0.0);
}
fn plano_ejes(m: Hecha, q: vec3f, n: vec3f) -> EjesPlano {
  let a = abs(dot(n, m.u)); let b = abs(dot(n, m.v)); let c = abs(dot(n, m.w));
  if (a >= b && a >= c) { return EjesPlano(m.v, m.w, dot(q, m.v), dot(q, m.w)); }
  if (b >= c) { return EjesPlano(m.u, m.w, dot(q, m.u), dot(q, m.w)); }
  return EjesPlano(m.u, m.v, dot(q, m.u), dot(q, m.v));
}
// Valor [-1, 1] en .x y gradiente 3D en .yzw, con las mismas esquinas que `ruido`.
fn ruido_grad(p: vec3f, s: u32, a32: bool) -> vec4f {
  let c = floor(clamp(p, vec3f(-ORIGEN), vec3f(ORIGEN)));
  let g = clamp(p - c, vec3f(0.0), vec3f(1.0));
  let f = g * g * (3.0 - 2.0 * g);
  let df = 6.0 * g * (1.0 - g);
  let x0 = casilla(c.x); let x1 = casilla(c.x + 1.0);
  let y0 = casilla(c.y); let y1 = casilla(c.y + 1.0);
  let z0 = casilla(c.z); let z1 = casilla(c.z + 1.0);
  var v000 = 0.0; var v100 = 0.0; var v010 = 0.0; var v110 = 0.0;
  var v001 = 0.0; var v101 = 0.0; var v011 = 0.0; var v111 = 0.0;
  if (a32) {
    let ss = pcg32(s); let hz0 = pcg32(z0 ^ ss); let hz1 = pcg32(z1 ^ ss);
    let hy00 = pcg32(y0 ^ hz0); let hy10 = pcg32(y1 ^ hz0); let hy01 = pcg32(y0 ^ hz1); let hy11 = pcg32(y1 ^ hz1);
    v000 = fraccion32(pcg32(x0 ^ hy00)); v100 = fraccion32(pcg32(x1 ^ hy00));
    v010 = fraccion32(pcg32(x0 ^ hy10)); v110 = fraccion32(pcg32(x1 ^ hy10));
    v001 = fraccion32(pcg32(x0 ^ hy01)); v101 = fraccion32(pcg32(x1 ^ hy01));
    v011 = fraccion32(pcg32(x0 ^ hy11)); v111 = fraccion32(pcg32(x1 ^ hy11));
  } else {
    let sal = sal_de(s);
    v000 = celda(x0, y0, z0, sal); v100 = celda(x1, y0, z0, sal);
    v010 = celda(x0, y1, z0, sal); v110 = celda(x1, y1, z0, sal);
    v001 = celda(x0, y0, z1, sal); v101 = celda(x1, y0, z1, sal);
    v011 = celda(x0, y1, z1, sal); v111 = celda(x1, y1, z1, sal);
  }
  // La misma interpolación que ruido. Expandir el polinomio cambia el
  // redondeo y puede llevar la siguiente capa a otra celda.
  let x00 = mix(v000, v100, f.x); let x10 = mix(v010, v110, f.x);
  let x01 = mix(v001, v101, f.x); let x11 = mix(v011, v111, f.x);
  let a = mix(x00, x10, f.y); let b = mix(x01, x11, f.y);
  let gx = 2.0 * df.x * mix(mix(v100 - v000, v110 - v010, f.y), mix(v101 - v001, v111 - v011, f.y), f.z);
  let gy = 2.0 * df.y * mix(x10 - x00, x11 - x01, f.z);
  let gz = 2.0 * df.z * (b - a);
  return vec4f(mix(a, b, f.z) * 2.0 - 1.0, gx, gy, gz);
}
// Regla de la cadena exacta en octavas giradas: J_i = [[ci, si, 0], [-si, ci, 0], [0, 0, zi]].
fn nubes_grad(p: vec3f, capas: u32, s: u32, a32: bool) -> vec4f {
  var suma = 0.0; var grad = vec3f(0.0); var peso = 0.5; var q = p;
  var ci = 1.0; var si = 0.0; var zi = 1.0;
  for (var i = 0u; i < capas; i++) {
    let rg = ruido_grad(q, s + i, a32);
    suma += rg.x * peso;
    grad += vec3f(ci * rg.y - si * rg.z, si * rg.y + ci * rg.z, zi * rg.w) * peso;
    peso *= 0.5;
    q = avanza_nube(q);
    let cn = 1.62 * ci - 1.18 * si; let sn = 1.62 * si + 1.18 * ci;
    ci = cn; si = sn; zi *= 2.03;
  }
  return vec4f(suma, grad.x, grad.y, grad.z);
}
fn rayones_grad(ab: vec2f, gira: f32, e: f32, s: u32, a32: bool) -> vec3f {
  let co = cos(gira); let se = sin(gira);
  let inv_y = 1.0 / (e * 0.03); let inv_x = 1.0 / (e * 0.55);
  let y = (ab.y * co - ab.x * se) / (e * 0.03); let franja = entera(y);
  let x = (ab.x * co + ab.y * se) / (e * 0.55) + dado_mat(franja, 1.0, 1.0, s, a32) * 7.0;
  let r = dado_mat(franja, entera(x), 2.0, s, a32);
  if (r < 0.86) { return vec3f(0.0); }
  let largo = 0.15 + 0.35 * dado_mat(franja, entera(x), 3.0, s, a32);
  let fx = x - floor(x) - 0.5; let fy = y - floor(y) - 0.5;
  let ex = escalar_d(largo * 0.6, largo, abs(fx));
  let ey = escalar_d(0.03, 0.11, abs(fy));
  let punta = 1.0 - ex.x; let banda = 1.0 - ey.x; let amp = (r - 0.86) * 7.0;
  let dval_dx = banda * (-ex.y * signo0(fx)) * amp;
  let dval_dy = (-ey.y * signo0(fy)) * punta * amp;
  return vec3f(banda * punta * (r - 0.86) * 7.0, dval_dx * (co * inv_x) + dval_dy * (-se * inv_y), dval_dx * (se * inv_x) + dval_dy * (co * inv_y));
}
@si
fn crateres_grad(p: vec3f, s: u32, a32: bool) -> vec4f {
  let celda_p = vec3f(entera(p.x), entera(p.y), entera(p.z));
  let antes = p - celda_p; let despues = celda_p + 1.0 - p;
  var suma = 0.0; var grad = vec3f(0.0);
  for (var i = 0u; i < 27u; i++) {
    let ix = i % 3u; let iy = (i / 3u) % 3u; let iz = i / 9u;
    let falta = vec3f(select(select(despues.x, 0.0, ix == 1u), antes.x, ix == 0u), select(select(despues.y, 0.0, iy == 1u), antes.y, iy == 0u), select(select(despues.z, 0.0, iz == 1u), antes.z, iz == 0u));
    let f2 = dot(falta, falta);
    if (f2 > 0.4) { continue; }
    let c = celda_p + vec3f(f32(ix), f32(iy), f32(iz)) - 1.0;
    let r = 0.15 + 0.3 * dado_mat(c.x, c.y, c.z, s + 3u, a32);
    let medio = c + vec3f(dado_mat(c.x, c.y, c.z, s, a32), dado_mat(c.x, c.y, c.z, s + 1u, a32), dado_mat(c.x, c.y, c.z, s + 2u, a32));
    let diff = p - medio; let L = length(diff); let d = L / r;
    if (d < 1.0) { suma += r * (d * d * 1.2 - 1.0); grad += diff * (2.4 / r); }
    else if (d < 1.4) { suma += r * 0.2 * (1.0 - (d - 1.0) / 0.4); grad += diff * (-0.5 / max(L, 1.0e-6)); }
  }
  return vec4f(suma, grad.x, grad.y, grad.z);
}
@fin

// Si este material se deriva. El papel no: su relieve son los escalones entre hojas, y en un escalón la derivada es 0.
fn deriva(m: Hecha) -> bool { return (m.n1 & 2u) != 0u && !((m.clase == 1u || m.clase == 10u) && (m.n1 & 8u) != 0u) && !(m.clase == 4u && (m.n1 & 32u) != 0u) && !((m.clase == 1u || m.clase == 5u) && (m.n1 & 16u) != 0u) && m.clase != 11u && m.clase != 14u && m.clase != 18u && m.clase != 19u; }
// Una sola evaluación del material con la derivada exacta de `t.alto` respecto a `q`.
fn en_grad(m: Hecha, base: Toca, q: vec3f, mira: vec3f, sube: f32, canto: f32, solo: bool) -> TocaGrad {
  var t = base; var grad = vec3f(0.0);
  let s = m.semilla; let e = m.escala; let a32 = (m.n1 & 4u) != 0u;
  let u = dot(q, m.u); let v = dot(q, m.v); let w = dot(q, m.w);
  switch (m.clase) {
    case 1u: {
      let r = dado_mat(entera(v / e), 5.0, 1.0, s, a32);
      let tu = nubes_grad(vec3f(u * 0.011 + r * 61.0, v * 0.045, w * 0.045), 3u, s + 1u, a32);
      let ang = v * 0.42 + w * 0.6 + tu.x * 17.0 + r * 40.0;
      let vd = suave01_d(0.5 + 0.5 * sin(ang));
      let dvk = vd.y * (0.5 * cos(ang));
      let fg = ruido_grad(vec3f(u * 0.09 + r * 31.0, v * 2.6, w * 2.6), s + 5u, a32);
      let pg = ruido_grad(vec3f(u * 0.14, v * 3.7 + r * 11.0, w * 3.7), s + 6u, a32);
      let pd = escalar_d(0.5, 0.85, pg.x);
      let ov = orilla_d(v, e); let jd = escalar_d(0.25, 1.1, ov.x); let junta = 1.0 - jd.x;
      var raya = 0.0; var dru = 0.0; var drv = 0.0;
      if (m.desgaste > 0.0) {
        let r1 = ruido_grad(vec3f(u * 0.03 + v * 0.05, v * 0.33 - u * 0.06, 2.0), s + 17u, a32);
        let e1 = escalar_d(0.955, 0.985, 1.0 - abs(r1.x));
        if (e1.x > 0.0) {
          let r2 = ruido_grad(vec3f(u * 0.03, v * 0.03, 9.0), s + 18u, a32);
          let e2 = escalar_d(0.1, 0.5, r2.x);
          raya = e1.x * e2.x * m.desgaste;
          let sg = -signo0(r1.x);
          let de1u = e1.y * sg * (r1.y * 0.03 - r1.z * 0.06);
          let de1v = e1.y * sg * (r1.y * 0.05 + r1.z * 0.33);
          dru = (de1u * e2.x + e1.x * e2.y * r2.y * 0.03) * m.desgaste;
          drv = (de1v * e2.x + e1.x * e2.y * r2.z * 0.03) * m.desgaste;
        }
      }
      t.alto = 0.035 * fg.x + 0.05 * vd.x - 0.07 * pd.x - 0.7 * junta - 0.12 * raya;
      let gu = 0.035 * fg.y * 0.09 + 0.05 * dvk * (tu.y * 0.011 * 17.0) - 0.07 * pd.y * pg.y * 0.14 - 0.12 * dru;
      let gv = 0.035 * fg.z * 2.6 + 0.05 * dvk * (0.42 + tu.z * 0.045 * 17.0) - 0.07 * pd.y * pg.z * 3.7 + 0.7 * jd.y * ov.y - 0.12 * drv;
      let gw = 0.035 * fg.w * 2.6 + 0.05 * dvk * (0.6 + tu.w * 0.045 * 17.0) - 0.07 * pd.y * pg.w * 3.7;
      grad = m.u * gu + m.v * gv + m.w * gw;
      if (!solo) {
        var gasto = 0.0; var mancha = 0.0;
        if (m.desgaste > 0.0) {
          gasto = escalar(0.02, 0.34, nubes_mat(vec3f(u * 0.017, v * 0.02, w * 0.02), 4u, s + 9u, a32)) * m.desgaste;
          mancha = escalar(0.12, 0.4, nubes_mat(vec3f(u * 0.023, v * 0.03, 4.0), 3u, s + 14u, a32)) * m.desgaste;
        }
        t.color *= (0.62 + 0.5 * vd.x) * (0.94 + 0.14 * fg.x) * (0.8 + 0.4 * r) * (1.0 - 0.45 * pd.x);
        t.color = mix(t.color, m.otro, 0.4 * gasto + 0.35 * raya) * ((1.0 - 0.4 * mancha) * (1.0 - 0.85 * junta));
        t.aspereza = clamp(t.aspereza + 0.16 * gasto - 0.12 * mancha + 0.1 * pd.x + 0.05 * fg.x, 0.1, 1.0);
      }
    }
    case 2u: {
      var salta = 0.0; var gsalta = vec3f(0.0);
      if (salta_aporta(m.desgaste, canto)) {
        let ns = nubes_grad(q * (30.0 / e), 3u, s + 11u, a32);
        let es = escalar_d(0.3, 0.75, canto * (1.0 + 1.6 * ns.x));
        salta = es.x * m.desgaste;
        gsalta = ns.yzw * (es.y * canto * 1.6 * (30.0 / e) * m.desgaste);
      }
      let rn = ruido_grad(q * 2.2, s + 7u, a32);
      t.alto = 0.006 * rn.x - 0.02 * salta;
      grad = rn.yzw * (0.006 * 2.2) - gsalta * 0.02;
      if (!solo) {
        let tono = nubes_mat(q * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_mat(q * (17.0 / e), 3u, s + 4u, a32);
        t.color = mix(t.color * (1.0 + 0.1 * tono), m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.15 * salta, 0.08, 1.0);
      }
    }
    case 3u: {
      let r0 = ruido_grad(vec3f(u * 0.05, v * 5.5, w * 5.5), s, a32);
      let r1 = ruido_grad(vec3f(u * 0.11, v * 13.0, w * 13.0), s + 1u, a32);
      let raya = r0.x * 0.6 + r1.x * 0.4;
      let gu = 0.6 * r0.y * 0.05 + 0.4 * r1.y * 0.11;
      let gv = 0.6 * r0.z * 5.5 + 0.4 * r1.z * 13.0;
      let gw = 0.6 * r0.w * 5.5 + 0.4 * r1.w * 13.0;
      let graya = m.u * gu + m.v * gv + m.w * gw;
      var rayon = 0.0; var gray = vec3f(0.0);
      if (m.desgaste > 0.0) {
        let pe = plano_ejes(m, q, mira); let ab = vec2f(pe.a, pe.b);
        let y0 = rayones_grad(ab, 0.31, e, s + 6u, a32);
        let y1 = rayones_grad(ab, 1.27, e, s + 7u, a32);
        let y2 = rayones_grad(ab, -0.86, e, s + 8u, a32);
        var ym = y0.x; var gam = y0.y; var gbm = y0.z;
        if (y1.x > ym) { ym = y1.x; gam = y1.y; gbm = y1.z; } else if (y1.x == ym && ym > 0.0) { gam = 0.5 * (gam + y1.y); gbm = 0.5 * (gbm + y1.z); }
        if (y2.x > ym) { ym = y2.x; gam = y2.y; gbm = y2.z; } else if (y2.x == ym && ym > 0.0) { gam = 0.5 * (gam + y2.y); gbm = 0.5 * (gbm + y2.z); }
        rayon = ym * m.desgaste;
        gray = (pe.ea * gam + pe.eb * gbm) * m.desgaste;
      }
      t.alto = 0.004 * raya - 0.012 * rayon;
      grad = graya * 0.004 - gray * 0.012;
      if (!solo) {
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.45, nubes_mat(q * (4.0 / e), 4u, s + 3u, a32)) * m.desgaste; }
        let filo = clamp(canto, 0.0, 1.0) * m.desgaste; let rincon = clamp(-canto, 0.0, 1.0) * m.desgaste;
        t.color = mix(mix(t.color * (0.985 + 0.03 * raya), m.otro, 0.08 * huella + 0.6 * rincon), vec3f(0.95), 0.22 * filo + 0.12 * rayon);
        t.aspereza = clamp(t.aspereza + 0.05 * raya + 0.16 * huella + 0.12 * rayon - 0.1 * filo, 0.06, 1.0);
      }
    }
    case 4u, 5u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b;
      let pn = vec3f(a, b, 0.0);
      let gg = nubes_grad(pn * 0.35, 4u, s, a32);
      let grano = gg.x; let ggra = gg.y * 0.35; let ggrb = gg.z * 0.35;
      var ga = 0.0; var gb = 0.0;
      if (m.clase == 5u) {
        let alto = e * 0.32; let fila = entera(b / alto);
        let rx = ruido_grad(vec3f(a * 0.05, b * 0.05, 3.0), s + 8u, a32);
        let ry = ruido_grad(vec3f(a * 0.05, b * 0.05, 7.0), s + 9u, a32);
        let x = a + select(e * 0.5, 0.0, floor(fila * 0.5) * 2.0 == fila) + rx.x * e * 0.012;
        let y = b + ry.x * e * 0.012;
        let dxa = 1.0 + rx.y * 0.05 * e * 0.012; let dxb = rx.z * 0.05 * e * 0.012;
        let dya = ry.y * 0.05 * e * 0.012; let dyb = 1.0 + ry.z * 0.05 * e * 0.012;
        let cual = entera(x / e);
        let r = dado_mat(cual, fila, 2.0, s + 2u, a32);
        let dx = orilla_d(x, e); let dy = orilla_d(y, alto); let vuelta = e * 0.06;
        var cerca = 0.0; var dcx = 0.0; var dcy = 0.0;
        if (dx.x < vuelta && dy.x < vuelta) {
          let ux = vuelta - dx.x; let uy = vuelta - dy.x; let rho = sqrt(ux * ux + uy * uy);
          cerca = vuelta - rho;
          if (rho > 0.0) { dcx = ux / rho; dcy = uy / rho; }
        } else if (dx.x < dy.x) { cerca = dx.x; dcx = 1.0; } else if (dy.x < dx.x) { cerca = dy.x; dcy = 1.0; } else { cerca = dx.x; dcx = 0.5; dcy = 0.5; }
        let dca = dcx * dx.y * dxa + dcy * dy.y * dya;
        let dcb = dcx * dx.y * dxb + dcy * dy.y * dyb;
        let rm = ruido_grad(pn * (7.0 / e), s + 10u, a32);
        let em = escalar_d(0.1, 0.55, rm.x); let km = (0.3 + m.desgaste) * e * 0.045;
        let borde = cerca - em.x * (0.3 + m.desgaste) * e * 0.045 + grano * e * 0.014;
        let dba = dca - em.y * rm.y * (7.0 / e) * km + ggra * e * 0.014;
        let dbb = dcb - em.y * rm.z * (7.0 / e) * km + ggrb * e * 0.014;
        let ej = escalar_d(e * 0.016, e * 0.034, borde); let junta = 1.0 - ej.x;
        let el = escalar_d(e * 0.03, e * 0.085, borde);
        let rp1 = ruido_grad(pn * 0.8, s + 11u, a32); let ep1 = escalar_d(0.4, 0.75, rp1.x);
        var poro = 0.0; var dpoa = 0.0; var dpob = 0.0;
        if (ep1.x > 0.0) {
          let rp2 = ruido_grad(pn * 0.12, s + 16u, a32); let ep2 = escalar_d(-0.2, 0.3, rp2.x);
          poro = ep1.x * ep2.x;
          dpoa = ep1.y * rp1.y * 0.8 * ep2.x + ep1.x * ep2.y * rp2.y * 0.12;
          dpob = ep1.y * rp1.z * 0.8 * ep2.x + ep1.x * ep2.y * rp2.z * 0.12;
        }
        let sx = dado_mat(cual, fila, 5.0, s + 2u, a32) - 0.5;
        let sy = dado_mat(cual, fila, 6.0, s + 2u, a32) - 0.5;
        let ladeo = sx * (x / e - cual - 0.5) + sy * (y / alto - floor(y / alto) - 0.5);
        let dlada = sx * (dxa / e) + sy * (dya / alto);
        let dladb = sx * (dxb / e) + sy * (dyb / alto);
        let cuerpo = 0.02 * grano + 0.045 * (r - 0.5) + 0.035 * ladeo - 0.022 * (1.0 - el.x) - 0.016 * poro;
        let dcua = 0.02 * ggra + 0.035 * dlada + 0.022 * el.y * dba - 0.016 * dpoa;
        let dcub = 0.02 * ggrb + 0.035 * dladb + 0.022 * el.y * dbb - 0.016 * dpob;
        let fj = 0.012 * grano - 0.085;
        t.alto = e * mix(cuerpo, fj, junta);
        ga = e * (dcua * (1.0 - junta) + 0.012 * ggra * junta + (fj - cuerpo) * (-ej.y * dba));
        gb = e * (dcub * (1.0 - junta) + 0.012 * ggrb * junta + (fj - cuerpo) * (-ej.y * dbb));
        if (!solo) {
          let r2 = dado_mat(cual, fila, 4.0, s + 2u, a32);
          let barro = t.color * vec3f(1.0 + 0.16 * (r2 - 0.5), 1.0, 1.0 - 0.3 * (r2 - 0.5)) * ((0.64 + 0.55 * r) * (1.0 + 0.4 * grano) * (1.0 - 0.45 * escalar(0.8, 0.9, r2)) * (1.0 - 0.35 * poro) * (1.0 + 0.15 * (1.0 - el.x)));
          var sal = 0.0;
          if (m.desgaste > 0.0) { sal = escalar(0.12, 0.5, nubes_mat(pn * (2.2 / e), 3u, s + 15u, a32)) * m.desgaste * 0.3; }
          t.color = mix(mix(barro, m.otro, sal), m.otro * (0.9 + 0.35 * grano), junta);
        }
      } else {
        let on = nubes_grad(pn * (1.6 / e), 4u, s + 5u, a32);
        var falta = 0.0; var gfa = 0.0; var gfb = 0.0;
        let kd = escalar(0.0, 0.05, m.desgaste);
        if (kd > 0.0) {
          let nf = nubes_grad(pn * (2.7 / e), 5u, s + 12u, a32);
          let ef = escalar_d(0.16, 0.2, nf.x - 0.24 * (1.0 - m.desgaste));
          falta = ef.x * kd;
          gfa = ef.y * nf.y * (2.7 / e) * kd;
          gfb = ef.y * nf.z * (2.7 / e) * kd;
        }
        if (!solo) { t.color = mix(t.color * (1.0 + 0.1 * grano + 0.16 * on.x), m.otro, falta); }
        t.alto = 0.45 * grano + 0.8 * on.x - 0.9 * falta;
        ga = 0.45 * ggra + 0.8 * on.y * (1.6 / e) - 0.9 * gfa;
        gb = 0.45 * ggrb + 0.8 * on.z * (1.6 / e) - 0.9 * gfb;
      }
      grad = pe.ea * ga + pe.eb * gb;
      if (!solo && m.desgaste > 0.0) { t.color *= 1.0 - 0.35 * escalar(0.0, 0.45, nubes_mat(vec3f(a * 5.0 / e, b * 0.7 / e, 1.0), 4u, s + 13u, a32)) * m.desgaste; }
      t.aspereza = clamp(t.aspereza + 0.08 * grano, 0.3, 1.0);
    }
    case 9u: {
      let dob = nubes_grad(q * (5.0 / e), 4u, s, a32);
      t.alto = 0.5 * dob.x;
      grad = dob.yzw * (0.5 * 5.0 / e);
      if (!solo) {
        let ab = plano_de(m, q, mira); let a = ab.x; let b = ab.y;
        let r = length(ab); let g1 = e * 0.0045;
        let diente = e * (0.3 + 0.028 * clamp(sin(atan2(b, a) * 14.0) * 3.0, -1.0, 1.0));
        var linea = max(renglon(r - diente, g1), max(renglon(r - e * 0.2, g1), renglon(r - e * 0.07, g1)));
        let raya = escalar(-0.2, 0.0, sin((a + b) * 60.0 / e));
        linea = max(linea, 0.7 * raya * max(renglon(a, g1 * 0.6), renglon(b, g1 * 0.6)) * (1.0 - escalar(e * 0.4, e * 0.41, r)));
        linea = max(linea, 0.22 * max(renglon(orilla(a, e * 0.1), g1 * 0.5), renglon(orilla(b, e * 0.1), g1 * 0.5)));
        t.color = mix(t.color * (1.0 + 0.3 * dob.x), m.otro, linea);
      }
    }
    case 10u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b; let hilo = e * 0.02;
      let k = 6.283185307 / hilo;
      let ax = a * 6.283185307 / hilo; let ay = b * 6.283185307 / hilo;
      let sa = sin(ax); let ca = cos(ax); let sb = sin(ay); let cb = cos(ay);
      let cruce = sa * sb;
      let r0 = ruido_grad(vec3f(a * 0.4 / hilo, b * 0.05 / hilo, 1.0), s, a32);
      let r1 = ruido_grad(vec3f(a * 0.05 / hilo, b * 0.4 / hilo, 2.0), s + 1u, a32);
      let grueso = r0.x + r1.x;
      t.alto = hilo * (0.16 * cruce + 0.1 * grueso);
      let ga = hilo * (0.16 * ca * k * sb + 0.1 * (r0.y * (0.4 / hilo) + r1.y * (0.05 / hilo)));
      let gb = hilo * (0.16 * sa * cb * k + 0.1 * (r0.z * (0.05 / hilo) + r1.z * (0.4 / hilo)));
      grad = pe.ea * ga + pe.eb * gb;
      if (!solo) {
        let usado = nubes_mat(q * (5.0 / e), 4u, s + 2u, a32);
        let gasto = escalar(0.15, 0.8, canto * 1.2 + usado * 0.9) * m.desgaste;
        t.color = mix(t.color * ((0.86 + 0.14 * cruce) * (1.0 + 0.1 * grueso) * (1.0 + 0.3 * usado)), m.otro, 0.7 * gasto);
        t.aspereza = clamp(t.aspereza + 0.12 * usado + 0.1 * gasto, 0.3, 1.0);
      }
    }
    case 12u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b;
      let k = 6.283185307 / (e * 0.075);
      let fase = a * 6.283185307 / (e * 0.075);
      let onda = sin(fase);
      let r0 = ruido_grad(vec3f(a * 9.0 / e, b * 60.0 / e, 1.0), s, a32);
      let r1 = ruido_grad(vec3f(a * 70.0 / e, b * 14.0 / e, 2.0), s + 1u, a32);
      let fibra = r0.x + 0.6 * r1.x;
      let golpe = nubes_grad(q * (2.6 / e), 4u, s + 2u, a32);
      t.alto = e * (0.0003 * onda + 0.0004 * fibra + 0.009 * golpe.x);
      let ga = e * (0.0003 * cos(fase) * k + 0.0004 * (r0.y * (9.0 / e) + 0.6 * r1.y * (70.0 / e)));
      let gb = e * (0.0004 * (r0.z * (60.0 / e) + 0.6 * r1.z * (14.0 / e)));
      grad = pe.ea * ga + pe.eb * gb + golpe.yzw * (0.009 * 2.6);
      if (!solo) {
        let usado = escalar(0.1, 0.8, canto * 1.3 + golpe.x * 0.8) * m.desgaste;
        var mancha = 0.0;
        if (m.desgaste > 0.0) { mancha = escalar(0.1, 0.45, nubes_mat(q * (1.3 / e), 3u, s + 3u, a32)) * m.desgaste; }
        t.color = mix(t.color * ((1.0 + 0.01 * onda) * (1.0 + 0.07 * fibra) * (1.0 + 0.16 * golpe.x) * (1.0 - 0.22 * mancha)), m.otro, 0.65 * usado);
        t.aspereza = clamp(t.aspereza + 0.06 * fibra, 0.5, 1.0);
      }
    }
    case 13u: {
      let on = nubes_grad(q * (2.2 / e), 3u, s, a32);
      let gon = on.yzw * (2.2 / e);
      let g = q * (9.0 / e) + vec3f(0.3 * on.x);
      let c = vec3f(entera(g.x), entera(g.y), entera(g.z));
      let r = 0.26 * dado_mat(c.x, c.y, c.z, s + 8u, a32) - 0.06;
      var peca = 0.0; var gpeca = vec3f(0.0);
      if (r > 0.02) {
        let en = vec3f(0.3 + 0.4 * dado_mat(c.x, c.y, c.z, s + 5u, a32), 0.3 + 0.4 * dado_mat(c.x, c.y, c.z, s + 6u, a32), 0.3 + 0.4 * dado_mat(c.x, c.y, c.z, s + 7u, a32));
        let diff = g - c - en; let L = length(diff);
        let ep = escalar_d(r * 0.6, r, L);
        peca = 1.0 - ep.x;
        if (L > 0.0 && ep.y != 0.0) {
          let dpg = diff * (-ep.y / L);
          gpeca = dpg * (9.0 / e) + gon * (0.3 * (dpg.x + dpg.y + dpg.z));
        }
      }
      t.alto = e * (0.006 * on.x - 0.0015 * peca);
      grad = (gon * 0.006 - gpeca * 0.0015) * e;
      if (!solo) {
        let barro = escalar(0.2, 0.9, canto + 0.5 * on.x) * m.desgaste;
        var huella = 0.0;
        if (m.desgaste > 0.0) { huella = escalar(0.0, 0.4, nubes_mat(q * (3.0 / e), 4u, s + 2u, a32)) * m.desgaste; }
        t.color = mix(t.color * (1.0 + 0.12 * on.x), m.otro, max(0.55 * peca * m.desgaste, 0.8 * barro));
        t.aspereza = clamp(t.aspereza + 0.12 * huella + 0.3 * barro, 0.04, 1.0);
      }
    }
    @si
    case 7u: {
      let d = q / e;
      let h0 = crateres_grad(d * 1.3, s, a32);
      let h1 = crateres_grad(d * 3.7, s + 10u, a32);
      let h2 = crateres_grad(d * 9.1, s + 20u, a32);
      let hoyo = h0.x + 0.45 * h1.x + 0.2 * h2.x;
      let ghoyo = h0.yzw * 1.3 + h1.yzw * (0.45 * 3.7) + h2.yzw * (0.2 * 9.1);
      let fino = nubes_grad(d * 6.0, 5u, s + 40u, a32);
      t.alto = e * (0.16 * hoyo + 0.03 * fino.x);
      grad = ghoyo * 0.16 + fino.yzw * (0.03 * 6.0);
      t.aspereza = 1.0;
      if (!solo) {
        let mar = escalar(-0.05, 0.2, nubes_mat(d * 0.8, 4u, s + 30u, a32));
        t.color = mix(t.color, m.otro, 0.7 * mar) * clamp(1.0 + 0.5 * fino.x + 0.5 * hoyo, 0.2, 1.6);
      }
    }
    case 8u: {
      let pe = plano_ejes(m, q, mira); let a = pe.a; let b = pe.b;
      var pa = e; var pb = e * 0.62;
      var ca = entera(a / pa); var cb = entera(b / pb);
      let corte = dado_mat(ca, cb, 3.0, s + 20u, a32);
      if (corte > 0.45) { pa *= 0.5; ca = entera(a / pa) + 5000.0; }
      if (corte > 0.72) { pb *= 0.5; cb = entera(b / pb) + 5000.0; }
      let r = dado_mat(ca, cb, 1.0, s + 21u, a32);
      let grueso = e * 0.012;
      let oa = orilla_d(a, pa); let ob = orilla_d(b, pb);
      var bm = oa.x; var dbma = oa.y; var dbmb = 0.0;
      if (ob.x < oa.x) { bm = ob.x; dbma = 0.0; dbmb = ob.y; } else if (ob.x == oa.x) { dbma = 0.5 * oa.y; dbmb = 0.5 * ob.y; }
      let ej = escalar_d(grueso * 0.4, grueso, bm); let junta = 1.0 - ej.x;
      let rx = oa.x - grueso * 4.0; let ry = ob.x - grueso * 4.0; let rl = length(vec2f(rx, ry));
      let er = escalar_d(grueso * 0.7, grueso * 1.1, rl); let remache = 1.0 - er.x;
      var drema = 0.0; var dremb = 0.0;
      if (rl > 0.0) { drema = -er.y * (rx / rl) * oa.y; dremb = -er.y * (ry / rl) * ob.y; }
      var salta = 0.0; var gsalta = vec3f(0.0);
      if (salta_aporta(m.desgaste, canto)) {
        let ns = nubes_grad(q * (30.0 / e), 3u, s + 11u, a32);
        let es = escalar_d(0.3, 0.75, canto * (1.0 + 1.6 * ns.x));
        salta = es.x * m.desgaste;
        gsalta = ns.yzw * (es.y * canto * 1.6 * (30.0 / e) * m.desgaste);
      }
      let rn = ruido_grad(q * 2.2, s + 7u, a32);
      t.alto = 0.006 * rn.x + grueso * (0.5 * remache - 1.3 * junta + 0.25 * r) - 0.02 * salta;
      let ga = grueso * (0.5 * drema + 1.3 * ej.y * dbma);
      let gb = grueso * (0.5 * dremb + 1.3 * ej.y * dbmb);
      grad = rn.yzw * (0.006 * 2.2) + pe.ea * ga + pe.eb * gb - gsalta * 0.02;
      if (!solo) {
        let tono = nubes_mat(q * (6.0 / e), 3u, s + 1u, a32);
        let huella = nubes_mat(q * (17.0 / e), 3u, s + 4u, a32);
        var mugre = 0.0;
        if (m.desgaste > 0.0) { mugre = escalar(0.0, 0.42, nubes_mat(vec3f(u * 1.3 / e, v * 9.0 / e, w * 9.0 / e), 4u, s + 23u, a32)) * m.desgaste; }
        t.color *= (1.0 + 0.1 * tono) * (0.84 + 0.24 * r);
        if (r > 0.9) { t.color = mix(t.color, m.otro, 0.75); }
        t.color *= (1.0 - 0.75 * junta) * (1.0 - 0.5 * mugre) * (1.0 - 0.25 * remache);
        t.color = mix(t.color, m.otro, salta) * (1.0 - 0.6 * clamp(-canto, 0.0, 1.0));
        t.aspereza = clamp(t.aspereza + 0.2 * huella * (0.35 + m.desgaste) + 0.22 * (r - 0.5) + 0.3 * mugre + 0.15 * salta, 0.08, 1.0);
      }
    }
    @fin
    default: { return TocaGrad(t, vec3f(0.0)); }
  }
  if (m.polvo > 0.0 && sube > 0.0 && !solo) {
    let cae = clamp(sube * sube * m.polvo * (0.55 + 0.45 * escalar(-0.25, 0.3, nubes_mat(q * 0.09, 4u, s + 200u, a32)) + 0.5 * clamp(-canto, 0.0, 1.0)), 0.0, 0.9);
    t.color = mix(t.color, vec3f(0.36, 0.33, 0.29), cae);
    t.aspereza = mix(t.aspereza, 0.95, cae);
    t.metal *= 1.0 - cae;
  }
  t.alto *= m.relieve; grad *= m.relieve;
  return TocaGrad(t, grad);
}
);
