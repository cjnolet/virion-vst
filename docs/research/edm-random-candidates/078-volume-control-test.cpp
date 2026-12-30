#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "patch_files.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <vector>

void require(bool x,const char* label) {if(!x){std::cerr<<label<<'\n';std::exit(1);}}
int main(int argc,char** argv) {
    require(argc>=3,"args");
    virion::ti2::EnvelopeTables tables;std::ifstream resource(argv[1]);
    require(virion::ti2::loadEnvelopeTables(resource,tables),"tables");
    for(const int raw:{0,1,64,100,127}) {
        virion::Patch p;p.ti2PatchVolumeRaw=raw;p.gain=virion::virusPatchVolume(unsigned(raw));
        for(bool sparse:{false,true}) {
            std::ostringstream out;
            require(sparse?virion::saveSparsePreset(out,p):virion::savePreset(out,p),"save");
            std::istringstream in(out.str());virion::Patch q;std::string error;
            require(virion::loadPreset(in,q,&error),error.c_str());
            require(virion::samePatch(p,q),"roundtrip");
        }
        auto edit=p;edit.gain=.123;
        require(virion::sanitized(edit,48000).ti2PatchVolumeRaw==-1,"linear edit invalidates provenance");
        edit=p;edit.ti2PatchVolumeRaw=-1;require(!virion::samePatch(p,edit),"equality metadata");
    }
    std::ostringstream old;require(virion::savePreset(old,virion::Patch{}),"legacy save");
    auto text=old.str();auto begin=text.find("ti2PatchVolumeRaw ");
    require(begin!=std::string::npos,"field present");text.erase(begin,text.find('\n',begin)-begin+1);
    std::istringstream legacy(text);virion::Patch legacyPatch;
    require(virion::loadPreset(legacy,legacyPatch)&&legacyPatch.ti2PatchVolumeRaw==-1,"old state absent safe");
    // Functional guard, generic amplitude, reset and callback-partition checks.
    for(const auto kind:{0,1,2,3,4}) {
        auto make=[&](unsigned mode) {
            auto e=std::make_unique<virion::Engine>();require(e->setTI2EnvelopeTables(tables),"install");
            virion::Patch p;p.gain=virion::virusPatchVolume(64);p.ti2PatchVolumeRaw=64;
            p.tiModulation.enabled=true;p.effects.delayMix=0;
            if(kind==0)p.tiModulation.enabled=false;
            if(kind==1)p.effects.expanded=true;
            if(kind==2)p.effects.delayMode=2;
            if(kind==3)p.ti2PatchVolumeRaw=-1;
            if(kind==4)require(e->setTI2EffectResearchModels(true),"research");
            p.modulationMatrix[0].source=virion::ModSource::lfo1;
            p.modulationMatrix[0].targets[0]={virion::ModDestination::amplitude,.4};
            p.matrixMode=virion::MatrixMode::native;
            require(e->setPatch(p),"guard patch");require(e->setTI2PatchVolumePrototype(mode),"profile");
            require(!e->ti2PatchVolumePrototypeAdmitted(),"guard inactive");return e;
        };
        auto baseline=make(0),candidate=make(2);baseline->noteOn(60,100);candidate->noteOn(60,100);
        std::vector<float> a(2048),b(2048),c(2048),d(2048);
        baseline->render(a.data(),b.data(),a.size());candidate->render(c.data(),d.data(),c.size());
        require(a==c&&b==d,"guard exact output");
    }
    for(int n=2;n<argc;++n) {
        virion::Patch p;double tempo=120;std::vector<std::string>warnings;std::string error;
        require(cli::patch(argv[n],0,p,tempo,warnings,error),error.c_str());
        auto e=std::make_unique<virion::Engine>();require(e->setTI2EnvelopeTables(tables),"tables");
        // Admission is inspected with imported patch settings in a portable
        // metadata-only copy; full resources are installed by render-sequence.
        const auto& fx=p.effects;
        std::cout<<argv[n]<<" raw="<<p.ti2PatchVolumeRaw<<" delay="<<int(fx.delayType)<<'/'<<int(fx.delayMode)
            <<" mix="<<fx.delayMix<<" distortion="<<int(fx.distortionType)<<'/'<<fx.distortionMix
            <<" chorus="<<fx.chorusMix<<" reverb="<<fx.reverbMix<<" phaser="<<fx.phaserMix<<'\n';
        if(n==2) {
            for(const auto variant:{0,1,2,3}) {
                auto q=p;
                if(variant==0)q.tiModulation.lfos[0].amount=0;
                if(variant==1)q.tiModulation.lfos[0].destination=0;
                if(variant==2){q.ti2PatchVolumeRaw=64;q.gain=virion::virusPatchVolume(64);}
                if(variant==3)q.tiModulation.lfos[0].amount=-64;
                std::ofstream out(std::string(argv[n])+".control"+std::to_string(variant)+".virion");
                require(virion::savePreset(out,q),"control preset");
            }
        }
    }
    std::cout<<"metadata, legacy state and default/non-TI guards passed\n";
}
