#include "../desktop/DesktopContent.hpp"
#include <cassert>
#include <iostream>
int main(int argc,char** argv) {
    assert(argc==2);
    virion::desktop::Content content(argv[1]);
    auto engine=std::make_unique<virion::Engine>(48000.);
    content.prepare(*engine,48000.);
    for(unsigned selector=1;selector<=8;++selector) {
        virion::Patch patch;patch.effects.characterType=selector;
        assert(engine->setPatch(patch));
        assert(engine->ti2CharacterStatus()==virion::Effects::TI2CharacterStatus::ready);
    }
    std::cout<<"PASS desktop Content loads and binds all native Character modes\n";
}
