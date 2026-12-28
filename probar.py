# Prueba en la T4 de Colab, con código público de FORMIR (cf99620), las ideas de IDEAS.md. Una sola compilación; cada variante cambia el texto del programa de la tarjeta.
import hashlib,json,os,re,subprocess,sys,glob,shutil,time
F="/content/fm-ideas";O="/content/salida5"
E={**os.environ,"VK_ICD_FILENAMES":"/tmp/icd.json","VK_DRIVER_FILES":"/tmp/icd.json","BLOOD_CC":"/tmp/wgpu-cc","LD_LIBRARY_PATH":"/usr/lib64-nvidia:/usr/local/lib:/tmp/wgpu/lib","FORMIR_RAYOS":"mano"}
def di(*a): print(*a,flush=True)
def cambia(f,a,b):
    s=open(f).read(); assert s.count(a)==1,(f,a,s.count(a)); open(f,"w").write(s.replace(a,b))
def prepara():
    shutil.rmtree(F,ignore_errors=True); shutil.copytree("/content/fm-solape",F,symlinks=True)
    di("commit",subprocess.run("git rev-parse HEAD; git status --short | head",shell=True,cwd=F,capture_output=True,text=True).stdout)
    l=F+"/tarjeta/gpu/luz.inc"
    cambia(l,'CODIGO(exponer, RAYOS, MATERIA, CAMINO)','probada(CODIGO(exponer, RAYOS, MATERIA, CAMINO))')
    cambia(l,'#define ENVIO_US 80000u','#define ENVIO_US ((uint64_t)(getenv("FM_ENVIO") ? atoi(getenv("FM_ENVIO")) : 80000))')
    cambia(l,'uint32_t ft_luz_abrir(void) {','''static Codigo probada(Codigo c) {
    const char *saca = getenv("FM_SACA"), *usa = getenv("FM_USA");
    if (saca) { FILE *f = fopen(saca, "w"); for (int i = 0; i < c.n; i++) fprintf(f, "%s\\n", c.textos[i]); fclose(f); }
    if (usa) { FILE *f = fopen(usa, "r"); fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *t = calloc(1, (size_t)n + 1); if (fread(t, 1, (size_t)n, f) != (size_t)n) abort(); fclose(f); c.textos[0] = t; c.n = 1; }
    return c;
}
uint32_t ft_luz_abrir(void) {''')
    t=time.time(); r=subprocess.run("rm -f salida/formir-pantalla; bash ./construir.sh pantalla",shell=True,cwd=F,env=E,capture_output=True,text=True)
    di("compilar",r.returncode,round(time.time()-t)); 
    if r.returncode: di((r.stdout+r.stderr)[-3000:]); sys.exit(1)
junta=lambda s: re.sub(r"\s+"," ",s).strip()
def pon(s,a,b,veces=1):
    a=junta(a); assert s.count(a)==veces,(a[:80],s.count(a)); return s.replace(a,junta(b))
def funcion(s,ini,nuevo):
    i=s.index(ini); j=i; n=0
    while True:
        if s[j]=="{": n+=1
        if s[j]=="}":
            n-=1
            if n==0: break
        j+=1
    return s[:i]+junta(nuevo)+s[j+1:]
CERCA='''fn elegir(r: Rayo) -> Golpe {
  let inv = inverso(r.d); var m = Golpe(NADA, LEJOS, 0u); var alto = 0u; var va = vec2u(0u, 0u);
  loop {
    var sigue = false;
    if (va.y > 0u) {
      for (var i = va.x; i < va.x + va.y; i++) { let t = toca(r, i); if (t < LEJOS) { let id = triangulos[i].id; if (t < m.t || (t == m.t && id < m.id)) { m = Golpe(id, t, i); } } }
    } else {
      let n = ramas[va.x];
      let ca = entra(n.alo, n.ahi, r.o, inv, m.t); let cb = entra(n.blo, n.bhi, r.o, inv, m.t);
      let a = vec2u(n.a, n.na); let b = vec2u(n.b, n.nb); let primero = ca <= cb;
      let lejano = select(ca, cb, primero); let cercano = select(cb, ca, primero);
      if (lejano < LEJOS) { pila[alto] = select(a, b, primero); lejos[alto] = lejano; alto += 1u; }
      if (cercano < LEJOS) { va = select(b, a, primero); sigue = true; }
    }
    if (sigue) { continue; }
    loop {
      if (alto == 0u) { return m; }
      alto -= 1u;
      if (lejos[alto] <= m.t * 1.00001 + 1.0e-6) { va = pila[alto]; break; }
    }
  }
  return m;
}'''
TAPA='''fn tapa(r: Rayo) -> bool {
  let inv = inverso(r.d); var alto = 0u; var va = vec2u(0u, 0u);
  loop {
    var sigue = false;
    if (va.y > 0u) { for (var i = va.x; i < va.x + va.y; i++) { if (toca(r, i) < LEJOS) { return true; } } }
    else {
      let n = ramas[va.x]; let ca = entra(n.alo, n.ahi, r.o, inv, r.far); let cb = entra(n.blo, n.bhi, r.o, inv, r.far);
      let a = vec2u(n.a, n.na); let b = vec2u(n.b, n.nb); let primero = ca <= cb;
      if (max(ca, cb) < LEJOS) { pila[alto] = select(a, b, primero); alto += 1u; }
      if (min(ca, cb) < LEJOS) { va = select(b, a, primero); sigue = true; }
    }
    if (sigue) { continue; }
    if (alto == 0u) { return false; }
    alto -= 1u; va = pila[alto];
  }
  return false;
}'''
def rama(s): return funcion(funcion(s,"fn elegir(",CERCA),"fn tapa(",TAPA)
def pila32(s): return pon(pon(s,"pila: array<vec2u, 64>","pila: array<vec2u, 32>"),"lejos: array<f32, 64>","lejos: array<f32, 32>")
def luces4(s): return pon(pon(s,"pruebas: array<Prueba, 8>","pruebas: array<Prueba, 4>"),"cruzadas: array<Prueba, 8>","cruzadas: array<Prueba, 4>")
def suma(s):
    s=pon(s,"for (var i = 0u; i < 13u; i++) { va[i] = suma[lugar * 13u + i]; }"," ".join(f"va[{i}] = suma[lugar * 13u + {i}u];" for i in range(13)))
    return pon(s,"for (var i = 0u; i < 13u; i++) { suma[lugar * 13u + i] = va[i]; }"," ".join(f"suma[lugar * 13u + {i}u] = va[{i}];" for i in range(13)))
def caja(s):
    return funcion(s,"fn entra(",'''fn entra(lo: vec3f, hi: vec3f, o: vec3f, inv: vec3f, tope: f32) -> f32 {
  let p = (lo - o) * inv; let q = (hi - o) * inv; let n = min(p, q); let f = max(p, q);
  let cerca = max(max(n.x, n.y), max(n.z, 0.0)); let fin = min(min(f.x, f.y), min(f.z, tope));
  return select(LEJOS, cerca, cerca <= fin * 1.00001 + 1.0e-6);
}''')
V={"base":([],80000),"envio":([],400000),"rama":([rama],80000),"pila32":([pila32],80000),"luces4":([luces4],80000),"suma":([suma],80000),"caja":([caja],80000),"todo":([rama,pila32,luces4,suma,caja],400000)}
ES={n:(f"/content/m/{n}/e.formir","t") for n in("simple","piezas","interior")}; ES["medir"]=(F+"/tarjeta/medir.formir","medir")
def corre(e,v,m,envio,extra={}):
    f,t=ES[e]; d=f"{O}/{e}-{v}"; shutil.rmtree(d,ignore_errors=True)
    r=subprocess.run(["./salida/formir-pantalla",f,"--toma",t,d,"--tarjeta","--cps","10","--cuadro","0","--tamano","960x540","--muestras",str(m),"--sin","limpiar"],cwd=F,env={**E,"FM_ENVIO":str(envio),**extra},capture_output=True,text=True,timeout=300)
    x=r.stdout+r.stderr; q=re.search(r"trazar=(\d+).*?envios=(\d+)",x); p=glob.glob(d+"/*.png")
    if r.returncode or not q or not p: return None,x[-600:]
    return (int(q[1])/1e6,int(q[2]),hashlib.sha256(open(p[0],"rb").read()).hexdigest()[:12]),x
if __name__=="__main__":
    os.makedirs(O,exist_ok=True); prepara(); r,x=corre("simple","saca",1,80000,{"FM_SACA":O+"/base.wgsl"}); di("saca",r or x)
    base=junta(open(O+"/base.wgsl").read())
    for v,(c,_) in V.items():
        s=base
        for g in c: s=g(s)
        open(f"{O}/{v}.wgsl","w").write(s)
    R={}
    for vuelta in range(2):
        for e in ES:
            for v in (list(V) if vuelta==0 else list(V)[::-1]):
                r,x=corre(e,v,512,V[v][1],{"FM_USA":f"{O}/{v}.wgsl"})
                if r is None: di("FALLÓ",e,v,x); continue
                R.setdefault(e,{}).setdefault(v,[]).append(r); json.dump(R,open(O+"/r.json","w"))
        di("vuelta",vuelta+1)
    for e,x in R.items():
        b=min(q[0] for q in x["base"]); h=x["base"][0][2]
        for v,q in x.items(): di(f"{e:9} {v:7} {min(a[0] for a in q):7.3f} s  {100*(min(a[0] for a in q)/b-1):+6.1f} %  envíos {q[0][1]:4}  {'igual' if all(a[2]==h for a in q) else 'CAMBIA'}  todas {[round(a[0],2) for a in q]}")
    di("FIN")
