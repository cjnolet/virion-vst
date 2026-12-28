#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include <iostream>
#include <set>

void check(bool condition,const char* message) {
    if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(int argc,char** argv) {
    check(argc==2,"pass --enabled or --disabled");
    const bool enabled=std::string_view(argv[1])=="--enabled";
    check(enabled || std::string_view(argv[1])=="--disabled","known test mode");
    auto plugin=std::make_unique<Virion>(true,false);
    check(plugin->parameterOrderEnabled()==enabled,"strict opt-in profile enables only the requested presentation");
    AEffect effect{};effect.object=plugin.get();effect.numParams=plugin->publishedParameterCount();
    effect.dispatcher=&virionDispatcher;effect.getParameter=&virionGetParameter;effect.setParameter=&virionSetParameter;
    std::vector<int> mapping;
    std::array<float,kEditableParameters.size()> values{};
    for(size_t slot=0;slot<values.size();++slot)values[slot]=plugin->getNormalised(kEditableParameters[slot]);
    std::set<int> ranks;
    std::vector<int> ordered(size_t(effect.numParams),-1);
    std::array<int,virion_parameter_order::sectionCount> categoryCounts{};
    const int hints=kVstParameterSupportsDisplayIndex|kVstParameterSupportsDisplayCategory;
    for(int host=0;host<effect.numParams;++host) {
        const int canonical=plugin->canonicalHostParameter(host);mapping.push_back(canonical);
        VstParameterProperties actual{};
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        const auto result=effect.dispatcher(&effect,effGetParameterProperties,host,0,&actual,0);
        allocation_probe::trackAllocations=false;
        check(allocation_probe::allocations==0,"presentation queries allocate nothing");
        if(canonical<0){check(result==0,"unbound slots remain absent");continue;}
        check(result==1,"all bound parameter properties remain available");
        check(effect.dispatcher(&effect,effGetParameterProperties,host,0,nullptr,0)==0,"null property pointers remain rejected");
        const int target=plugin->uiQLinkTarget(canonical);
        VstParameterProperties original{};
        check(mpc::detail::dispatcher(&effect,effGetParameterProperties,target>=0?target:canonical,0,&original,0)==1,
              "original SDK property semantics remain readable");
        const int soft=virion_ti_soft::forHandle(canonical);
        if(soft>=0 && canonical==virion_ti_soft::knob(soft)) {
            mpc::copyString(original.label,sizeof(original.label),virion_ti_soft::hostNames[size_t(soft)]);
            mpc::copyString(original.shortLabel,sizeof(original.shortLabel),virion_ti_soft::hostShortNames[size_t(soft)]);
        }
        auto stripped=actual;stripped.flags&=~hints;
        stripped.displayIndex=0;stripped.category=0;stripped.numParametersInCategory=0;
        std::memset(stripped.categoryLabel,0,sizeof(stripped.categoryLabel));
        check(std::memcmp(&stripped,&original,sizeof(original))==0,
              "presentation preserves units, steps, bounds, labels and flags");
        if(enabled) {
            check((actual.flags&hints)==hints,"both VST2 presentation capabilities are advertised");
            check(actual.displayIndex>=0 && ranks.insert(actual.displayIndex).second,"display ranks are unique and nonnegative");
            check(actual.displayIndex<effect.numParams,"display ranks fit the published host space");
            ordered[size_t(actual.displayIndex)]=host;
            const auto group=virion_parameter_order::section(plugin->param(canonical).id);
            check(actual.category==group+1 && std::string_view(actual.categoryLabel)==virion_parameter_order::labels[size_t(group)],
                  "canonical IDs select a stable musical category even through compact aliases");
            ++categoryCounts[size_t(group)];
        } else check(std::memcmp(&actual,&original,sizeof(original))==0,"default profile adds no ordering metadata");
    }
    for(size_t slot=0;slot<values.size();++slot)
        check(plugin->getNormalised(kEditableParameters[slot])==values[slot],"metadata queries leave every editable sound value unchanged");
    if(enabled) {
        check(!ranks.empty() && *ranks.begin()==0 && *ranks.rbegin()==int(ranks.size())-1,"bound display ranks are contiguous");
        int previous=-1;
        for(int group=0;group<virion_parameter_order::sectionCount;++group) {
            int maximum=previous;
            for(int host=0;host<effect.numParams;++host) {
                VstParameterProperties properties{};
                if(effect.dispatcher(&effect,effGetParameterProperties,host,0,&properties,0)!=1 || properties.category!=group+1)continue;
                check(properties.numParametersInCategory==categoryCounts[size_t(group)],"category sizes count exactly the published bound entries");
                check(properties.displayIndex>previous,"musical sections occupy noninterleaving display ranges");
                maximum=std::max(maximum,int(properties.displayIndex));
            }
            previous=maximum;
        }
    }
    if(enabled)for(int rank=0;rank<std::min(32,int(ranks.size()));++rank) {
        const int host=ordered[size_t(rank)];char name[64]{};
        VstParameterProperties properties{};
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);
        effect.dispatcher(&effect,effGetParameterProperties,host,0,&properties,0);
        std::cout<<"ORDER\t"<<rank<<'\t'<<properties.categoryLabel<<'\t'<<name<<'\t'<<host<<'\n';
    }
    for(int slot=0;slot<3;++slot) {
        const int host=plugin->hostParameter(virion_ti_soft::knob(slot));
        check(host>=0,"all three live Soft Knobs are explicitly published");
        char name[64]{};
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);
        check(std::string_view(name)==virion_ti_soft::hostNames[size_t(slot)],"stable Soft Knob name appears in the VST parameter list");
        VstParameterProperties before{};effect.dispatcher(&effect,effGetParameterProperties,host,0,&before,0);
        check(plugin->setSoftKnobNameText(kSoftKnobNameEditors[size_t(slot)],"My Patch Name")==1,"patch-specific name remains editable");
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);
        check(std::string_view(name)==virion_ti_soft::hostNames[size_t(slot)],"custom names do not disguise the mapping-list identity");
        effect.dispatcher(&effect,effGetParamDisplay,plugin->hostParameter(virion_ti_soft::caption(slot)),0,name,0);
        check(std::string_view(name)=="My Patch Name","screen caption retains the patch-specific name");
        plugin->setProgram((slot+1)%plugin->presetCount());
        effect.dispatcher(&effect,effGetParamName,host,0,name,0);
        check(std::string_view(name)==virion_ti_soft::hostNames[size_t(slot)],"preset changes preserve the explicit host name");
        VstParameterProperties after{};effect.dispatcher(&effect,effGetParameterProperties,host,0,&after,0);
        check(std::memcmp(&before,&after,sizeof(before))==0,"Soft Knob presentation remains fixed across preset changes");
    }
    for(int host=0;host<effect.numParams;++host)
        check(plugin->canonicalHostParameter(host)==mapping[size_t(host)],"no host index is remapped");
    VstParameterProperties invalid{};
    check(effect.dispatcher(&effect,effGetParameterProperties,-1,0,&invalid,0)==0 &&
          effect.dispatcher(&effect,effGetParameterProperties,effect.numParams,0,&invalid,0)==0,"invalid host indices remain rejected");
    std::cout<<"PASS: "<<(enabled?"enabled":"disabled")<<" parameter presentation, "<<effect.numParams
             <<" fixed host slots, "<<ranks.size()<<" display ranks, allocation-free metadata and stable Soft Knob identities\n";
}
