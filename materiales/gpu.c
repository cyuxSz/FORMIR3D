// Prueba de los materiales en la tarjeta: abre igual que `tarjeta/gpu/tarjeta.c` y corre un programa aparte.
#include "tarjeta.c"
#ifdef _WIN32
#include "programas-materia.inc"
#endif
#ifndef TEXTO
#define TEXTO(...) #__VA_ARGS__
#endif

static const char *const PRUEBA = TEXTO(
struct Punto { q: vec3f, cual: u32, mira: vec3f, sube: f32, color: vec3f, canto: f32, metal: f32, aspereza: f32, n0: u32, n1: u32 }
struct Sale { color: vec3f, metal: f32, aspereza: f32, alto: f32, solo: f32, n: f32 }
@group(0) @binding(0) var<storage, read> hechas: array<Hecha>;
@group(0) @binding(1) var<storage, read> puntos: array<Punto>;
@group(0) @binding(2) var<storage, read_write> salen: array<Sale>;
@group(0) @binding(3) var mapa: texture_2d<f32>;
@group(0) @binding(4) var lee: sampler;
@group(0) @binding(5) var<storage, read> entran: array<vec4u>;
@group(0) @binding(6) var<storage, read_write> numeros_salen: array<vec4u>;
const VECES: u32 = 16u;
fn mueve(i: u32) -> vec3f { return vec3f(0.37, 0.21, 0.13) * f32(i); }
fn base(p: Punto) -> Toca { return Toca(p.color, p.metal, p.aspereza, 0.0); }
@compute @workgroup_size(64) fn comparar(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; let m = hechas[p.cual];
  let usa_rapida = (m.n1 & 5u) != 0u;
  var t_out = base(p); var solo_out = 0.0;
  if (deriva(m)) {
    t_out = en_grad(m, base(p), p.q, p.mira, p.sube, p.canto, false).t;
  } else if ((m.n1 & 1u) != 0u) {
    t_out = en3_atajos(m, base(p), p.q, p.q + m.u * 0.05, p.q + m.v * 0.05, p.mira, p.sube, p.canto, false).t;
  } else if (usa_rapida) { t_out = en_atajos(m, base(p), p.q, p.mira, p.sube, p.canto, false); }
  else { t_out = en(m, base(p), p.q, p.mira, p.sube, p.canto, false); }
  if (usa_rapida) { solo_out = en_atajos(m, base(p), p.q, p.mira, p.sube, p.canto, true).alto; }
  else { solo_out = en(m, base(p), p.q, p.mira, p.sube, p.canto, true).alto; }
  salen[id.x] = Sale(t_out.color, t_out.metal, t_out.aspereza, t_out.alto, solo_out, dado32(p.q.x, p.q.y, p.q.z, m.semilla));
}
@compute @workgroup_size(64) fn completo(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; let m = hechas[p.cual]; var suma = vec3f(0.0); var alto = 0.0;
  let atajos = (m.n1 & 1u) != 0u; let deriv = deriva(m); let azar32 = (m.n1 & 4u) != 0u;
  for (var i = 0u; i < VECES; i++) {
    let q = p.q + mueve(i);
    if (deriv) {
      let gg = en_grad(m, base(p), q, p.mira, p.sube, p.canto, false);
      suma += gg.t.color * gg.t.aspereza;
      alto += (dot(gg.grad, m.u) - dot(gg.grad, m.v)) * 0.05 + gg.t.alto;
    } else if (atajos) {
      let g3 = en3_atajos(m, base(p), q, q + m.u * 0.05, q + m.v * 0.05, p.mira, p.sube, p.canto, false);
      suma += g3.t.color * g3.t.aspereza;
      alto += g3.hu - g3.hv + g3.t.alto;
    } else if (azar32) {
      let t = en_atajos(m, base(p), q, p.mira, p.sube, p.canto, false);
      suma += t.color * t.aspereza;
      alto += en_atajos(m, base(p), q + m.u * 0.05, p.mira, p.sube, p.canto, true).alto - en_atajos(m, base(p), q + m.v * 0.05, p.mira, p.sube, p.canto, true).alto + t.alto;
    } else {
      let t = en(m, base(p), q, p.mira, p.sube, p.canto, false);
      suma += t.color * t.aspereza;
      alto += en(m, base(p), q + m.u * 0.05, p.mira, p.sube, p.canto, true).alto - en(m, base(p), q + m.v * 0.05, p.mira, p.sube, p.canto, true).alto + t.alto;
    }
  }
  salen[id.x] = Sale(suma, alto, 0.0, 0.0, 0.0, 0.0);
}
@compute @workgroup_size(64) fn sencillo(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; let m = hechas[p.cual]; var suma = vec3f(0.0);
  let usa_rapida = (m.n1 & 5u) != 0u;
  for (var i = 0u; i < VECES; i++) {
    var t = base(p);
    if (usa_rapida) { t = en_atajos(m, base(p), p.q + mueve(i), p.mira, p.sube, p.canto, false); }
    else { t = en(m, base(p), p.q + mueve(i), p.mira, p.sube, p.canto, false); }
    suma += t.color * t.aspereza;
  }
  salen[id.x] = Sale(suma, 0.0, 0.0, 0.0, 0.0, 0.0);
}
@compute @workgroup_size(64) fn de_mapa(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&puntos)) { return; }
  let p = puntos[id.x]; var suma = vec4f(0.0);
  for (var i = 0u; i < VECES; i++) {
    let q = (p.q + mueve(i)) * 0.0025 + 0.5;
    suma += textureSampleLevel(mapa, lee, q.xy, 0.0) * textureSampleLevel(mapa, lee, q.xy + 0.25, 0.0);
  }
  salen[id.x] = Sale(suma.xyz, suma.w, 0.0, 0.0, 0.0, 0.0);
}
@compute @workgroup_size(64) fn numeros(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= arrayLength(&entran)) { return; }
  let e = entran[id.x];
  numeros_salen[id.x] = vec4u(revolver(e.xy), par_entero(e.xy, e.z, e.w));
}
);

#define LADO 4096u
static Paso pasos_m[5];
static uint64_t preparar_us, correr_us;

uint64_t ft_materia_nombre(uint8_t *out, size_t cabe) { size_t n = strlen(g_nombre()); if (n > cabe) n = cabe; memcpy(out, g_nombre(), n); return n; }
uint64_t ft_materia_medida(uint32_t cual) { return cual ? correr_us : preparar_us; }
void ft_materia_cerrar(void) { for (int i = 0; i < 5; i++) g_soltar_paso(&pasos_m[i]); g_cerrar(); }
uint32_t ft_materia_abrir(void) {
    uint64_t t0 = ahora();
    if (!g_abrir() || !g_paso(&pasos_m[0], "comparar", CODIGO(comparar, COMPLETO, MATERIA, MATERIA_RAPIDA, PRUEBA)) || !g_paso(&pasos_m[1], "completo", CODIGO(completo, COMPLETO, MATERIA, MATERIA_RAPIDA, PRUEBA))
        || !g_paso(&pasos_m[2], "sencillo", CODIGO(sencillo, COMPLETO, MATERIA, MATERIA_RAPIDA, PRUEBA)) || !g_paso(&pasos_m[3], "de_mapa", CODIGO(de_mapa, COMPLETO, MATERIA, MATERIA_RAPIDA, PRUEBA)) || !g_paso(&pasos_m[4], "numeros", CODIGO(numeros, COMPLETO, MATERIA, MATERIA_RAPIDA, PRUEBA))) return 0;
    preparar_us = ahora() - t0;
    pasos_m[3].mapa = true;
    // Con números al azar: una imagen vacía se comprime y saldría más rápida de lo que es.
    uint32_t *pix = malloc((size_t)LADO * LADO * 4), x = 2463534242u;
    if (!pix) return 0;
    for (size_t i = 0; i < (size_t)LADO * LADO; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; pix[i] = x; }
    bool bien = g_mapa(pix, LADO);
    free(pix);
    return bien;
}

// Modo 0 compara, 1 a 3 miden, 4 números. `out` recibe el resultado.
uint32_t ft_materia(const void *hechas, size_t nh, const void *puntos, size_t np, void *out, size_t no, uint32_t modo) {
    uint64_t entra = modo == 4 ? 16 : 64, sale = modo == 4 ? 16 : 32;
    if (modo > 4 || np == 0 || no < np || np > 64u * 65535u) { snprintf(motivo, sizeof motivo, "tamaño fuera de rango"); return 0; }
    Caja h = {0}, p = {0}, s = {0};
    bool bien = g_caja(&h, nh * 80) && g_caja(&p, np * entra) && g_caja(&s, np * sale) && g_poner(&h, 0, hechas, nh * 80) && g_poner(&p, 0, puntos, np * entra);
    if (bien) {
        Caja *cajas[8] = {modo < 3 ? &h : NULL, modo < 4 ? &p : NULL, modo < 4 ? &s : NULL, NULL, NULL, modo == 4 ? &p : NULL, modo == 4 ? &s : NULL, NULL};
        uint64_t t0 = ahora();
        bien = g_correr(&pasos_m[modo], cajas, NULL, (uint32_t)np, (uint32_t)((np + 63) / 64), 1);
        correr_us = ahora() - t0;
        bien = bien && g_leer(&s, out, np * sale);
    }
    g_soltar(&h); g_soltar(&p); g_soltar(&s);
    return bien;
}
