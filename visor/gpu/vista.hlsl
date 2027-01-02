// La vista 3D en la tarjeta gráfica. Las cuentas son las de visor/dibujo.blood, para que las dos imágenes salgan iguales.
// Tras cambiar este archivo: sh visor/gpu/generar.sh

#define RAIZ "CBV(b0), SRV(t0), SRV(t1), SRV(t2), SRV(t3), SRV(t4), SRV(t5), SRV(t6), SRV(t7), RootConstants(num32BitConstants=1, b1), UAV(u0), UAV(u1)"

// El mismo orden que `Solid.sheet` en visor/dibujo.blood; `counts` lo llena gpu.c.
cbuffer Sheet : register(b0) {
    float3 right; float lens;
    float3 up;    float near_z;
    float3 out_;  float dist;
    float3 to;    float high;       // Altura de la cámara sobre el suelo.
    float3 from;  float line_alpha;
    float2 size;  float pen; float thick;
    float3 mid;   float step_mm;
    float fade_near; float fade_far; float shade_alpha; float shade_side;
    float3 shade; float has_shade;  // Esquina de la sombra y lo que mide un cuadro.
    float3 sun_dir; float inside;   // 1 si alguna cara puede cruzar el plano cercano.
    float4 sun; float4 fill; float4 sky; float4 ground;
    float4 body; float4 back; float4 ink; float4 grid; float4 strong; float4 axis_x; float4 axis_y; // De 0 a 255.
    float4 marks[3]; float4 marked; // Color y fuerza de las caras resaltadas, y cuáles son.
    float4 marked_on;               // En qué copia está cada una y, si cada triángulo lleva su color, cuántos son.
    float4 cut;                     // Plano de corte: hacia dónde quita y desde dónde.
    float4 cap; float4 hatch;       // Color de la tapa y de sus rayas; `a` dice cada cuánto van y cuánto miden.
    float4 lamp_at[4]; float4 lamp_ink[4]; float4 lamp_aim[4]; // Las luces de la toma: ver `Lamp` en trazo/tema.blood.
    float4 mueve[3];                // Lo que se arrastra: tres renglones con sus ejes y lo que se corre.
    float4 suelto;                  // Cuántos tramos se mueven y si su sombra se pinta.
    float4 sombra2;                 // Esquina de esa sombra y lo que mide un cuadro.
    float4 tramos[8];               // Puntos y caras de cada tramo, de dónde a dónde.
    uint4 counts;                   // Aristas marcadas, dónde empiezan las normales de las caras y aristas de los dos tipos y pedazos que caben.
};
ByteAddressBuffer pts : register(t0);
ByteAddressBuffer normals : register(t1);
ByteAddressBuffer corners : register(t2);
ByteAddressBuffer lines : register(t3);
ByteAddressBuffer turns : register(t4);
ByteAddressBuffer cover : register(t5);
ByteAddressBuffer skin : register(t6);

ByteAddressBuffer places : register(t7);
cbuffer Pass : register(b1) { uint glass; }; // 1 mientras se dibujan las copias transparentes.

// Lo transparente se junta por píxel y sin orden: cada pedazo es el anterior de su píxel, profundidad, color y opacidad.
// `heads` lleva la cuenta de pedazos y luego, por píxel, el último más uno. Lo ordena y lo mezcla `capas_ps`.
RWByteAddressBuffer heads : register(u0);
RWByteAddressBuffer shards : register(u1);
#define LAYERS 32         // Las más cercanas, como en visor/dibujo.blood.
#define FRONT 0xff000000u
#define STROKE 0xfe000000u
void add(float2 at, float z, uint color, float alpha) {
    uint n, last;
    heads.InterlockedAdd(0, 1, n);
    if (n >= counts.w) return; // gpu.c lo nota, pide más memoria y repite el cuadro.
    heads.InterlockedExchange(4 + ((uint)at.y * (uint)size.x + (uint)at.x) * 4, n + 1, last);
    shards.Store4(n * 16, uint4(last, asuint(z), color, asuint(alpha)));
}
uint pack(float3 c) { uint3 v = (uint3)c; return v.r << 16 | v.g << 8 | v.b; }
float3 unpack(uint c) { return float3(c >> 16 & 255u, c >> 8 & 255u, c & 255u); }

// Dónde va la copia `k`: tres renglones con un giro, lo que crece y lo que se mueve. `menos` es uno entre lo que crece, para la luz.
struct Seat { float4 x, y, z; float alpha, menos; };
Seat seat_at(uint k) {
    Seat s;
    s.x = asfloat(places.Load4(k * 64));
    s.y = asfloat(places.Load4(k * 64 + 16));
    s.z = asfloat(places.Load4(k * 64 + 32));
    s.alpha = asfloat(places.Load(k * 64 + 48));
    s.menos = asfloat(places.Load(k * 64 + 52));
    return s;
}
bool punto_suelto(uint i) {
    for (uint j = 0; j < (uint)suelto.x; j++) if (i >= (uint)tramos[j].x && i < (uint)tramos[j].y) return true;
    return false;
}
bool cara_suelta(uint i) {
    for (uint j = 0; j < (uint)suelto.x; j++) if (i >= (uint)tramos[j].z && i < (uint)tramos[j].w) return true;
    return false;
}
float3 point_at(Seat s, uint i) {
    float3 p = asfloat(pts.Load3(i * 12));
    if (suelto.x > 0.0 && punto_suelto(i)) p = float3(dot(mueve[0].xyz, p) + mueve[0].w, dot(mueve[1].xyz, p) + mueve[1].w, dot(mueve[2].xyz, p) + mueve[2].w);
    return float3(dot(s.x.xyz, p) + s.x.w, dot(s.y.xyz, p) + s.y.w, dot(s.z.xyz, p) + s.z.w);
}
float3 normal_at(Seat s, uint i) {
    float3 n = asfloat(normals.Load3(i * 12));
    if (suelto.x > 0.0 && (i < counts.y ? punto_suelto(i) : cara_suelta(i - counts.y))) {
        n = float3(dot(mueve[0].xyz, n), dot(mueve[1].xyz, n), dot(mueve[2].xyz, n));
        float l = length(n);
        if (l > 0.0) n /= l;
    }
    return float3(dot(s.x.xyz, n), dot(s.y.xyz, n), dot(s.z.xyz, n)) * s.menos;
}

// Desde la cámara: a la derecha, hacia arriba y hacia adelante.
float3 see(float3 p) {
    float3 d = p - to;
    return float3(dot(d, right), dot(d, up), dist - dot(d, out_));
}
// En píxeles, en dieciseisavos como `Eye.spot`.
float2 spot(float3 v) {
    return trunc(float2(size.x * 0.5 + v.x / v.z * lens, size.y * 0.5 - v.y / v.z * lens) * 16.0) / 16.0;
}
float2 to_clip(float2 px) { return float2(px.x / size.x * 2.0 - 1.0, 1.0 - px.y / size.y * 2.0); }

// Cuánto llega de la luz `k` a una cara en `p` que mira hacia `n`.
float reach(uint k, float3 n, float3 p) {
    if (lamp_at[k].w < 1.5) return max(dot(n, lamp_at[k].xyz), 0.0);
    float3 d = lamp_at[k].xyz - p;
    float far = max(sqrt(dot(d, d)), 1.0);
    d /= far;
    if (-dot(d, lamp_aim[k].xyz) < lamp_aim[k].w) return 0.0;
    return max(dot(n, d), 0.0) * 10000.0 / (far * far);
}
// `stuff` es lo que da `paint` en trazo/dibujo.blood; 0 si no lleva color propio.
float3 lit(float3 n, float3 p, uint stuff) {
    bool own_ink = stuff >> 31 != 0;
    float3 own = own_ink ? unpack(stuff) : body.rgb;
    if (stuff & 0x40000000u) return own;
    float metal = (stuff >> 24 & 7u) / 7.0, gloss = (stuff >> 27 & 7u) / 7.0;
    float s, u = n.z * 0.5 + 0.5;
    float3 light = ground.rgb + (sky.rgb - ground.rgb) * u;
    if (lamp_at[0].w > 0.0) {
        light *= 0.35;
        s = 0.0;
        for (uint k = 0; k < 4; k++) {
            if (lamp_at[k].w == 0.0) continue;
            float l = reach(k, n, p);
            light += lamp_ink[k].rgb * l;
            s = max(s, min(l, 1.0));
        }
    } else {
        s = max(dot(n, sun_dir), 0.0);
        light += sun.rgb * s + fill.rgb * max(dot(n, float3(0.82, 0.52, 0.24)), 0.0);
    }
    float s4 = s * s * s * s;
    return clamp(own * light * (1.0 - 0.35 * metal) + (255.0 + (own - 255.0) * metal) * (gloss * 0.5 * s4 * s4) + 14.0 * s, 0.0, 255.0);
}

struct Face { float4 pos : SV_Position; noperspective float3 color : COLOR; float3 real : REAL; nointerpolation float split : SPLIT; nointerpolation float alpha : ALPHA; float keep : SV_ClipDistance0; };

[RootSignature(RAIZ)]
Face cara_vs(uint id : SV_VertexID, uint copy : SV_InstanceID) {
    Seat s = seat_at(copy);
    uint2 c = corners.Load2(id * 8);
    float3 p = point_at(s, c.x), v = see(p);
    Face o;
    // Las copias que no tocan en esta pasada quedan fuera de la imagen.
    if ((s.alpha < 1.0) != (glass != 0)) { o = (Face)0; o.pos = float4(2.0, 2.0, 0.0, 1.0); return o; }
    o.alpha = s.alpha;
    // La tarjeta recorta lo que da negativo.
    o.keep = cut.w - dot(p, cut.xyz);
    // Con w = distancia, la profundidad queda en 1 - near/z, igual que `deep`.
    float2 xy = v.z < near_z ? float2(v.x * lens * 2.0 / size.x, v.y * lens * 2.0 / size.y) : to_clip(spot(v)) * v.z;
    o.pos = float4(xy, v.z - near_z, v.z);
    uint tri = id / 3;
    float3 l = lit(normal_at(s, c.y), p, marked_on.w > 0.0 ? skin.Load((tri + (uint)marked_on.w) * 4) : 0u);
    if (any(marked.xyz >= 0.0)) {
        float own = (float)skin.Load(tri * 4);
        for (uint j = 0; j < 3; j++) if (marked[j] == own && marked_on[j] == (float)copy) { l += (marks[j].rgb - l) * marks[j].a; break; }
    }
    o.color = o.real = l;
    o.split = 0.0;
    // Parejo en pantalla no significa nada para una esquina detrás de la cámara: ahí la luz se reparte según la distancia.
    if (inside > 0.0) {
        uint t = id / 3 * 3;
        for (uint k = 0; k < 3; k++) if (see(point_at(s, corners.Load((t + k) * 8))).z < near_z) o.split = 1.0;
    }
    return o;
}
[RootSignature(RAIZ)]
float4 cara_ps(Face i) : SV_Target { return float4(floor(clamp(i.split > 0.0 ? i.real : i.color, 0.0, 255.0)) / 255.0, 1.0); }
[RootSignature(RAIZ)] [earlydepthstencil]
void vidrio_ps(Face i, bool front : SV_IsFrontFace) {
    add(i.pos.xy, i.pos.z, front ? FRONT | pack(clamp(i.split > 0.0 ? i.real : i.color, 0.0, 255.0)) : 0u, i.alpha);
}

struct Stroke { float4 pos : SV_Position; noperspective float off : OFF; nointerpolation float alpha : ALPHA; };

// Deja de la arista lo que queda tras el corte.
bool trim(inout float3 a, inout float3 b) {
    float u = dot(a, cut.xyz) - cut.w, v = dot(b, cut.xyz) - cut.w;
    if (u > 0.0 && v > 0.0) return false;
    if (u > 0.0) a += (b - a) * (u / (u - v));
    else if (v > 0.0) b += (a - b) * (v / (v - u));
    return true;
}

// Una arista fina: un paralelogramo que cubre lo mismo que `stroke`.
[RootSignature(RAIZ)]
Stroke linea_vs(uint id : SV_VertexID, uint n : SV_InstanceID) {
    Stroke o;
    o.pos = float4(2.0, 2.0, 0.0, 1.0);
    o.off = 0.0;
    o.alpha = 1.0;
    float3 a, b;
    Seat s = seat_at(n / counts.z);
    n %= counts.z;
    o.alpha = s.alpha;
    if ((s.alpha < 1.0) != (glass != 0)) return o;
    if (n < counts.x) {
        uint2 e = lines.Load2(n * 8);
        a = point_at(s, e.x);
        b = point_at(s, e.y);
        if (!trim(a, b)) return o;
        a = see(a);
        b = see(b);
        bool back_a = a.z < near_z, back_b = b.z < near_z;
        if (back_a && back_b) return o;
        // Se corta donde cruza el plano cercano.
        if (back_a) a = float3(a.xy + (b.xy - a.xy) * ((near_z - a.z) / (b.z - a.z)), near_z);
        if (back_b) b = float3(b.xy + (a.xy - b.xy) * ((near_z - b.z) / (a.z - b.z)), near_z);
    } else {
        // Arista suave: solo si una cara mira a la cámara y la otra no.
        uint4 e = turns.Load4((n - counts.x) * 16);
        float3 p = point_at(s, e.x);
        float3 ray = from - p;
        if ((dot(normal_at(s, counts.y + e.z), ray) > 0.0) == (dot(normal_at(s, counts.y + e.w), ray) > 0.0)) return o;
        a = p;
        b = point_at(s, e.y);
        if (see(a).z < near_z || see(b).z < near_z || !trim(a, b)) return o;
        a = see(a);
        b = see(b);
        if (a.z < near_z || b.z < near_z) return o;
    }
    float2 pa = spot(a), pb = spot(b), d = pb - pa;
    float len = length(d);
    if (!(len > 0.0)) return o;
    bool flat_ = abs(d.x) >= abs(d.y);
    float lean = (flat_ ? abs(d.x) : abs(d.y)) / len;
    float edge = (id & 2) ? pen + 0.5 : -(pen + 0.5);
    float2 px = ((id & 1) ? pb : pa) + (flat_ ? float2(0.0, edge / lean) : float2(edge / lean, 0.0));
    o.pos = float4(to_clip(px), 1.0 - near_z / ((id & 1) ? b.z : a.z) * 1.002, 1.0);
    o.off = edge;
    return o;
}
[RootSignature(RAIZ)]
float4 linea_ps(Stroke i) : SV_Target {
    float part = min(pen + 0.5 - abs(i.off), 1.0);
    if (part <= 0.0) discard;
    return float4(ink.rgb / 255.0, floor(part * line_alpha * 256.0) / 256.0);
}
// En una copia transparente las aristas se notan más que las caras.
[RootSignature(RAIZ)] [earlydepthstencil]
void hilo_ps(Stroke i) {
    float part = min(pen + 0.5 - abs(i.off), 1.0);
    if (part > 0.0) add(i.pos.xy, i.pos.z, STROKE | pack(ink.rgb), floor(part * line_alpha * 256.0) / 256.0 * (i.alpha + 1.0) * 0.5);
}

[RootSignature(RAIZ)]
float4 suelo_vs(uint id : SV_VertexID) : SV_Position { return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 1.0, 1.0); }

float cell_at(uint k) { return (float)((cover.Load(k & ~3u) >> ((k & 3u) * 8u)) & 255u); }

// `base`: dónde empieza esa sombra en `cover`.
float shade_at(float3 shade, float has, uint base, float x, float y, float foot) {
    float u = (x - shade.x) / shade.z - 0.5, v = (y - shade.y) / shade.z - 0.5;
    if (has == 0.0 || !(u >= 0.0 && v >= 0.0 && u < shade_side - 1.0 && v < shade_side - 1.0)) return 0.0;
    uint side = (uint)shade_side, i = (uint)u, j = (uint)v, k = base + j * side + i;
    float fu = u - i, fv = v - j;
    float a = cell_at(k) * (1.0 - fu) + cell_at(k + 1) * fu;
    float b = cell_at(k + side) * (1.0 - fu) + cell_at(k + side + 1) * fu;
    float gain = clamp(2.0 * shade.z / foot, 1.0, 5.0);
    return clamp(((a + (b - a) * fv) / 255.0 - 0.5) * gain + 0.5, 0.0, 1.0);
}
float ruled(float x, float s, float foot) {
    float n = x / s;
    return clamp(thick + 0.5 - abs(n - floor(n + 0.5)) * s / foot, 0.0, 1.0);
}
float calm(float part) { return clamp(1.6 - part * 5.0, 0.0, 1.0); }
uint3 over(uint3 under, float3 top, float a) {
    uint k = (uint)(a * 256.0);
    return (under * (256u - k) + (uint3)top * k) >> 8u;
}

float3 lid(float2 at) { return ((uint)at.x + (uint)at.y) % (uint)cap.a < (uint)hatch.a ? hatch.rgb : cap.rgb; }

// Lo transparente de un píxel, de cerca a lejos, sobre lo opaco. Es `Veil.paint`.
[RootSignature(RAIZ)]
float4 capas_ps(float4 pos : SV_Position) : SV_Target {
    uint at = 4 + ((uint)pos.y * (uint)size.x + (uint)pos.x) * 4, i = heads.Load(at), n = 0, k;
    if (i == 0) discard;
    heads.Store(at, 0); // Queda listo para el cuadro siguiente.
    float z[LAYERS]; uint color[LAYERS]; float alpha[LAYERS];
    while (i != 0) {
        uint4 s = shards.Load4((i - 1) * 16);
        float d = asfloat(s.y);
        i = s.x;
        if (n == LAYERS) { if (d > z[n - 1] || (d == z[n - 1] && s.z >= color[n - 1])) continue; } else n++;
        for (k = n - 1; k > 0 && (z[k - 1] > d || (z[k - 1] == d && color[k - 1] > s.z)); k--) { z[k] = z[k - 1]; color[k] = color[k - 1]; alpha[k] = alpha[k - 1]; }
        z[k] = d; color[k] = s.z; alpha[k] = asfloat(s.w);
    }
    float3 sum = 0.0;
    float rest = 1.0;
    // Si la primera cara se ve por dentro, el corte pasa por el material de esa copia: ahí va su tapa.
    for (k = 0; k < n; k++) {
        if (color[k] >> 24 == STROKE >> 24) continue;
        if (color[k] >> 24 == 0) { sum = lid(pos.xy) * alpha[k]; rest = 1.0 - alpha[k]; }
        break;
    }
    for (k = 0; k < n; k++) {
        if (color[k] >> 24 == 0) continue;
        sum += unpack(color[k]) * (alpha[k] * rest);
        rest *= 1.0 - alpha[k];
    }
    return float4(sum / 255.0, 1.0 - rest);
}

// La tapa del corte, donde lo primero que se ve es una cara por dentro (lo dice el esténcil). Es `Slice.paint`.
struct Lid { float4 color : SV_Target; float depth : SV_Depth; };
[RootSignature(RAIZ)]
Lid tapa_ps(float4 pos : SV_Position) {
    float3 ray = right * ((pos.x - size.x * 0.5) / lens) + up * ((size.y * 0.5 - pos.y) / lens) - out_;
    Lid o;
    o.depth = saturate(1.0 - near_z * dot(cut.xyz, ray) / (cut.w - dot(cut.xyz, from)));
    o.color = float4(lid(pos.xy) / 255.0, 1.0);
    return o;
}

// Solo llena lo que la pieza dejó libre: la prueba de profundidad descarta lo demás.
[RootSignature(RAIZ)]
float4 suelo_ps(float4 pos : SV_Position) : SV_Target {
    float sy = (size.y * 0.5 - pos.y) / lens;
    float fall = up.z * sy - out_.z;
    if (abs(fall) < 0.00001) discard;
    float t = -high / fall;
    if (!(t > 0.0) || t > 1e12) discard;
    float2 a = right.xy * t / lens;
    float2 g = from.xy + t * (up.xy * sy - out_.xy) + a * (pos.x - size.x * 0.5);
    float fade = clamp((fade_far - length(g - mid.xy)) / (fade_far - fade_near), 0.0, 1.0);
    if (fade <= 0.0) discard;
    float lean = -up.z / fall;
    float2 b = ((g - from.xy) * lean + t * up.xy) / lens;
    float2 f = sqrt(a * a + b * b);
    uint3 v = (uint3)back.rgb;
    float thin = max(ruled(g.x, step_mm, f.x) * calm(f.x / step_mm), ruled(g.y, step_mm, f.y) * calm(f.y / step_mm));
    v = over(v, grid.rgb, thin * fade);
    float ten = step_mm * 10.0;
    float bold = max(ruled(g.x, ten, f.x) * calm(f.x / ten), ruled(g.y, ten, f.y) * calm(f.y / ten));
    v = over(v, strong.rgb, bold * fade);
    v = over(v, axis_x.rgb, clamp(thick * 1.6 + 0.5 - abs(g.y) / f.y, 0.0, 1.0) * fade);
    v = over(v, axis_y.rgb, clamp(thick * 1.6 + 0.5 - abs(g.x) / f.x, 0.0, 1.0) * fade);
    if (shade_alpha > 0.0 && high > 0.0) {
        float s = shade_at(shade, has_shade, 0, g.x, g.y, max(f.x, f.y));
        if (suelto.y > 0.0) s = max(s, shade_at(sombra2.xyz, 1.0, (uint)shade_side * (uint)shade_side, g.x, g.y, max(f.x, f.y)));
        v = over(v, 0.0, s * shade_alpha);
    }
    return float4(v / 255.0, 1.0);
}
