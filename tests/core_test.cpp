#include "../src/core/Pattern.h"
#include <cassert>
#include <iostream>
using namespace psy;
static void show(const Pattern& p){ // Pianoroll in Text: X = Notenbeginn, = = Haltedauer
  std::string r(p.length(),'.'); std::string deg;
  for(int i=0;i<p.length();++i){auto&s=p.steps[i]; if(!s.on) continue; int L=(int)std::round(p.playedLength(i)); r[i]='X'; for(int k=1;k<L&&i+k<p.length();++k) if(r[i+k]=='.') r[i+k]='=';}
  for(int i=0;i<p.length();++i){ if(i%8==0) std::cout<<"|"; std::cout<<r[i]; } std::cout<<"|  ";
  for(auto&s:p.steps) if(s.on) std::cout<<s.degree<<" "; std::cout<<"\n";}
int main(){
  Key k; k.root=0; k.scale=0;
  for(int n=0;n<128;++n){ int d=k.nearestDegree(n); assert(k.isInScale(k.degreeToNote(d))); }
  for (size_t s=0;s<allScales().size();++s){ Key kk{0,(int)s}; ChordSettings cs; for(int t=0;t<10;++t){cs.type=(ChordType)t; for(int inv=0;inv<4;++inv){cs.inversion=inv; auto c=buildChord(kk,35,cs); assert(!c.empty()); for(int x:c) assert(kk.isInScale(x));}} }
  Generator g(7); GeneratorSettings gs; gs.length=32; gs.structure=Structure::Repeat;
  for(int c=1;c<=5;++c){ gs.complexity=c; std::cout<<"Komplexitaet "<<c<<"\n"; for(int t=0;t<3;++t) show(g.generate(gs,7)); }
  gs.complexity=3;
  for(int tm=0;tm<4;++tm){ gs.tone=(ToneMode)tm; std::cout<<toneModeNames()[tm]<<"\n"; show(g.generate(gs,7)); }
  for(int st=0;st<4;++st){ gs.structure=(Structure)st; std::cout<<structureNames()[st]<<"\n"; show(g.generate(gs,7)); }
  gs.rhythm=RhythmMode::RandomSteps; std::cout<<"Zufall\n"; show(g.generate(gs,7));
  // Fuzz
  for(int it=0;it<20000;++it){ GeneratorSettings f; f.length=(int[]){8,16,32,64}[it%4]; f.complexity=1+it%5; f.phraseSteps=(int[]){4,8,16}[it%3]; f.tone=(ToneMode)(it%4); f.structure=(Structure)((it/4)%4); f.rangeOctaves=1+it%4; f.lowestOctave=(it%5)-2; f.jumpiness=(it%11)/10.f; f.rhythm=(RhythmMode)((it/16)%2);
    auto p=g.generate(f,allScales()[it%50].steps.size()); assert(p.length()==f.length); assert(p.steps[0].on);
    for(int i=0;i<p.length();++i) if(p.steps[i].on){ assert(p.playedLength(i)>0.05); assert(p.steps[i].gate>0); }
    auto q=g.rerollRhythm(f,p); assert(q.length()==p.length()); auto r=g.rerollNotes(f,7,p); }
  std::cout<<"OK\n";
}
