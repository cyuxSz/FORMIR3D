// Aquí todavía no hay tarjeta: todo contesta que no y se usa el procesador.
static const char NO[] = "en este sistema todavía no se usa la tarjeta gráfica";
uint64_t ft_motivo(uint8_t *out, size_t cabe) { size_t n = strlen(NO); if (n > cabe) n = cabe; memcpy(out, NO, n); return n; }
uint64_t ft_nombre(uint64_t h, uint8_t *out, size_t cabe) { (void)h; (void)out; (void)cabe; return 0; }
void ft_cerrar(uint64_t h) { (void)h; }
uint64_t ft_abrir(void) { return 0; }
uint32_t ft_escena(uint64_t h, const void *r, size_t n, const void *t, size_t m) { (void)h; (void)r; (void)n; (void)t; (void)m; return 0; }
uint32_t ft_trazar(uint64_t h, const void *r, size_t n, void *out, size_t cabe, uint32_t t, uint32_t v) { (void)h; (void)r; (void)n; (void)out; (void)cabe; (void)t; (void)v; return 0; }
uint64_t ft_medida(uint64_t h, uint32_t c) { (void)h; (void)c; return 0; }
void ft_luz_cerrar(void) {}
uint32_t ft_luz_abrir(uint32_t medir) {
    (void)medir;
#ifdef __linux__
    const char *vulkan = getenv("FORMIR_VULKAN");
    if (vulkan && !strcmp(vulkan, "1"))
        fprintf(stderr, "Vulkan: se compiló sin las cabeceras de wgpu necesarias para la luz en Linux.\n");
#endif
    return 0;
}
uint32_t ft_luz_empezar(uint32_t a, uint32_t b) { (void)a; (void)b; return 0; }
#define NADA_QUE_LLENAR(f) uint32_t f(const void *d, size_t n) { (void)d; (void)n; return 0; }
NADA_QUE_LLENAR(ft_luz_ligas) NADA_QUE_LLENAR(ft_luz_locales)
NADA_QUE_LLENAR(ft_luz_ramas) NADA_QUE_LLENAR(ft_luz_triangulos) NADA_QUE_LLENAR(ft_luz_normales) NADA_QUE_LLENAR(ft_luz_pintadas)
NADA_QUE_LLENAR(ft_luz_marcos) NADA_QUE_LLENAR(ft_luz_lamparas) NADA_QUE_LLENAR(ft_luz_claros) NADA_QUE_LLENAR(ft_luz_banco) NADA_QUE_LLENAR(ft_luz_trazar)
#define NADA_QUE_CAMBIAR(f) uint32_t f(uint64_t desde, const void *d, size_t n) { (void)desde; (void)d; (void)n; return 0; }
NADA_QUE_CAMBIAR(ft_luz_imagen) NADA_QUE_CAMBIAR(ft_luz_imagen_trozo) NADA_QUE_CAMBIAR(ft_luz_cambia_locales) NADA_QUE_CAMBIAR(ft_luz_cambia_ramas) NADA_QUE_CAMBIAR(ft_luz_cambia_triangulos) NADA_QUE_CAMBIAR(ft_luz_cambia_normales)
void ft_luz_solo_final(uint32_t si) { (void)si; }
uint32_t ft_luz_bajar(float *out, size_t n) { (void)out; (void)n; return 0; }
uint32_t ft_luz_bajar_desde(uint64_t desde, float *out, size_t n, uint32_t ultimo) { (void)desde; (void)out; (void)n; (void)ultimo; return 0; }
uint64_t ft_luz_medida(uint32_t c) { (void)c; return 0; }

void ft_luz_marcas(uint32_t activo) { (void)activo; }
