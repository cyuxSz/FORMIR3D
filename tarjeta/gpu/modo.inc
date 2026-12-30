// Todos los programas salen del mismo código. El sencillo es el de siempre; el completo sabe además lo que casi ninguna escena lleva,
// y se prepara solo si hace falta: así las demás escenas ni cambian ni tardan más.
// `elegir_modo` (tarjeta.c y a_hlsl.py) cambia de tramo en cada marca, sin anidarlas: `@si` es del completo; `@no`, del sencillo y del de dibujo;
// `@dib`, del de dibujo y del completo; `@medio`, solo del de dibujo; `@base`, solo del sencillo; y `@fin` vuelve a lo que llevan todos.
// El de dibujo es el sencillo con la madera y el ladrillo nuevos.
static const char *const DIBUJO = TEXTO(
const DIBUJO: bool = true;
);
static const char *const COMPLETO = TEXTO(
const COMPLETO: bool = true;
);
// El amplio incluye el completo. Primero se resuelve @si y luego @amplio ... @normal ... @finA.
static const char *const AMPLIO = TEXTO(
const COMPLETO: bool = true;
const AMPLIO: bool = true;
);
