set -e
D="$PWD"
ANTES=38dd701; DESPUES=$(git rev-parse HEAD~1)
for v in antes despues; do
  c=$ANTES; [ $v = antes ] || c=$DESPUES
  git worktree add -q "$D/w-$v" $c
  if [ $v = despues ]; then mv "$D/w-antes/blood" "$D/w-despues/blood"; fi
  (cd "$D/w-$v" && ./construir.sh compilar >/dev/null && ./construir.sh orden >/dev/null)
done
clang -O2 -shared -fPIC medir/cuenta.c -o cuenta.so -ldl
file w-antes/salida/motor
echo "== peticiones de memoria"
for n in 3 5 6 7 10 13 17; do for v in antes despues; do echo "$v pieza $n $(LD_PRELOAD=$D/cuenta.so ./w-$v/salida/motor $n /tmp/x.stl 2>&1 | tail -1)"; done; done
echo "== mismos archivos"
for n in $(seq 17); do ./w-antes/salida/motor $n a.stl; ./w-despues/salida/motor $n b.stl; cmp a.stl b.stl; done; echo iguales
for e in placa caja soporte estuche etiqueta; do ./w-antes/salida/formir ejemplos/$e.formir a.stl >/dev/null; ./w-despues/salida/formir ejemplos/$e.formir b.stl > /dev/null; cmp a.stl b.stl; done; echo iguales
for r in $(seq 40); do for v in antes despues; do ./w-$v/salida/motor | sed "s/^/$v /" >> t.txt; done; done
for r in $(seq 15); do for v in antes despues; do
  for n in $(seq 17); do /usr/bin/time -f "$v p$n %M %R" ./w-$v/salida/motor $n x.stl 2>> m.txt; done
  for e in placa caja soporte estuche etiqueta; do /usr/bin/time -f "$v $e %M %R" ./w-$v/salida/formir ejemplos/$e.formir x.stl 2>> m.txt >/dev/null; done
done; done
python3 - <<'P'
import re,statistics as s,collections
T=collections.defaultdict(list)
for l in open('t.txt'):
    m=re.match(r'(\w+) pieza=(\d+) us=(\d+)',l); T[m[2],m[1]].append(int(m[3]))
print("== tiempo us: mediana (minimo) antes / despues / cambio")
A=B=0
for n in map(str,range(1,18)):
    a,b=T[n,'antes'],T[n,'despues']; A+=s.median(a);B+=s.median(b)
    print(n,s.median(a),min(a),'/',s.median(b),min(b),'/ %+.1f%%'%(100*(s.median(b)/max(1,s.median(a))-1)))
print('suma',A,B,'%+.1f%%'%(100*(B/A-1)))
M=collections.defaultdict(list)
for l in open('m.txt'):
    v,n,k,f=l.split(); M[n,v].append((int(k),int(f)))
print("== memoria maxima KiB: mediana, y fallos de pagina")
for n in dict.fromkeys(k[0] for k in M):
    a,b=M[n,'antes'],M[n,'despues']; q=lambda x,i:s.median(z[i] for z in x)
    print(n,q(a,0),q(b,0),'%+.1f%%'%(100*(q(b,0)/q(a,0)-1)),'|',q(a,1),q(b,1))
P
