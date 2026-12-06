#include <cassert>
#include "../src/core/Melody.h"
#include <iostream>
using namespace psy;
int main(){
  for(auto& fm: factoryMelodies()){
    auto notes=factoryMelodyNotes(fm); auto g=detectKey(notes);
    int si=scaleIndexByName(fm.scale); Key given{fm.root, si};
    int outGiven=0; for(auto&n:notes) if(!given.isInScale(n.note)) ++outGiven;
    std::cout<<fm.name<<": vorgegeben "<<noteNames()[fm.root]<<" "<<fm.scale<<" (ausserhalb: "<<outGiven<<") | erkannt "<<noteNames()[g.key.root]<<" "<<allScales()[g.key.scale].name<<" cov "<<g.coverage<<"\n";
    auto p=melodyToPattern(notes,given,0.25,given.size()*6,128);
    std::cout<<"  steps "<<p.length()<<": "; for(int i=0;i<p.length()&&i<32;++i) std::cout<<(p.steps[i].on?midiNoteName(given.degreeToNote(given.size()*6+p.steps[i].degree)):"."); std::cout<<"\n";
    assert(si>=0);
  }
  Pattern v=varyPattern(melodyToPattern(factoryMelodyNotes(factoryMelodies()[0]),Key{9,1},0.25,42,128),7,0.3f,5); std::cout<<"var ok "<<v.length()<<"\n";
}
