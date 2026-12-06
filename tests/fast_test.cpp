#include <cassert>
#include "../src/core/Melody.h"
#include <iostream>
using namespace psy;
static void show(const Pattern& p,const Key&k,int base){ for(int i=0;i<p.length()&&i<32;++i){auto&s=p.steps[i]; std::cout<<(s.on?midiNoteName(k.degreeToNote(base+s.degree)):"--")<<" ";} std::cout<<"\n";}
int main(){ Key k{6,scaleIndexByName("Phrygisch")}; Generator g(11); GeneratorSettings gs; gs.rhythm=RhythmMode::FastMelody; gs.length=32; gs.phraseSteps=16; gs.density=0.9f; gs.staccato=0.5f;
 for(int c=0;c<5;++c){ gs.contour=c; auto p=g.generate(gs,7); std::cout<<contourNames()[c]<<":\n "; show(p,k,6*7); }
 auto base=g.generate(gs,7); for(int cy=0;cy<8;++cy){ auto e=evolveCycle(base,cy,8,7,false,123); std::cout<<"Zyklus "<<cy<<": "; show(e,k,6*7);} 
 for(auto&fm:factoryMelodies()){ auto ns=factoryMelodyNotes(fm); Key kk{fm.root,scaleIndexByName(fm.scale)}; assert(kk.scale>=0); int out=0; for(auto&n:ns) if(!kk.isInScale(n.note)) ++out; std::cout<<fm.name<<" ausserhalb="<<out<<"\n"; }
 for(int it=0;it<20000;++it){ GeneratorSettings f=gs; f.rhythm=(RhythmMode)(it%4); f.contour=it%5; f.motifLen=2+it%7; f.length=(int[]){8,16,32,64,128}[it%5]; f.phraseSteps=(int[]){4,8,16}[it%3]; f.structure=(Structure)((it/3)%4); f.rangeOctaves=1+it%4; f.lowestOctave=(it%5)-2;
   int n=allScales()[it%50].steps.size(); auto p=g.generate(f,n); assert(p.length()==std::clamp(f.length,1,128)); auto q=g.rerollNotes(f,n,p); auto r=g.rerollRhythm(f,p); auto e=evolveCycle(p,it%9,9,n,it%2,it); assert(e.length()==p.length()); }
 std::cout<<"OK\n"; }
