# legendas.json -> src/legendas.h
import json,os
J=json.load(open('textos/legendas.json',encoding='utf-8')) if os.path.exists('textos/legendas.json') else {'falas':{},'filmes':{}}
def cstr(t):
    b=t.replace('…','...').replace('–','-').replace('—','-').replace('“','"').replace('”','"').replace('’',"'").encode('latin1')
    assert len(b)<290,t
    return '"'+''.join(chr(c) if 32<=c<127 and c not in(34,92,63) else '\\%03o'%c for c in b)+'"'
F=[(int(k,16),round(a*100),round(b*100),t) for k,L in J['falas'].items() for a,b,t in L];F.sort()
# tempo minimo para ler, sem invadir a legenda seguinte da mesma gravacao
def ler(L):
    o=[]
    for i,(k,a,b,t) in enumerate(L):
        b=max(b,a+min(max(130,len(t)*6),b-a+130))
        if i+1<len(L) and L[i+1][0]==k: b=min(b,L[i+1][1])
        o.append((k,a,b,t))
    return o
F=ler(F)
V=[(k,round(a*100),round(b*100),t) for k,L in sorted(J['filmes'].items()) for a,b,t in L]
V=ler(V)
with open('src/legendas.h','w',newline='\n') as f:
    f.write('/* Gerado por textos/legendas.py. Tempos em centesimos de segundo; textos em Latin-1. */\n')
    f.write('#define N_FALAS %d\nstatic const struct { DWORD id; WORD from, to; const char *t; } FALAS[] = {  /* gravacao do motor de som, em ordem */\n'%len(F))
    f.write(''.join('{0x%06X,%d,%d,%s},\n'%(a,b,c,cstr(t)) for a,b,c,t in F) or '{0,0,0,""}\n');f.write('};\n')
    f.write('#define N_FILMES %d\nstatic const struct { const char *file; WORD from, to; const char *t; } FILMES[] = {\n'%len(V))
    f.write(''.join('{"%s",%d,%d,%s},\n'%(a,b,c,cstr(t)) for a,b,c,t in V) or '{"",0,0,""}\n');f.write('};\n')
print(len(F),'legendas de falas,',len(V),'de filmes')
