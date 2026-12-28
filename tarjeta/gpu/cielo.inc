// Lo que solo la cámara ve del cielo: estrellas y nebulosa. Las mismas cuentas que `estrellas` y `Plato.fondo` en `pantalla/trazador.blood`.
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
);
