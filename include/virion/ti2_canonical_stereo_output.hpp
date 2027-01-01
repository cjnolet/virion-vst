#pragma once

#include "ti2_canonical_esai_interface.hpp"
#include <limits>

namespace virion::ti2::canonical_stereo_output {
using Frame=canonical_esai_interface::TxFrame;
using Word=canonical_esai_interface::Word;
using Sample=std::array<float,2>;

enum class Status {applied,invalidGeometry,unknownWords,outputCapacity};
struct Block {
    const Frame* master=nullptr;
    std::size_t masterCount=0;
    const Frame* slave=nullptr;
    std::size_t slaveCount=0;
};

// TI2 main DAC pair. Master X transmits one two-slot frame per sample on
// TX2. Slave Y transmits two three-slot frames carrying six lanes each.
// Its control marker locates the first group so the two half-frame audio
// words are summed on the correct sample. Keep the prior 36-word group:
// an output block can read slave words from both sides of its boundary.
class Decoder {
    static constexpr std::size_t lanes=6;
    static constexpr std::size_t slaveSlots=3;
    static constexpr std::size_t slaveFramesPerSample=2;
    static constexpr std::size_t wordsPerFrame=slaveSlots*lanes;
    static constexpr std::size_t wordsPerSample=slaveFramesPerSample*wordsPerFrame;
    static constexpr std::size_t markerPosition=11;
    static constexpr std::size_t leftPosition=4;
    static constexpr unsigned marker=0xedc987u;
    std::array<Word,wordsPerSample> previous_{};
    std::optional<std::size_t> alignment_{};

    static Word slaveWord(const Block& block,std::size_t index)noexcept {
        const auto position=index%wordsPerFrame;
        return block.slave[index/wordsPerFrame].slots[position/lanes][position%lanes];
    }
    Word linkedWord(const Block& block,std::size_t index)const noexcept {
        if(index<wordsPerSample)return previous_[index];
        return slaveWord(block,index-wordsPerSample);
    }
    static float sample(Word word)noexcept {return static_cast<float>(word)*0x1p-23f;}

public:
    void reset()noexcept {
        previous_.fill(0);
        alignment_.reset();
    }
    std::optional<std::size_t> alignment()const noexcept{return alignment_;}

    // All regular audio input pointers and output capacity refer to a single
    // complete host block. A new marker affects the whole block before any
    // sample is published. Malformed/short input changes neither prior
    // alignment nor output. Empty blocks leave the owner and output intact.
    Status process(const Block& block,Sample* output,std::size_t capacity)noexcept {
        if(block.masterCount>(std::numeric_limits<std::size_t>::max()-wordsPerSample)/wordsPerSample||
           block.slaveCount!=block.masterCount*slaveFramesPerSample||
           (block.masterCount&&(!block.master||!block.slave)))return Status::invalidGeometry;
        if(!block.masterCount)return Status::applied;
        if(!output||capacity<block.masterCount)return Status::outputCapacity;
        for(std::size_t i=0;i<block.masterCount;++i) {
            if(block.master[i].count!=2)return Status::invalidGeometry;
            if(!block.master[i].complete(2)||!block.master[i].valid())return Status::unknownWords;
        }
        for(std::size_t i=0;i<block.slaveCount;++i) {
            if(block.slave[i].count!=slaveSlots)return Status::invalidGeometry;
            if(!block.slave[i].complete(slaveSlots)||!block.slave[i].valid())return Status::unknownWords;
        }

        auto found=alignment_;
        const auto wordCount=block.masterCount*wordsPerSample;
        for(std::size_t i=0;i<wordCount;++i) {
            if((unsigned(slaveWord(block,i))&0xffffffu)!=marker)continue;
            const auto candidate=(i+wordsPerSample-markerPosition)%wordsPerSample;
            if(found&&candidate%wordsPerFrame!=*found%wordsPerFrame)continue;
            found=candidate;
            break;
        }
        for(std::size_t i=0;i<block.masterCount;++i) {
            const auto& master=block.master[i];
            auto left=sample(master.slots[0][2]);
            auto right=sample(master.slots[1][2]);
            if(found) {
                const auto base=i*wordsPerSample+*found+leftPosition;
                left+=sample(linkedWord(block,base));
                right+=sample(linkedWord(block,base+wordsPerFrame));
            }
            output[i]={left,right};
        }
        for(std::size_t i=0;i<wordsPerSample;++i)
            previous_[i]=slaveWord(block,wordCount-wordsPerSample+i);
        alignment_=found;
        return Status::applied;
    }
};
}
