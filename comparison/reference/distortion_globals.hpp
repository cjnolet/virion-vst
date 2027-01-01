#pragma once
// TI2-specific, read-only global/control snapshot. The upstream DSP-thread
// queue owns scheduling; this adapter neither steps nor changes the processor.
#include "virusLib/device.h"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <atomic>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <stdexcept>

struct DistortionGlobals {
    static constexpr std::array<unsigned,41> xAddresses{{
        0x1f04,0x1fa8,0x5669f,0x566a0,0x566a1,0x566a2,0x566a3,0x566a4,0x566a5,0x482bc,
        0x1f38,0x1f39,0x1f5c,0x1f5d,0x1f5e,0x1f6c,0x54132,0x54131,0x1f05,0x1f06,0x1f6e,0x1e72,0x1e74,0x484b6,0x520b7,0x520cc,0x46d2b,0x46dcc,0x46dcd,0x46dce,0x46dcf,0x46dd0,0x46dd1,0x46dd2,0x46dd3,0x46dd4,0,0x484b5,0x1f75,0x1fa7,0x484b7}};
    static constexpr std::array<unsigned,39> yAddresses{{0x16,0x17,0x25,0x26,0x27,0x43,0x45,0x469a0,0x469a1,0x469a2,0x469a3,0x469a4,0x469a5,0x469a6,0x469a7,0x469a8,0x469a9,0x469aa,0x469ab,0x469ac,0x469ad,0x469ae,0x469af,0x469b0,0x469b1,0x469b2,0x469b3,0x469b4,0x469b5,0x469b6,0x469b7,0x469b8,0,0xb48,0xb49,0xb30,0xb31,0xb32,0x44}};
    struct Row {
        struct Node {
            unsigned address=0,controlsBase=0,controlsCount=0;
            std::array<unsigned,63> words{};
            std::array<unsigned,128> controls{};
        };
        std::array<unsigned,xAddresses.size()> x{};
        std::array<unsigned,yAddresses.size()> y{};
        std::array<unsigned,512> graph{};
        unsigned graphBase=0,graphCount=0;
        std::array<Node,32> nodes{};
        unsigned nodeCount=0;
        std::array<unsigned,1024> partZeroList{};
        unsigned partZeroBase=0,partZeroCount=0;
        std::array<unsigned,0x140> partX{},partY{};
        unsigned partXBase=0,partYBase=0;
        std::array<unsigned,2560> code{};
        std::array<unsigned,258> wave{};
        std::array<unsigned,0xa08> primary{};
        std::atomic<bool> ready{false};
    };
    std::string path;
    bool dumpCode=false,curveNeighborhoods=false;
    std::array<Row,2> rows;
};

inline std::shared_ptr<DistortionGlobals> queueDistortionGlobals(virusLib::Device& device) {
    const auto* path=std::getenv("VIRION_DISTORTION_GLOBALS_FILE");
    if(!path || !*path)return {};
    auto state=std::make_shared<DistortionGlobals>();
    state->path=path;
    const auto* dump=std::getenv("VIRION_DISTORTION_DUMP_CODE");
    state->dumpCode=dump && std::string(dump)=="1";
    const auto* curves=std::getenv("VIRION_DISTORTION_CURVE_NEIGHBORHOODS");
    state->curveNeighborhoods=curves && std::string(curves)=="1";
    for(unsigned index=0;index<2;++index) {
        auto* dsp=device.virionDiagnosticDsp(index);
        if(!dsp)throw std::runtime_error("TI2 global snapshot requires both DSPs");
        dsp->runOnDspThread([state,dsp,index] {
            auto& row=state->rows[index];
            auto& memory=dsp->getMemory();
            if(state->dumpCode)for(unsigned i=0;i<row.code.size();++i)
                row.code[i]=memory.get(dsp56k::MemArea_P,0x1200+i);
            if(state->curveNeighborhoods) {
                for(unsigned i=0;i<row.wave.size();++i)row.wave[i]=memory.get(dsp56k::MemArea_X,0x40042+i);
                for(unsigned i=0;i<row.primary.size();++i)row.primary[i]=memory.get(dsp56k::MemArea_X,0x4535b+i);
            }
            for(unsigned i=0;i<row.x.size();++i)
                row.x[i]=memory.get(dsp56k::MemArea_X,DistortionGlobals::xAddresses[i]);
            for(unsigned i=0;i<row.y.size();++i)
                row.y[i]=memory.get(dsp56k::MemArea_Y,DistortionGlobals::yAddresses[i]);
            const auto px=memory.get(dsp56k::MemArea_X,0),py=memory.get(dsp56k::MemArea_Y,0);
            if(px && py && px+row.partX.size()<=memory.size(dsp56k::MemArea_X) && py+row.partY.size()<=memory.size(dsp56k::MemArea_Y)) {
                row.partXBase=px;row.partYBase=py;
                for(unsigned i=0;i<row.partX.size();++i){row.partX[i]=memory.get(dsp56k::MemArea_X,px+i);row.partY[i]=memory.get(dsp56k::MemArea_Y,py+i);}
            }
            const auto base=memory.get(dsp56k::MemArea_X,0x1f5c);
            const auto count=memory.get(dsp56k::MemArea_X,0x1f5e);
            if(count<=row.graph.size() && base+count<=memory.size(dsp56k::MemArea_X)) {
                row.graphBase=base;row.graphCount=count;
                for(unsigned i=0;i<count;++i)row.graph[i]=memory.get(dsp56k::MemArea_X,base+i);
            }
            auto node=memory.get(dsp56k::MemArea_X,0x54131);
            while(node && row.nodeCount<row.nodes.size()) {
                auto& record=row.nodes[row.nodeCount];
                if(node+record.words.size()>memory.size(dsp56k::MemArea_X))break;
                record.address=node;
                for(unsigned i=0;i<record.words.size();++i)
                    record.words[i]=memory.get(dsp56k::MemArea_X,node+i);
                const auto controls=record.words[0x25],length=record.words[0x26];
                if(length<=record.controls.size() && controls+length<=memory.size(dsp56k::MemArea_X)) {
                    record.controlsBase=controls;record.controlsCount=length;
                    for(unsigned i=0;i<length;++i)record.controls[i]=memory.get(dsp56k::MemArea_X,controls+i);
                }
                ++row.nodeCount;
                if(record.words[2]==0x100000) {
                    const auto target=record.words[0x3e];
                    if(target && target+0x169+row.partY.size()<=memory.size(dsp56k::MemArea_Y)) {
                        row.partXBase=target;row.partYBase=target+0x169;
                        for(unsigned i=0;i<row.partX.size();++i){row.partX[i]=memory.get(dsp56k::MemArea_X,row.partXBase+i);row.partY[i]=memory.get(dsp56k::MemArea_Y,row.partYBase+i);}
                    }
                    const auto start=record.words[0x32],words=record.words[0x33];
                    if(words<=row.partZeroList.size() && start+words<=memory.size(dsp56k::MemArea_X)) {
                        row.partZeroBase=start;row.partZeroCount=words;
                        for(unsigned i=0;i<words;++i)row.partZeroList[i]=memory.get(dsp56k::MemArea_X,start+i);
                    }
                }
                const auto next=record.words[1];
                if(next==node)break;
                node=next;
            }
            row.ready.store(true,std::memory_order_release);
        });
    }
    return state;
}

inline void finishDistortionGlobals(const std::shared_ptr<DistortionGlobals>& state) {
    if(!state)return;
    for(const auto& row:state->rows)if(!row.ready.load(std::memory_order_acquire)) {
        std::cerr<<"DISTORTION_GLOBALS incomplete\n";return;
    }
    std::ofstream output(state->path);
    for(unsigned index=0;index<2;++index) {
        const auto& row=state->rows[index];
        for(unsigned i=0;i<row.x.size();++i)
            output<<index<<" X "<<std::hex<<DistortionGlobals::xAddresses[i]<<' '<<row.x[i]<<std::dec<<'\n';
        for(unsigned i=0;i<row.y.size();++i)
            output<<index<<" Y "<<std::hex<<DistortionGlobals::yAddresses[i]<<' '<<row.y[i]<<std::dec<<'\n';
        for(unsigned i=0;i<row.graphCount;++i)
            output<<index<<" G "<<std::hex<<row.graphBase+i<<' '<<row.graph[i]<<std::dec<<'\n';
        for(unsigned node=0;node<row.nodeCount;++node) {
            const auto& record=row.nodes[node];
            for(unsigned i=0;i<record.words.size();++i)
                output<<index<<" N "<<std::hex<<record.address+i<<' '<<record.words[i]<<std::dec<<'\n';
            for(unsigned i=0;i<record.controlsCount;++i)
                output<<index<<" C "<<std::hex<<record.controlsBase+i<<' '<<record.controls[i]<<std::dec<<'\n';
        }
        for(unsigned i=0;i<row.partZeroCount;++i)
            output<<index<<" L "<<std::hex<<row.partZeroBase+i<<' '<<row.partZeroList[i]<<std::dec<<'\n';
        if(row.partXBase)for(unsigned i=0;i<row.partX.size();++i) {
            output<<index<<" T "<<std::hex<<row.partXBase+i<<' '<<row.partX[i]<<std::dec<<'\n';
            output<<index<<" U "<<std::hex<<row.partYBase+i<<' '<<row.partY[i]<<std::dec<<'\n';
        }
        if(state->curveNeighborhoods) {
            for(unsigned i=0;i<row.wave.size();++i)
                output<<index<<" W "<<std::hex<<0x40042+i<<' '<<row.wave[i]<<std::dec<<'\n';
            for(unsigned i=0;i<row.primary.size();++i)
                output<<index<<" D "<<std::hex<<0x4535b+i<<' '<<row.primary[i]<<std::dec<<'\n';
        }
        if(state->dumpCode)for(unsigned i=0;i<row.code.size();++i)
            output<<index<<" P "<<std::hex<<0x1200+i<<' '<<row.code[i]<<std::dec<<'\n';
    }
    output.close();
    std::cerr<<(output?"DISTORTION_GLOBALS complete\n":"DISTORTION_GLOBALS write-failed\n");
}
