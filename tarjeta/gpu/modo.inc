// Hay tres programas con el mismo código. El sencillo es el de siempre; el completo sabe además lo que casi ninguna escena lleva,
// y se prepara solo si hace falta: así las demás escenas ni cambian ni tardan más.
// Lo que va entre `@si` y `@fin` es solo del completo, y lo que siga a `@no`, solo del sencillo. Lo aparta `elegir_modo` en tarjeta.c y `a_hlsl.py`.
static const char *const COMPLETO = TEXTO(
const COMPLETO: bool = true;
);
// El amplio incluye el completo. Primero se resuelve @si y luego @amplio ... @normal ... @finA.
static const char *const AMPLIO = TEXTO(
const COMPLETO: bool = true;
const AMPLIO: bool = true;
);
