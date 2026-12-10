# Akkord-Statistik je Genre aus Chordonomicon (MIT). Ergebnis: eigene Häufigkeiten (keine Songs) als C++-Header.
import csv, re, sys, collections, math
csv.field_size_limit(10**9)
NOTE = {'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
QUAL = ['maj','min','dim','aug','sus2','sus4','7','maj7','m7','5']
QIV = {'maj':[0,4,7],'min':[0,3,7],'dim':[0,3,6],'aug':[0,4,8],'sus2':[0,2,7],'sus4':[0,5,7],'7':[0,4,7,10],'maj7':[0,4,7,11],'m7':[0,3,7,10],'5':[0,7]}
def parse(tok):
    tok = tok.split('/')[0]
    m = re.match(r'^([A-G])([sb]?)(.*)$', tok)
    if not m: return None
    r = (NOTE[m.group(1)] + (1 if m.group(2)=='s' else -1 if m.group(2)=='b' else 0)) % 12
    q = m.group(3)
    if q in ('', 'maj', '6', 'add9', 'add2', '9') : qq='maj'
    elif q in ('min','m','min6','minadd9','min9','min11'): qq='min'
    elif q.startswith('min7') or q in ('m7',): qq='m7'
    elif q.startswith('dim') or q.startswith('hdim'): qq='dim'
    elif q.startswith('aug'): qq='aug'
    elif q.startswith('sus2'): qq='sus2'
    elif q.startswith('sus'): qq='sus4'
    elif q.startswith('maj7') or q.startswith('maj9'): qq='maj7'
    elif q in ('7','9','11','13') or q.startswith('7'): qq='7'
    elif q=='5' or q=='no3d': qq='5'
    else: return None
    return (r, QUAL.index(qq))
# Krumhansl-Kessler
MAJ=[6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88]
MIN=[6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17]
def corr(a,b):
    ma=sum(a)/12; mb=sum(b)/12
    num=sum((x-ma)*(y-mb) for x,y in zip(a,b)); da=math.sqrt(sum((x-ma)**2 for x in a)); db=math.sqrt(sum((y-mb)**2 for y in b))
    return num/(da*db) if da*db>0 else -1
def key_of(seq):
    h=[0.0]*12
    for r,q in seq:
        for i,iv in enumerate(QIV[QUAL[q]]): h[(r+iv)%12]+= 1.5 if i==0 else 1.0
    best=(-2,0,0)
    for t in range(12):
        rot=[h[(t+i)%12] for i in range(12)]
        for mode,prof in ((0,MAJ),(1,MIN)):
            c=corr(rot,prof)
            if c>best[0]: best=(c,t,mode)
    return best[1],best[2]
GEN = ['techno','trance','pop','rock','reggae','jazz']
def genre_of(row):
    g=row['genres'].lower(); mg=row['main_genre']
    out=[]
    if 'techno' in g: out.append('techno')
    if 'trance' in g or 'goa' in g: out.append('trance')
    if mg in GEN[2:]: out.append(mg)
    return out
uni={ (g,m):collections.Counter() for g in GEN for m in (0,1)}
bi ={ (g,m):collections.Counter() for g in GEN for m in (0,1)}
songs=collections.Counter()
for row in csv.DictReader(open(sys.argv[1],encoding='utf-8')):
    gs=genre_of(row)
    if not gs: continue
    seq=[]
    for t in row['chords'].split():
        if t.startswith('<'): continue
        c=parse(t)
        if c and (not seq or seq[-1]!=c): seq.append(c)
    if len(seq)<3: continue
    tonic,mode=key_of(seq)
    rel=[((r-tonic)%12,q) for r,q in seq]
    for g in gs:
        songs[(g,mode)]+=1
        uni[(g,mode)].update(rel)
        bi[(g,mode)].update(zip(rel,rel[1:]))
N=36
out=[]
out.append('#pragma once\n// Akkord-Statistik je Genre, berechnet aus dem Datensatz Chordonomicon (Kantarelis et al. 2024, MIT-Lizenz).')
out.append('// Nur eigene Häufigkeiten: Akkorde relativ zur geschätzten Tonart (Krumhansl-Profil), Übergänge zwischen aufeinanderfolgenden')
out.append('// Akkorden. Keine Songs, keine Folgen aus dem Datensatz übernommen. Erzeugt mit tools/chordstats/make_stats.py.')
out.append('#include <cstdint>\nnamespace psy::chordstats\n{')
out.append('constexpr int kVocab = %d;\nconstexpr int kGenres = %d;'%(N,len(GEN)))
out.append('// Qualität: 0 Dur, 1 Moll, 2 vermindert, 3 übermäßig, 4 sus2, 5 sus4, 6 Dominant-7, 7 maj7, 8 m7, 9 Quinte')
out.append('struct Table { int songs; int n; uint8_t rel[kVocab]; uint8_t qual[kVocab]; uint16_t uni[kVocab]; uint16_t bi[kVocab][kVocab]; };')
out.append('// [Genre][Modus 0 = Dur-Tonart, 1 = Moll-Tonart]; Genres: '+', '.join(GEN))
out.append('inline const Table& table (int genre, int minorMode)\n{\n    static const Table t[kGenres][2] = {')
for g in GEN:
    out.append('      {')
    for m in (0,1):
        top=[c for c,_ in uni[(g,m)].most_common(N)]
        n=len(top); idx={c:i for i,c in enumerate(top)}
        umax=max([uni[(g,m)][c] for c in top]+[1])
        bmax=max([v for (a,b),v in bi[(g,m)].items() if a in idx and b in idx]+[1])
        rel=[c[0] for c in top]+[0]*(N-n); qual=[c[1] for c in top]+[0]*(N-n)
        un=[max(1,round(uni[(g,m)][c]*65535/umax)) for c in top]+[0]*(N-n)
        B=[[0]*N for _ in range(N)]
        for (a,b),v in bi[(g,m)].items():
            if a in idx and b in idx: B[idx[a]][idx[b]]=round(v*65535/bmax)
        rows=',\n          '.join('{'+','.join(map(str,r))+'}' for r in B)
        out.append('        { %d, %d, {%s}, {%s}, {%s},\n          {%s} },'%(songs[(g,m)],n,','.join(map(str,rel)),','.join(map(str,qual)),','.join(map(str,un)),rows))
        print(g,m,'songs',songs[(g,m)],'vocab',n, 'top', [(c, uni[(g,m)][c]) for c in top[:6]], file=sys.stderr)
    out.append('      },')
out.append('    };\n    return t[genre][minorMode];\n}\n} // namespace psy::chordstats')
open(sys.argv[2],'w').write('\n'.join(out)+'\n')
