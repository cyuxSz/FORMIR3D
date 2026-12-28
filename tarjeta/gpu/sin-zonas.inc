uint32_t ft_luz_adaptar(uint32_t a, uint32_t b, const float *p, size_t n) {
    (void)a; (void)b; (void)p; (void)n;
#ifdef _WIN32
    snprintf(motivo, sizeof motivo, "faltan los programas de zonas de generar.sh");
#endif
    return 0;
}
uint32_t ft_luz_elegir(uint32_t v, float r, float g, float c, float b) {
    (void)v; (void)r; (void)g; (void)c; (void)b; return 0;
}
uint32_t ft_luz_mapa(float *p, size_t n) { (void)p; (void)n; return 0; }
