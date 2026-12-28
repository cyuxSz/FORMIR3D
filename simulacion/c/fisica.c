// Puente mínimo entre Blood y MuJoCo. La biblioteca se abre solo al simular y se suelta al cerrar.
#ifdef _WIN32
#include <windows.h>
#define LOCAL static __declspec(thread)
typedef HMODULE Lib;
#define SYM(l, n) ((void *)GetProcAddress(l, n))
#define DROP(l) FreeLibrary(l)
#else
#include <dlfcn.h>
#define LOCAL static __thread
typedef void *Lib;
#define SYM(l, n) dlsym(l, n)
#define DROP(l) dlclose(l)
#endif
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mujoco/mujoco.h>

#define MJ_VERSION "4.2.0"

typedef struct { mjModel *m; mjData *d; int dead; } Scene;

static Lib lib;
static int scenes;
static const char *(*p_version)(void);
static mjSpec *(*p_parse)(const char *, const mjVFS *, char *, int);
static mjModel *(*p_compile)(mjSpec *, const mjVFS *);
static const char *(*p_spec_error)(mjSpec *);
static void (*p_del_spec)(mjSpec *);
static mjData *(*p_make)(const mjModel *);
static void (*p_step)(const mjModel *, mjData *);
static void (*p_forward)(const mjModel *, mjData *);
static void (*p_del_data)(mjData *);
static void (*p_del_model)(mjModel *);
static int (*p_id)(const mjModel *, int, const char *);
static void (*p_force)(const mjModel *, const mjData *, int, mjtNum *);
static void (**p_on_error)(const char *);
static void (**p_on_warning)(const char *);

// Un error grave de MuJoCo cerraría la app: se salta de vuelta aquí y la escena queda inservible.
LOCAL jmp_buf back;
LOCAL int armed;
LOCAL char last[512];

static void on_error(const char *s) {
    snprintf(last, sizeof last, "%s", s);
    if (armed) { armed = 0; longjmp(back, 1); }
    abort();
}
static void on_warning(const char *s) { (void)s; }

static int say(uint8_t *out, size_t n, const char *s) {
    size_t k = strlen(s);
    if (k > n) k = n;
    memcpy(out, s, k);
    return (int)k;
}

static void drop_lib(void) { if (lib) DROP(lib); lib = NULL; }

// 0 si abrió; si no, largo del mensaje escrito en err.
int32_t bf_open(const uint8_t *path, size_t n, uint8_t *err, size_t errn) {
    if (lib) return 0;
#ifdef _WIN32
    wchar_t w[1024];
    int k = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)path, (int)n, w, 1023);
    if (k <= 0) return say(err, errn, "ruta no válida");
    w[k] = 0;
    // Ruta completa y sin buscar en otras carpetas, para no abrir una biblioteca ajena.
    wchar_t full[1024];
    DWORD f = GetFullPathNameW(w, 1024, full, NULL);
    if (!f || f >= 1024) return say(err, errn, "ruta no válida");
    lib = LoadLibraryExW(full, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
#else
    char w[4096];
    if (n >= sizeof w || !memchr(path, '/', n)) return say(err, errn, "ruta no válida");
    memcpy(w, path, n);
    w[n] = 0;
    lib = dlopen(w, RTLD_NOW | RTLD_LOCAL);
#endif
    if (!lib) return say(err, errn, "no se encontró la biblioteca de simulación");
#define GET(v, name) if (!(v = SYM(lib, name))) { drop_lib(); return say(err, errn, "falta " name); }
    GET(p_version, "mj_versionString") GET(p_parse, "mj_parseXMLString") GET(p_compile, "mj_compile")
    GET(p_spec_error, "mjs_getError") GET(p_del_spec, "mj_deleteSpec") GET(p_make, "mj_makeData")
    GET(p_step, "mj_step") GET(p_forward, "mj_forward") GET(p_del_data, "mj_deleteData")
    GET(p_del_model, "mj_deleteModel") GET(p_id, "mj_name2id")
    GET(p_force, "mj_contactForce")
    GET(p_on_error, "mju_user_error") GET(p_on_warning, "mju_user_warning")
#undef GET
    // Los datos internos cambian de forma entre versiones: solo sirve la misma con la que se compiló.
    if (strcmp(p_version(), MJ_VERSION)) { drop_lib(); return say(err, errn, "se esperaba MuJoCo " MJ_VERSION); }
    *p_on_error = on_error;
    *p_on_warning = on_warning;
    return 0;
}

// 1 si se soltó; 0 si aún hay escenas abiertas.
int32_t bf_close(void) {
    if (scenes) return 0;
    drop_lib();
    return 1;
}

uint64_t bf_load(const uint8_t *xml, size_t n, uint8_t *err, size_t errn, int32_t *errlen) {
    *errlen = 0;
    if (!lib) { *errlen = say(err, errn, "biblioteca cerrada"); return 0; }
    char *text = malloc(n + 1);
    Scene *s = calloc(1, sizeof *s);
    mjSpec *volatile spec = NULL;
    char why[512] = "";
    if (!text || !s) { free(text); free(s); *errlen = say(err, errn, "sin memoria"); return 0; }
    memcpy(text, xml, n);
    text[n] = 0;
    if (setjmp(back) == 0) {
        armed = 1;
        spec = p_parse(text, NULL, why, sizeof why);
        if (spec) {
            s->m = p_compile(spec, NULL);
            if (!s->m) snprintf(why, sizeof why, "%s", p_spec_error(spec));
        }
        if (s->m) { s->d = p_make(s->m); if (s->d) p_forward(s->m, s->d); }
        armed = 0;
    } else {
        snprintf(why, sizeof why, "%s", last);
        if (s->d) p_del_data(s->d);
        s->d = NULL;
    }
    if (spec) p_del_spec(spec);
    free(text);
    if (!s->d) {
        if (s->m) p_del_model(s->m);
        free(s);
        *errlen = say(err, errn, why[0] ? why : "no se pudo crear la escena");
        return 0;
    }
    scenes++;
    return (uint64_t)(uintptr_t)s;
}

void bf_free(uint64_t h) {
    Scene *s = (Scene *)(uintptr_t)h;
    if (!s) return;
    p_del_data(s->d);
    p_del_model(s->m);
    free(s);
    scenes--;
}

// 0 bien; 1 error grave; 2 la simulación se volvió inestable (MuJoCo la reinicia y lo cuenta).
int32_t bf_step(uint64_t h, uint32_t n) {
    Scene *s = (Scene *)(uintptr_t)h;
    if (s->dead) return 1;
    if (setjmp(back)) { s->dead = 1; return 1; }
    armed = 1;
    for (uint32_t i = 0; i < n; i++) p_step(s->m, s->d);
    armed = 0;
    return s->d->warning[mjWARN_BADQACC].number || s->d->warning[mjWARN_BADQPOS].number
        || s->d->warning[mjWARN_BADQVEL].number || s->d->warning[mjWARN_CNSTRFULL].number
        || s->d->warning[mjWARN_CONTACTFULL].number ? 2 : 0;
}

int32_t bf_body(uint64_t h, const uint8_t *name, size_t n) {
    Scene *s = (Scene *)(uintptr_t)h;
    char b[128];
    if (n >= sizeof b) return -1;
    memcpy(b, name, n);
    b[n] = 0;
    return p_id(s->m, mjOBJ_BODY, b);
}

// Posición (3) y giro (4) de un cuerpo.
int32_t bf_pose(uint64_t h, int32_t id, double *out, size_t n) {
    Scene *s = (Scene *)(uintptr_t)h;
    if (id < 0 || id >= s->m->nbody || n < 7) return 0;
    for (int i = 0; i < 3; i++) out[i] = s->d->xpos[3 * id + i];
    for (int i = 0; i < 4; i++) out[3 + i] = s->d->xquat[4 * id + i];
    return 1;
}

// Dónde está y cómo se mueve un cuerpo suelto: posición (3), giro (4), velocidad (3) y vueltas en sus propios ejes (3).
// Sale de las coordenadas y no de lo calculado para dibujar, que va un paso atrás.
static int joint(const Scene *s, int32_t id) {
    if (id < 0 || id >= s->m->nbody || s->m->body_jntnum[id] != 1) return -1;
    int j = s->m->body_jntadr[id];
    return s->m->jnt_type[j] == mjJNT_FREE ? j : -1;
}
int32_t bf_estado(uint64_t h, int32_t id, double *out, size_t n) {
    Scene *s = (Scene *)(uintptr_t)h;
    int j = joint(s, id);
    if (j < 0 || n < 13) return 0;
    memcpy(out, s->d->qpos + s->m->jnt_qposadr[j], 7 * sizeof *out);
    memcpy(out + 7, s->d->qvel + s->m->jnt_dofadr[j], 6 * sizeof *out);
    return 1;
}
int32_t bf_poner(uint64_t h, int32_t id, const double *in, size_t n) {
    Scene *s = (Scene *)(uintptr_t)h;
    int j = joint(s, id);
    if (j < 0 || n < 13) return 0;
    memcpy(s->d->qpos + s->m->jnt_qposadr[j], in, 7 * sizeof *in);
    memcpy(s->d->qvel + s->m->jnt_dofadr[j], in + 7, 6 * sizeof *in);
    return 1;
}

// Los contactos del último paso, diez números cada uno: cuerpos a y b, punto, hacia dónde empuja a `a`, fuerza y cuánto se enciman.
// Una malla fija con huecos no es un cuerpo: va como -2 - su número. Devuelve cuántos hay, quepan o no.
uint32_t bf_toques(uint64_t h, double *out, size_t n) {
    Scene *s = (Scene *)(uintptr_t)h;
    uint32_t k = 0;
    for (int i = 0; i < s->d->ncon; i++) {
        const mjContact *c = s->d->contact + i;
        if (c->efc_address < 0) continue;
        if ((k + 1) * 10 <= n) {
            mjtNum f[6];
            p_force(s->m, s->d, i, f);
            double *o = out + k * 10;
            for (int e = 0; e < 2; e++) o[e] = c->geom[e] >= 0 ? s->m->geom_bodyid[c->geom[e]] : -2 - c->flex[e];
            for (int e = 0; e < 3; e++) { o[2 + e] = c->pos[e]; o[5 + e] = -c->frame[e]; }
            o[8] = f[0];
            o[9] = c->dist < 0 ? -c->dist : 0;
        }
        k++;
    }
    return k;
}

double bf_mass(uint64_t h, int32_t id) {
    Scene *s = (Scene *)(uintptr_t)h;
    return id < 0 || id >= s->m->nbody ? -1.0 : s->m->body_mass[id];
}
double bf_time(uint64_t h) { return ((Scene *)(uintptr_t)h)->d->time; }
uint32_t bf_contacts(uint64_t h) { return (uint32_t)((Scene *)(uintptr_t)h)->d->ncon; }
uint64_t bf_arena_used(uint64_t h) { return (uint64_t)((Scene *)(uintptr_t)h)->d->maxuse_arena; }
uint64_t bf_arena_size(uint64_t h) { return (uint64_t)((Scene *)(uintptr_t)h)->d->narena; }
