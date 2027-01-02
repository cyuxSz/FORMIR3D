// Dos planos de líquido en mm. La cámara ortográfica mira el centro de una celda.
// Desde la raíz, compilar con clang -std=c17 -O2 -I<cabeceras> y d3d12.lib dxgi.lib dxguid.lib.
#include "../gpu/tarjeta.c"
#include <math.h>
#define EXIGE(x) do { if (!(x)) { fprintf(stderr, "%s: %s\n", #x, motivo); ft_luz_cerrar(); return 1; } } while (0)

int main(int argc, char **argv) {
    setbuf(stdout, NULL);
    bool movimiento = argc == 2 && !strcmp(argv[1],"movimiento");
    unsigned n = argc == 2 && !movimiento && strcmp(argv[1],"preparar") ? (unsigned)atoi(argv[1]) : 4;
    if (n != 4 && n != 100000 && n != 1000000) return 2;
    TrianguloPlano *t = calloc(n, sizeof *t);
    float (*normales)[12] = calloc(n, sizeof *normales);
    EXIGE(t && normales);
    float marco[20] = {0}, m[28] = {0};
    uint32_t clase = 21;
    memcpy(m+3, &clase, 4);
    m[7] = 1; m[15] = 100;
    m[20] = 0.5f; m[21] = 0.8f; m[22] = 1;
    struct {
        float camara[16];
        uint32_t ancho, alto, van, cuantas, resto[7], opciones;
        float punto, tope, densidad, estrellas, fondo[16];
    } a = {.camara={0.25f,0.25f,1,0, 0,0,-1}, .ancho=16, .alto=16, .cuantas=1,
           .opciones=1u<<18, .tope=100, .fondo={1,1,1,0,1,1,1,0,1,1,1}};
    _Static_assert(sizeof a == AJUSTES, "ajustes");
    float salida[16*16*13];
    ft_luz_salida((const uint8_t *)"salida",6);
    if (movimiento) {
        // A un cuarto de cada arista, 0.5*0 + 0.25*1024 + 0.25*4096 mm/s.
        EXIGE(ft_video_iniciar(16,16,1,1,2));
        t[0]=(TrianguloPlano){.u={1,0,0},.v={0,1,0}};
        uint32_t velocidades[3]={512,640,768};
        for (int j=0;j<3;j++) {
            normales[0][4*j+2]=1;
            uint32_t v=velocidades[j]|(512u<<10)|(512u<<20);
            memcpy(&normales[0][4*j+3],&v,4);
        }
        EXIGE(ft_luz_pintadas(m,1) && ft_luz_marcos(marco,1));
        EXIGE(ft_luz_ramas(NULL,0) && ft_luz_triangulos(t,1) && ft_luz_normales(normales,1));
        EXIGE(ft_luz_lamparas(NULL,0) && ft_luz_claros(NULL,0));
        EXIGE(ft_video_trazar(&a,1));
        float datos[25];
        EXIGE(!!EN_VULKAN == !!activo("FORMIR_VULKAN"));
        EXIGE(copiar_guias_video() && g_leer(&V.trabajo,datos,sizeof datos));
        printf("pieza=%g marca=%g velocidad=%g,%g,%g mm/s\n",datos[19],datos[20],datos[21],datos[22],datos[23]);
        EXIGE(datos[19]==1 && datos[20]==16777215 && datos[21]==1280 && datos[22]==0 && datos[23]==0);
        ft_luz_cerrar(); free(t); free(normales); return 0;
    }
    EXIGE(ft_luz_abrir(1));
    EXIGE(!!EN_VULKAN == !!activo("FORMIR_VULKAN"));
    printf("API=%s\n", EN_VULKAN ? "Vulkan" : "D3D12");
    IDXGIFactory6 *fabrica=NULL;
    IDXGIAdapter3 *adaptador=NULL;
    EXIGE(SUCCEEDED(CreateDXGIFactory2(0,&IID_IDXGIFactory6,(void**)&fabrica)));
    EXIGE(SUCCEEDED(IDXGIFactory6_EnumAdapterByGpuPreference(fabrica,0,
        DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,&IID_IDXGIAdapter3,(void**)&adaptador)));
    IDXGIFactory6_Release(fabrica);
    DXGI_ADAPTER_DESC1 desc;
    EXIGE(SUCCEEDED(IDXGIAdapter3_GetDesc1(adaptador,&desc)));
    printf("DXGI=%ls\n",desc.Description);
    if (argc==2 && !strcmp(argv[1], "preparar")) {
        EXIGE(paso_luz(&R.agua, "exponer_tarjeta", CODIGO(agua_unidad)));
        IDXGIAdapter3_Release(adaptador);
        ft_luz_cerrar(); free(t); free(normales); return 0;
    }
    for (unsigned cuadro=0; cuadro<2; cuadro++) {
        for (unsigned i=0; i<n; i++) {
            unsigned celda=i/4, lado=(i>>1)&1, mitad=i&1;
            float x=(float)(celda%500), y=(float)(celda/500), signo=mitad?-1:1;
            t[i]=(TrianguloPlano){.p={x+mitad,y+mitad,lado?(-100.0f*(1+cuadro)):0}, .id=i,
                .u={signo,0,0}, .v={0,signo,0}};
            for (int j=2; j<12; j+=4) normales[i][j]=lado?-1:1;
        }
        uint64_t inicio=ahora();
        EXIGE(ft_luz_empezar(16,16));
        EXIGE(ft_luz_pintadas(m,1) && ft_luz_marcos(marco,1));
        EXIGE(ft_luz_ramas(NULL,0) && ft_luz_triangulos(t,n) && ft_luz_normales(normales,n));
        EXIGE(ft_luz_lamparas(NULL,0) && ft_luz_claros(NULL,0));
        EXIGE(ft_luz_trazar(&a,1) && ft_luz_bajar(salida,16*16*13));
        uint64_t us=ahora()-inicio;
        printf("armar_us=%llu\n",(unsigned long long)ft_luz_medida(10));
        DXGI_QUERY_VIDEO_MEMORY_INFO memoria={0};
        EXIGE(SUCCEEDED(IDXGIAdapter3_QueryVideoMemoryInfo(adaptador,0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&memoria)));
        printf("local=%llu presupuesto=%llu\n",(unsigned long long)memoria.CurrentUsage,
            (unsigned long long)memoria.Budget);
        EXIGE(memoria.CurrentUsage && memoria.CurrentUsage+500000000 <= memoria.Budget);
        printf("triangulos=%u cuadro=%u us=%llu bytes=%llu rgb=%g,%g,%g\n",n,cuadro,
            (unsigned long long)us,(unsigned long long)ft_luz_medida(4),salida[0],salida[1],salida[2]);
        EXIGE(ft_luz_medida(9) && !ft_luz_medida(90));
        for (unsigned i=0; i<16*16; i++) {
            EXIGE(fabs(salida[i*13]-(cuadro?0.25:0.5))<0.0001);
            EXIGE(fabs(salida[i*13+1]-(cuadro?0.64:0.8))<0.0001);
            EXIGE(fabs(salida[i*13+2]-1)<0.0001);
        }
    }
    if (n == 4) {
        // Aire, pared de 5 mm, agua solapada 0.03 mm y aire.
        // Incidencia normal con cielo negro arriba y blanco abajo.
        TrianguloPlano caras[6]={0};
        float ns[6][12]={0}, pinturas[2][28]={0};
        const float z[6]={0,-5,-4.97f,-4.97f,-105,-105};
        for (int i=0; i<6; ++i) {
            int atras=i&1;
            caras[i]=(TrianguloPlano){.p={0,0,z[i]}, .id=i, .x=i<2,
                .u={1-atras,atras,0}, .v={atras,1-atras,0}};
            for(int j=2;j<12;j+=4) ns[i][j]=i==1||i>=4?-1:1;
        }
        for(int i=0;i<2;++i) {
            clase=21-i;
            memcpy(pinturas[i]+3,&clase,4);
            pinturas[i][7]=i?1:1.333f;
            pinturas[i][15]=i?1:100;
            for(int j=20;j<23;++j)pinturas[i][j]=1;
        }
        a.cuantas=128;
        for(int i=4;i<7;++i)a.fondo[i]=0;
        EXIGE(ft_luz_empezar(16,16) && ft_luz_pintadas(pinturas,2));
        EXIGE(ft_luz_ramas(NULL,0) && ft_luz_triangulos(caras,6) && ft_luz_normales(ns,6));
        EXIGE(ft_luz_trazar(&a,1) && ft_luz_bajar(salida,16*16*13));
        double media=0;
        for(int i=0;i<256;i++)media+=salida[i*13]/(256*a.cuantas);
        // Transmisión de tres interfaces incoherentes, sumando las reflexiones múltiples.
        double esperada=1/(1+0.25/6+0.167*0.167/(6*1.333)+0.333*0.333/(4*1.333));
        printf("contacto=%g esperado=%g\n",media,esperada);
        EXIGE(fabs(media-esperada)<0.012);
        // Prisma de índice 1.5. La cara a 45° supera el ángulo crítico (41.81°).
        // Sólo es blanco el horizonte hacia el que debe salir el rayo reflejado.
        caras[0].x=0;
        caras[1]=(TrianguloPlano){.p={0,0,-1},.id=1,.u={1,0,1},.v={0,1,0}};
        for(int j=0;j<12;j+=4) {
            ns[1][j]=0.70710678f;
            ns[1][j+2]=-0.70710678f;
        }
        pinturas[0][7]=1.5f;
        for(int i=8;i<11;i++)a.fondo[i]=0;
        EXIGE(ft_luz_empezar(16,16) && ft_luz_pintadas(pinturas,1));
        EXIGE(ft_luz_ramas(NULL,0) && ft_luz_triangulos(caras,2) && ft_luz_normales(ns,2));
        EXIGE(ft_luz_trazar(&a,1) && ft_luz_bajar(salida,16*16*13));
        media=0;
        for(int i=0;i<256;i++)media+=salida[i*13]/(256*a.cuantas);
        printf("prisma=%g esperado=0.96\n",media);
        EXIGE(fabs(media-0.96)<0.008);
    }
    IDXGIAdapter3_Release(adaptador);
    ft_luz_cerrar();
    free(t); free(normales);
    return 0;
}
