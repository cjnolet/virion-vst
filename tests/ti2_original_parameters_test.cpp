#include "virion/virus_import.hpp"
#include "virion/preset_io.hpp"
#include "virion/patch_equal.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <sstream>

int main() {
    using namespace virion;
    ti2::OriginalParameters data;
    assert(!data.read(0) && !data.write(0,1));
    data.present=true;
    for(std::size_t ordinal=0;ordinal<ti2::originalParameterCount;++ordinal) {
        assert(data.write(ordinal,unsigned((ordinal*53+7)%128)));
        assert(data.read(ordinal)==unsigned((ordinal*53+7)%128));
    }
    const auto before=data.values;
    assert(!data.write(512,0) && !data.write(0,128) && data.values==before);
    constexpr std::array<unsigned,4> pages{{0x70,0x71,0x6e,0x6f}};
    for(unsigned ordinal=0;ordinal<512;++ordinal) {
        const auto address=ti2::originalParameterAddress(ordinal);
        assert(address && address->page==pages[ordinal/128] && address->index==ordinal%128);
    }
    assert(!ti2::originalParameterAddress(512));
    data.values[0]=128;assert(!data.read(0));data.values=before;
    VirusSingle single;single.parameters=data.values;single.parameters[0]=12;single.parameters[153]=0;
    const auto imported=importVirusSingle(single);
    assert(imported.source.parameters==single.parameters);
    assert(imported.patch.ti2OriginalParameters.present);
    assert(imported.patch.ti2OriginalParameters.values==single.parameters);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto projected=projectOriginalTI2Parameters(imported.patch.ti2OriginalParameters);
    allocation_probe::trackAllocations=false;
    assert(projected && allocation_probe::allocations==0 && samePatch(*projected,imported.patch));
    assert(!projectOriginalTI2Parameters(ti2::OriginalParameters{}));
    auto invalidVersion=imported.patch.ti2OriginalParameters;
    invalidVersion.values[0]=11;assert(!projectOriginalTI2Parameters(invalidVersion));
    auto invalidByte=imported.patch.ti2OriginalParameters;
    invalidByte.values[511]=128;assert(!projectOriginalTI2Parameters(invalidByte));
    for(unsigned version:{9,10,11}) {
        auto legacySingle=single;legacySingle.parameters[0]=std::uint8_t(version);
        const auto legacyImport=importVirusSingle(legacySingle);
        assert(legacyImport.source.parameters==legacySingle.parameters);
        assert(legacyImport.patch.ti2OriginalParameters.values==canonicalTIParameterView(legacySingle).parameters);
        const auto legacyProjection=projectOriginalTI2Parameters(legacyImport.patch.ti2OriginalParameters);
        assert(legacyProjection && samePatch(*legacyProjection,legacyImport.patch));
    }
    auto shorter=single;shorter.parameterCount=256;
    assert(!importVirusSingle(shorter).patch.ti2OriginalParameters.present);
    for(bool sparse:{false,true}) {
        std::ostringstream output;
        assert(sparse?saveSparsePreset(output,imported.patch):savePreset(output,imported.patch));
        Patch restored;std::istringstream input(output.str());
        assert(loadPreset(input,restored) && samePatch(restored,imported.patch));
    }
    auto other=imported.patch;
    other.ti2OriginalParameters.present=false;assert(!samePatch(other,imported.patch));
    other=imported.patch;other.ti2OriginalParameters.values[511]^=1;assert(!samePatch(other,imported.patch));
    std::ostringstream current;assert(savePreset(current,Patch{}));
    std::istringstream lines(current.str());std::ostringstream legacy;std::string line;
    while(std::getline(lines,line))if(line.rfind("ti2Original",0)!=0)legacy<<line<<'\n';
    Patch restored=imported.patch;
    std::istringstream old(legacy.str());assert(loadPreset(old,restored));
    assert(!restored.ti2OriginalParameters.present && restored.ti2OriginalParameters.values==decltype(data.values){});
    for(const auto* value:{"128","-1","1.5"}) {
        std::istringstream invalid(std::string("VirionPatch 3\nti2OriginalRaw0 ")+value+'\n');
        restored=imported.patch;assert(!loadPreset(invalid,restored) && samePatch(restored,imported.patch));
    }
}
