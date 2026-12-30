#include "virion/preset_io.hpp"
#include "virion/patch_equal.hpp"
#include "virion/virus_import.hpp"
#include <cassert>
#include <iomanip>
#include <iostream>
#include <sstream>

int main() {
    using namespace virion;
    Patch defaults;
    assert(!defaults.ti2PatchVolumeControls && defaults.ti2PatchVolumeRaw==127);
    VirusSingle source;source.parameters[0]=12;source.parameters[91]=93;
    const auto imported=importVirusSingle(source);
    assert(imported.patch.ti2PatchVolumeControls && imported.patch.ti2PatchVolumeRaw==93);
    assert(source.parameters[91]==93);
    source.parameterCount=256;
    assert(!importVirusSingle(source).patch.ti2PatchVolumeControls);

    Patch authored;authored.ti2PatchVolumeControls=true;authored.ti2PatchVolumeRaw=93;
    auto other=authored;other.ti2PatchVolumeControls=false;
    assert(!samePatch(authored,other));
    other=authored;other.ti2PatchVolumeRaw=94;
    assert(!samePatch(authored,other));
    std::ostringstream encoded;
    assert(savePreset(encoded,authored));
    Patch restored;std::istringstream serialized(encoded.str());
    assert(loadPreset(serialized,restored) && samePatch(authored,restored));
    std::istringstream sparse("VirionPatch 3\n");
    assert(loadPreset(sparse,restored) && !restored.ti2PatchVolumeControls && restored.ti2PatchVolumeRaw==127);

    std::ostringstream legacy;legacy<<"VirionPatch 2\n";
    detail::visitPatch(authored,[&](const auto& key,const auto& value) {
        const std::string name(key);
        if(name!="ti2PatchVolumeControls" && name!="ti2PatchVolumeRaw")
            legacy<<name<<' '<<std::setprecision(17)<<double(value)<<'\n';
    });
    std::istringstream old(legacy.str());
    assert(loadPreset(old,restored) && !restored.ti2PatchVolumeControls && restored.ti2PatchVolumeRaw==127);
    const auto before=restored;
    for(const auto* document:{"VirionPatch 3\nti2PatchVolumeRaw 128\n",
                              "VirionPatch 3\nti2PatchVolumeRaw -1\n",
                              "VirionPatch 3\nti2PatchVolumeRaw 93.5\n"}) {
        std::istringstream invalid(document);
        assert(!loadPreset(invalid,restored) && samePatch(before,restored));
    }
    std::istringstream partial(legacy.str()+"ti2PatchVolumeControls 1\n");
    assert(!loadPreset(partial,restored) && samePatch(before,restored));
    std::cout<<"PASS: original raw91 provenance, native/legacy defaults, equality, persistence and atomic invalid-state rejection\n";
}
