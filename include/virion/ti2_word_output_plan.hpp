#pragma once
#include "ti2_main_graph_plan.hpp"
#include "ti2_word_output_resources.hpp"
#include "ti2_character_vintage3.hpp"
namespace virion::ti2::word_output {
// Consumer adapter of the original selector/port plan. Private resources and
// real dispatched owner coordinates are authenticated by main_graph::construct
// before this boundary. A loader table alone is not live graph qualification.
inline Status bindPlan(const main_graph::Plan& plan,Setup& setup)noexcept {
    using Module=main_graph::Module;
    Graph graph;graph.preHighpass=Branch::absent;graph.commonGain=Branch::present;
    graph.raw511LateDelay=setup.raw511LateDelay?Branch::present:Branch::absent; // explicit allocation snapshot; cached execution predicate remains separate
    for(unsigned i=0;i<plan.selections.size();++i) {
        const auto& selected=plan.selections[i];const auto& choice=selected.choice;
        if(unsigned(selected.module)!=i||!choice.body||!choice.wrapper)return Status::invalidInput;
        const auto module=selected.module;
        // An empty selected body still registers its literal alias ports.
        // Admit only the main template's known contiguous argument pattern.
        const unsigned count=module==Module::globalPre||module==Module::globalPost?6:
            module==Module::distortion?2:4;
        if(choice.portCount!=count)return Status::invalidInput;
        for(unsigned p=0;p<count;++p) {
            const auto kind=p<2?0x980000u:0xa80000u;
            const bool tape=module==Module::postWatch57323&&selected.selector>=1&&selected.selector<=3;
            const auto expected=tape?kind|(choice.body+p):choice.empty||module==Module::postWatch57323||(module==Module::chorus&&selected.selector==1)?kind:kind|(choice.body+p);
            if(choice.ports[p]!=expected)return Status::invalidInput;
        }
        const auto branch=choice.empty?Branch::absent:Branch::present;
        switch(module) {
        case Module::globalPre:
            if(branch==Branch::present)return Status::unsupportedPreHighpass;break;
        case Module::chorus:
            graph.chorus=branch;graph.chorusSelector=selected.selector;
            if(branch==Branch::present){constexpr std::array<unsigned,6> bodies{{0x56e36,0x5703b,0x56e74,0x56f63,0x56fcf,0x570c4}};if(selected.selector<1||selected.selector>6||choice.body!=bodies[selected.selector-1])return Status::unsupportedPreHighpass;}
            break;
        case Module::distortion:
            graph.distortion=branch;graph.distortionSelector=selected.selector;
            if(branch==Branch::present&&!((distortion_classic_word::commonSelector(selected.selector)&&choice.body==0x56b80)||(distortion_rate_word::selector(selected.selector)&&choice.body==0x56bd5)||(distortion_spice_word::selector(selected.selector)&&choice.body==0x56c09)))return Status::unsupportedDistortion;
            break;
        case Module::filterbank:
            graph.filterbank=branch;
            if(branch==Branch::present) {
                constexpr std::array<unsigned,4> bodies{{0x57943,0x57995,0x579e1,0x57a33}};
                if(selected.selector==1) {
                    if(choice.body!=0x5780a)return Status::unsupportedFilterBank;
                } else if(selected.selector==2) {
                    if(choice.body!=0x5772e)return Status::unsupportedFilterBank;
                } else if(selected.selector==3) {
                    if(choice.body!=0x57867)return Status::unsupportedFilterBank;
                } else if(selected.selector==4) {
                    if(choice.body!=0x578d6)return Status::unsupportedFilterBank;
                } else if(ti2_filterbank::varislope::selector(selected.selector)) {
                    constexpr std::array<unsigned,3> slopeBodies{{0x57a8b,0x57b38,0x57be5}};
                    if(choice.body!=slopeBodies[selected.selector-9])return Status::unsupportedFilterBank;
                } else if(!ti2_filterbank::xfadeSections(selected.selector)||
                   choice.body!=bodies[selected.selector-5])return Status::unsupportedFilterBank;
            }
            break;
        case Module::postWatch57323:
            if(selected.selector>3||choice.empty||choice.body!=std::array<unsigned,4>{{0x57346,0x573af,0x574ac,0x575c5}}[selected.selector])return Status::unsupportedPostWatch;
            graph.postWatch=Branch::present;graph.postWatchSelector=selected.selector;break;
        case Module::character: {
            // Selector3's authenticated original body contains only alias ports
            // and FINISH. Its real construction emits no audio instructions.
            if(selected.selector==3) {
                if(!character::vintage3::emptyTemplate(choice))return Status::unsupportedCharacter;
                graph.character=Branch::absent;graph.characterSelector=3;break;
            }
            // Other models require their recovered concrete processing bodies.
            if((selected.selector!=0&&selected.selector!=7&&selected.selector!=8&&!character::fixedTopology(selected.selector))||choice.empty)return Status::unsupportedCharacter;
            constexpr std::array<unsigned,9> bodies{{0x57cdf,0x5de2d,0x5de01,0,0x5de5f,0x5dea9,0x5deed,0x5df3a,0x5df8c}};
            if(choice.body!=bodies[selected.selector])return Status::unsupportedCharacter;
            graph.character=Branch::present;graph.characterSelector=selected.selector;break;
        }
        case Module::globalPost:
            if(branch==Branch::present)return Status::unsupportedGlobalFx;
            graph.globalFx=Branch::absent;break;
        }
    }
    if(!plan.owner||!plan.generation)return Status::invalidInput;
    if(graph.filterbank==Branch::present&&setup.filterbank.type!=
       std::int32_t(plan.selections[unsigned(Module::filterbank)].selector*65536))return Status::invalidInput;
    auto next=setup;next.owner=plan.owner;next.generation=plan.generation;next.graph=graph;setup=next;return Status::applied;
}
} // namespace virion::ti2::word_output
