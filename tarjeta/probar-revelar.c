// Prueba del puente real. En Windows regenerar antes con generar.sh luz.
#include "gpu/tarjeta.c"

static int sin_revelado(const char *causa) {
    const char *exigir = getenv("FORMIR_EXIGIR_GPU");
    int obligatorio = exigir && !strcmp(exigir, "1");
    fprintf(stderr, "%s la prueba de revelado en tarjeta: %s\n", obligatorio ? "Falló" : "Se omite", causa);
    return obligatorio;
}

#if HAY_TARJETA || defined(HAY_REVELAR_DX)
#define EXIGE(x) do { if (!(x)) { fprintf(stderr, "%d: %s (%s)\n", __LINE__, #x, motivo); return 1; } } while (0)
int main(void) {
    EXIGE(ft_observar_corte(1) && !ft_hay_corte());
#ifdef _WIN32
    EXIGE(recibir_corte(CTRL_C_EVENT));
#else
    raise(SIGINT);
#endif
    EXIGE(ft_hay_corte() && ft_observar_corte(0));
    EXIGE(ft_observar_corte(1) && !ft_hay_corte() && ft_observar_corte(0));
    ReveladoPedido p = {.ancho=6, .alto=4, .muestras=2, .resplandor=1,
        .calor={1,1,1}, .oscuro={1,1,1}, .claro={1,1,1}, .saturacion=1, .contraste=1, .pivote=0.82f};
    float suma[24*13] = {0}, rgb[24*3], halo[6*3];
    uint8_t pixels[sizeof suma+4];
    memset(pixels, 73, sizeof pixels);
    if (!ft_luz_abrir(0)) return sin_revelado(motivo);
    EXIGE(ft_luz_empezar(6,4));
    for (int i=0; i<24; i++) suma[13*i] = 2.0f*i;
    EXIGE(g_poner(&L.suma, 0, suma, sizeof suma));
    EXIGE(!g_leer(&L.suma, pixels, sizeof suma + 4));
    EXIGE(!ft_revelar_foto(&p, 1, pixels, 95));
    EXIGE(!ft_revelar_bajar_rgb(4,6,2,rgb,72));
    EXIGE(!ft_revelar_bajar_rgb(6,4,2,rgb,71));
    p.ancho=4; p.alto=6;
    EXIGE(!ft_revelar_foto(&p, 1, pixels, 96));
    p.ancho=6; p.alto=4;
    EXIGE(ft_revelar_foto(&p, 1, pixels, 96));
    EXIGE(pixels[95]==255 && pixels[96]==73 && L.bajada_bytes==96);
    EXIGE(ft_revelar_halo(halo,18) && L.bajada_bytes==168);
    EXIGE(ft_revelar_bajar_rgb(6,4,2,rgb,72));
    for (int i=0; i<24; i++) EXIGE(rgb[3*i]==i && rgb[3*i+1]==0 && rgb[3*i+2]==0);
    EXIGE(!ft_revelar_halo(halo,18));
    EXIGE(ft_revelar_rgb(&p,1,rgb,72,pixels,96));
    // 0.2126*3576 + 0.7152*8937 = 7152. Con saturación 2 la resta
    // del rojo se anula, aunque la saturación f64 original sea 1.99999999.
    p.resplandor=0; p.saturacion=2; p.contraste=0.2f;
    rgb[0]=3576; rgb[1]=8937; rgb[2]=0;
    EXIGE(!ft_revelar_rgb(&p,1,rgb,72,pixels,96));
    EXIGE(strstr(motivo,"precisión") && !ft_revelar_halo(halo,18));
    EXIGE(ft_luz_empezar(1,1));
    EXIGE(!ft_revelar_halo(halo,18) && bytes_revelado()==0);
    EXIGE(ft_luz_medida(4)==52 + L.azul_bytes);
    float campos[13];
    EXIGE(ft_luz_bajar(campos,13));
    ft_luz_solo_final(1);
#ifdef _WIN32
    EXIGE(G.baja_bytes <= alinear_copia(4));
#else
    EXIGE(g_baja_bytes <= 4);
#endif
    ft_luz_cerrar();
    EXIGE(!Rev.listo && bytes_revelado()==0);
    return 0;
}
#else
int main(void) { return sin_revelado("falta el soporte de revelado"); }
#endif
