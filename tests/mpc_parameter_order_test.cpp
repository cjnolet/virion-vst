#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include <iostream>
#include <set>

void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
std::string folded(std::string value){for(char& c:value)if(c>='A' && c<='Z')c+=char('a'-'A');return value;}
int main(int argc,char** argv){
    check(argc==2,"pass --sorted or --legacy");
    if(std::string_view(argv[1])=="--invalid"){
        auto* effect=createVirionEffect(nullptr);
        check(!effect,"malformed host projection is refused");
        std::cout<<"PASS: invalid host projection refused\n";return 0;
    }
    const bool sorted=std::string_view(argv[1])=="--sorted";
    check(sorted || std::string_view(argv[1])=="--legacy","known mode");
    auto plugin=std::make_unique<Virion>(true,false);
    check(plugin->sortedHostParameters()==sorted,"profile selects actual sorted host interface");
    AEffect effect{};effect.object=plugin.get();effect.numParams=plugin->publishedParameterCount();
    effect.dispatcher=&virionDispatcher;effect.setParameter=&virionSetParameter;effect.getParameter=&virionGetParameter;
    const std::array<std::string_view,16> groups{{"Main","Osc 1","Osc 2","Osc 3","Osc Mix","Filters","Envelopes","LFO 1","LFO 2","LFO 3","Modulation","Arpeggiator","Effects","Settings","Presets","Editor"}};
    std::array<float,kEditableParameters.size()> original{};
    for(size_t i=0;i<original.size();++i)original[i]=plugin->getNormalised(kEditableParameters[i]);
    std::set<std::string> names;
    int lastGroup=-1,bound=0;std::string lastName;
    for(int host=0;host<effect.numParams;++host){
        const int canonical=plugin->canonicalHostParameter(host);
        if(canonical<0){check(!sorted,"sorted interface has no empty slots");continue;}
        ++bound;
        if(sorted || effect.numParams<kParamCount)check(plugin->hostParameter(canonical)==host,"projected host/canonical mappings are bijective");
        check(effect.getParameter(&effect,host)==plugin->hostParameterValue(canonical),"numeric slots read their intended canonical value");
        check(bool(effect.dispatcher(&effect,effCanBeAutomated,host,0,nullptr,0))==plugin->param(canonical).automatable,"automation eligibility is preserved");
        char name[32]{};VstParameterProperties props{};
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);
        const auto result=effect.dispatcher(&effect,effGetParameterProperties,host,0,&props,0);
        allocation_probe::trackAllocations=false;
        check(result==1 && !allocation_probe::allocations,"actual host-name/property queries allocate nothing");
        check(effect.dispatcher(&effect,effGetParameterProperties,host,0,nullptr,0)==0,"null property pointers rejected");
        if(sorted){
            check(std::string_view(name)==plugin->orderedHostParameterName(host),"VST name comes from the actual sorted numeric slot");
            check(std::string_view(props.label)==name,"both name interfaces agree");
            check(names.insert(folded(name)).second,"visible host labels are unique");
            const std::string_view view(name);const auto separator=view.find(" / ");
            check(separator!=std::string_view::npos,"visible section prefix exists");
            const auto found=std::find(groups.begin(),groups.end(),view.substr(0,separator));
            check(found!=groups.end(),"known musical section");
            const int group=int(found-groups.begin());
            check(group>=lastGroup,"actual numeric indices are section ordered");
            if(group==lastGroup)check(lastName<=folded(name),"actual numeric indices are alphabetized inside their section");
            lastGroup=group;lastName=folded(name);
            check(!(props.flags&(kVstParameterSupportsDisplayIndex|kVstParameterSupportsDisplayCategory)),"sorting does not rely on ignored VST display hints");
            if(host<24)std::cout<<"ORDER\t"<<host<<'\t'<<name<<'\t'<<canonical<<'\n';
        }
    }
    for(size_t i=0;i<original.size();++i)check(original[i]==plugin->getNormalised(kEditableParameters[i]),"picker queries do not edit sound values");
    if(sorted){check(bound==effect.numParams,"published surface is dense");check(plugin->canonicalHostParameter(0)!=0,"parameter enumeration was genuinely reordered");}
    for(int slot=0;slot<3;++slot){
        const int host=plugin->hostParameter(virion_ti_soft::knob(slot));check(host>=0,"every live Soft Knob is published");
        const std::string expected=(sorted?"Main / ":"")+std::string(virion_ti_soft::hostNames[size_t(slot)]);
        char name[64]{};effect.dispatcher(&effect,effGetParamName,host,0,name,0);check(name==expected,"explicit Soft Knob name");
        check(plugin->setSoftKnobNameText(kSoftKnobNameEditors[size_t(slot)],"My Patch Name")==1,"custom name commit");
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);check(name==expected,"patch name cannot obscure picker identity");
        effect.dispatcher(&effect,effGetParamDisplay,plugin->hostParameter(virion_ti_soft::caption(slot)),0,name,0);check(std::string_view(name)=="My Patch Name","screen retains custom caption");
        plugin->setProgram((slot+1)%plugin->presetCount());
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);check(name==expected,"preset change leaves picker identity stable");
    }
    for(int canonical:{0,1}){
        const int host=plugin->hostParameter(canonical);check(host>=0,"probe is published");
        effect.setParameter(&effect,host,.25f);check(effect.getParameter(&effect,host)==plugin->getNormalised(canonical),"reordered write reaches its intended sound parameter");
    }
    VstParameterProperties invalid{};
    check(effect.dispatcher(&effect,effGetParameterProperties,-1,0,&invalid,0)==0 && effect.dispatcher(&effect,effGetParameterProperties,effect.numParams,0,&invalid,0)==0,"invalid indices rejected");
    std::cout<<"PASS: "<<(sorted?"physically sorted":"legacy")<<" host interface, "<<bound<<" entries, "<<(sorted?"actual alphabetical numeric order":"legacy alias behavior")<<", explicit Soft Knobs and correct read/write bindings\n";
}
