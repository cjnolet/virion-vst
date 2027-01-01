#include "virion/ti2_canonical_graph_construction.hpp"
#include "virion/ti2_canonical_source_mix.hpp"
#include "virion/ti2_canonical_work_gates.hpp"
#include "virion/ti2_compiled_source.hpp"
#include "dsp56kEmu/dsp.h"

#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#ifdef VIRION_COMPILED_WORK_ENGINE
#include "virion/engine.hpp"
#endif

namespace {
using namespace dsp56k;
namespace ti2 = virion::ti2;
namespace construction = ti2::canonical_graph_construction;
namespace compiler = ti2::descriptor_compiler;
namespace source = ti2::compiled_source;
namespace mix = ti2::canonical_source_mix;
namespace gates = ti2::canonical_work_gates;
static_assert(!g_useJIT, "Use matching FORCE_INTERPRETER archives");

constexpr unsigned controlTemplate = 0x56576;
constexpr unsigned workTemplate = 0x565ba;
constexpr unsigned masterCell = 0x1f67;
constexpr unsigned lengthCell = 0x1f68;
constexpr unsigned liveCell = 0x1f88;
constexpr unsigned callPc = 0x1ef0;
constexpr unsigned returnPc = 0x1ef2;
constexpr unsigned workBodyPc = 0xf59;

struct PrimarySites {
    unsigned frontend = 0, advanced = 0, ordinary = 0;
};

void require(bool condition, const char* problem) {
    if (!condition) throw std::runtime_error(problem);
}

struct Reference {
    DefaultMemoryValidator validator;
    PeripheralsNop px, py;
    Memory memory{validator, 0x100000, 0x100000, 0x20000};
    DSP dsp{memory, &px, &py};

    void seed(const char* path) {
        std::ifstream file(path);
        unsigned area, address, value;
        while (file >> std::hex >> area >> address >> value)
            memory.set(EMemArea(area), address, value);
        require(file.eof(), "malformed loader seed");
    }

    int get(EMemArea area, unsigned address) {
        return ti2::source_bindings::stored(memory.get(area, address));
    }

    unsigned bits(EMemArea area, unsigned address) {
        return unsigned(get(area, address)) & 0xffffffu;
    }

    void put(EMemArea area, unsigned address, int value) {
        memory.set(area, address, unsigned(value) & 0xffffffu);
    }

    unsigned reg(EReg location) {
        TReg24 value;
        require(dsp.readReg(location, value), "invalid register read width");
        return unsigned(value.var);
    }

    void reg(EReg location, unsigned value) {
        require(dsp.writeReg(location, TReg24(value & 0xffffffu)),
                "invalid register write width");
    }

    void resetRegisters() {
        reg(Reg_SR, 0);
        reg(Reg_SP, 0);
        require(dsp.writeReg(Reg_SC, TReg5(char(0))), "invalid SC write width");
        for (unsigned i = 0; i < 8; ++i) {
            reg(EReg(Reg_R0 + i), 0);
            reg(EReg(Reg_N0 + i), 0);
            reg(EReg(Reg_M0 + i), 0xffffff);
        }
        require(dsp.writeReg(Reg_A, TReg56(0)), "invalid A write width");
        require(dsp.writeReg(Reg_B, TReg56(0)), "invalid B write width");
        for (auto item : {Reg_X0, Reg_X1, Reg_Y0, Reg_Y1}) reg(item, 0);
    }

    void call(unsigned entry) {
        // One original DSP JSR stub in unused caller scratch. No work record
        // or threaded successor is replaced by a stop word.
        dsp.memWriteP(callPc, 0xbf080);
        dsp.memWriteP(callPc + 1, entry);
        dsp.setPC(callPc);
    }

    unsigned runTo(unsigned stop, PrimarySites* primary = nullptr) {
        unsigned steps = 0;
        while (unsigned(dsp.getPC().var) != stop && steps < 200000) {
            if (primary) {
                const unsigned pc = unsigned(dsp.getPC().var);
                primary->frontend += pc == 0x72f;
                primary->advanced += pc == 0x566c6;
                primary->ordinary += pc == 0x430;
            }
            dsp.execInterpreter();
            ++steps;
        }
        if (unsigned(dsp.getPC().var) != stop) {
            std::cerr << "watchdog PC=" << std::hex << dsp.getPC().var
                      << " R3=" << reg(Reg_R3) << " R5=" << reg(Reg_R5)
                      << " expected=" << stop << std::dec << '\n';
            throw std::runtime_error("original step bound");
        }
        require(!dsp.hasPendingInterrupts(), "unexpected pending interrupt");
        return steps;
    }

    void runToDispatch(unsigned stop, unsigned cursor) {
        for (unsigned steps = 0; steps < 200000; ++steps) {
            require(dsp.getPC().var != 0, "dispatch visited the boot vector");
            dsp.execInterpreter();
            if (unsigned(dsp.getPC().var) == stop && reg(Reg_R3) == cursor) {
                require(reg(Reg_R5) == stop, "threaded R5 disagrees with PC");
                return;
            }
        }
        throw std::runtime_error("actual threaded dispatch was not observed");
    }
};

void prepareConstruction(Reference& ref, unsigned firstModel, unsigned secondModel) {
    const auto x = [&](unsigned address, int value) { ref.put(MemArea_X, address, value); };
    // Same linked allocator, program relocation and fixup fixture contracts as
    // canonical_graph_construction_check.cpp. Port templates come from the
    // authenticated loader. P565BA is not assembled or edited by the fixture.
    x(0x53981, 0);
    x(0x53982, 0);
    x(0x53983, 0x80000);
    x(0x53984, 0x6000);
    x(0x53b03, 0x53983);
    x(0x53b04, 0x53985);
    x(0x53b05, 0x53b03);
    x(0x53b06, 0x20000);
    x(0x57d05, 0x57cfd);
    x(0x57d06, 0x57cff);
    x(0x57cfd, 0x124c);
    x(0x57cfe, 0x9b4);
    x(0x1f8c, 0x72000);
    x(0x1f8d, 0x72000);
    x(0x1f8e, 0x72800);
    x(0x1f97, 0x73000);
    x(0x1f98, 0x73000);
    x(0x1f99, 0x73800);
    x(0x1f9a, 0xe00);
    x(0x1f9b, 0);
    x(0x1f9c, 0);
    x(0x54d04, 0x75000);
    x(0x54d05, 0x75000);
    x(0x54d06, 0x75800);
    x(0x54d07, 0x77000);
    x(0x54d08, 0);
    x(0x54dba, 0x74000);
    x(0x54dbb, 0x74000);
    x(0x54dbc, 0x74800);
    x(0x57da3, 0xc00);
    x(0x1f4e, 0);
    x(0x1f04, 0x10000);
    x(0x1f03, 0);
    x(0x54132, 0x6f900);
    x(0x1f3a, 0x100000);
    x(0x1f63, controlTemplate);
    x(0x1f66, workTemplate);
    x(0x56684, int(firstModel << 16));
    x(0x56689, int(secondModel << 16));
    ref.put(MemArea_Y, 0x16, 1);
    ref.put(MemArea_Y, 0x17, 0x7fffff);
}

void qualifyPhysicalBinding(Reference& ref, unsigned master, unsigned length) {
    constexpr int workGeometry = 9;
    const auto read = [&](unsigned address) -> std::optional<int> {
        if (address >= 0xc0000) return {};
        return ref.get(MemArea_X, address);
    };
    const auto writable = [](unsigned address) { return address < 0xc0000; };
    compiler::Registers registers{master, 0};
    compiler::Addressing addressing;
    addressing.actual = true;
    addressing.m.fill(0xffffff);
    auto binding = std::make_unique<compiler::Journal>();
    // Original P5519D/P551BD bind the master WORK graph by calling these
    // bodies. The fixture's other graphs do not participate in this liveness
    // cohort. Their independent global allocation is represented by X54D07.
    require(compiler::census(read, writable, *binding, registers, 1, addressing) ==
                compiler::Status::applied,
            "native work census rejected");
    registers.r4 = master;
    require(compiler::physical(read, writable, *binding, registers, 1,
                               workGeometry, addressing) == compiler::Status::applied,
            "native work physical binding rejected");
    require(compiler::initializeGlobals(read, writable, *binding, addressing) ==
                compiler::Status::applied,
            "native work globals rejected");
    ref.resetRegisters();
    ref.put(MemArea_Y, 0x2c, workGeometry);
    ref.reg(Reg_R4, master);
    ref.call(0x54c2a);
    ref.runTo(returnPc);
    ref.reg(Reg_R4, master);
    ref.call(0x54c72);
    ref.runTo(returnPc);
    require(ref.reg(Reg_R4) == registers.r4 && int(ref.reg(Reg_Y0)) == registers.y0,
            "original/native physical binding return differs");
    ref.call(0x54d3f);
    ref.runTo(returnPc);
    for (unsigned i = 0; i < binding->size(); ++i) {
        const auto address = binding->at(i)->address;
        require(binding->latest(address) == ref.get(MemArea_X, address),
                "original/native final physical binding words differ");
    }
    require(registers.r4 == master + length, "work physical binder did not reach terminal");
    std::cout << "PASS original work census/physical/global binding; journal_stores="
              << binding->size() << " scratch_words=" << registers.y0 << std::endl;
}

void qualifyConstruction(Reference& ref, const compiler::Emission& manifest,
                         unsigned master, unsigned live, unsigned length) {
    require(master && live && master != live && length && length <= 0x1000,
            "distinct bounded master/live blocks missing");
    require(manifest.nodeCount && manifest.nodes[0].record == master,
            "compiler metadata does not identify the original master graph");
    for (unsigned i = 0; i < length; ++i)
        require(ref.get(MemArea_X, master + i) == ref.get(MemArea_X, live + i),
                "original graph copy is not exact");
    for (unsigned i = 0; i < manifest.nodeCount; ++i) {
        const auto& node = manifest.nodes[i];
        const unsigned address = live + (node.record - master);
        require(node.record >= master && node.record - master < length,
                "node outside original graph");
        require(node.hasRuntime && ref.get(MemArea_X, address) == node.runtime,
                "emitted node runtime does not match live record");
        // Records, constructors and symbolic ownership only. Firmware
        // argument/history payload and any rendered sample words stay local.
        std::cout << "node offset=" << std::hex << (node.record - master)
                  << " constructor=" << node.constructor
                  << " runtime=" << ref.bits(MemArea_X, address)
                  << " descriptor=" << node.descriptor
                  << " arguments=" << std::dec << node.count << " source=";
        if (node.source == compiler::noSource) std::cout << "none";
        else std::cout << node.source;
        std::cout << '\n';
    }
}

void qualifyPrefix(Reference& ref, const compiler::Emission& manifest, unsigned live) {
    const auto startsWith = [&](unsigned constructor, unsigned original, unsigned words) {
        for (unsigned i = 0; i < manifest.nodeCount; ++i) {
            const auto& node = manifest.nodes[i];
            if (node.constructor != constructor) continue;
            const unsigned relocated = unsigned(node.runtime);
            require(relocated != original, "fragment was not relocated");
            for (unsigned word = 0; word < words; ++word)
                require(ref.get(MemArea_P, relocated + word) == ref.get(MemArea_P, original + word),
                        "copied fragment does not begin with original runtime instructions");
            return;
        }
        throw std::runtime_error("relocated fragment missing");
    };
    // Compare up to the first metadata store/branch boundary; absolute-target
    // relocation and the fragment's remaining body have separate checks.
    startsWith(0x563d6, 0x563dd, 7);
    startsWith(0x5641a, 0x56421, 6);
    const unsigned prefixPc = unsigned(manifest.nodes[0].runtime);
    ref.runTo(prefixPc);
    require(ref.reg(Reg_R3) == live + 1 && ref.reg(Reg_R5) == prefixPc,
            "actual P0F59 prefix dispatch did not reach the relocated voice entry");
    std::cout << "PASS original work prefix dispatch and both relocated fragment bodies: "
              << "R3=" << std::hex << ref.reg(Reg_R3)
              << " R5=" << ref.reg(Reg_R5) << " M6=" << ref.reg(Reg_M6)
              << " SR=" << ref.reg(Reg_SR) << std::dec << '\n';
}

struct NativeMemory {
    // Independent memory after one initial copy of the original loader plus
    // prepared fixture. External X/Y alias in the genuine MMU and here.
    std::vector<int> x = std::vector<int>(0xc0000), y = std::vector<int>(0x20000);
#ifdef VIRION_COMPILED_WORK_ENGINE
    std::vector<int> p = std::vector<int>(0x20000);
#endif

    explicit NativeMemory(Reference& ref) {
        for (unsigned i = 0; i < x.size(); ++i) x[i] = ref.get(MemArea_X, i);
        for (unsigned i = 0; i < y.size(); ++i) y[i] = ref.get(MemArea_Y, i);
#ifdef VIRION_COMPILED_WORK_ENGINE
        for (unsigned i = 0; i < p.size(); ++i) p[i] = ref.get(MemArea_P, i);
#endif
    }

    int read(source::Space bank, unsigned address) const {
        return bank == source::Space::x || address >= 0x20000 ? x.at(address) : y.at(address);
    }

    void put(source::Space bank, unsigned address, int word) {
        (bank == source::Space::x || address >= 0x20000 ? x : y).at(address) = word;
    }

    template<class Journal>
    void publish(const Journal& writes) {
        for (std::size_t i = 0; i < writes.size(); ++i) {
            const auto* write = writes.at(i);
#ifdef VIRION_COMPILED_WORK_ENGINE
            if ((write->address >> 24) == 2) {
                p.at(write->address & 0xffffffu) = write->value;
                continue;
            }
#endif
            put(write->address >> 24 ? source::Space::y : source::Space::x,
                write->address & 0xffffffu, write->value);
        }
    }

    void compare(Reference& ref) const {
        const auto bank = [&](const auto& expected, EMemArea area) {
            for (unsigned i = 0; i < expected.size(); ++i) {
                if (expected[i] == ref.get(area, i)) continue;
                std::cerr << "memory mismatch area=" << unsigned(area)
                          << " address=" << std::hex << i << std::dec << '\n';
                throw std::runtime_error("retained work image mismatch");
            }
        };
        bank(x, MemArea_X);
        bank(y, MemArea_Y);
#ifdef VIRION_COMPILED_WORK_ENGINE
        bank(p, MemArea_P);
#endif
    }
};

void qualifyRetainedSources(Reference& ref, const compiler::Emission& manifest,
                            source::LiveRecords records) {
    constexpr unsigned frames = 64;
    const auto x = [&](unsigned address, int value) { ref.put(MemArea_X, address, value); };
    const auto y = [&](unsigned address, int value) { ref.put(MemArea_Y, address, value); };
    for (const auto setting : std::array<std::pair<unsigned, int>, 13>{
        {{0x16, 1}, {0x17, 0x7fffff}, {0x20, 6}, {0x22, frames}, {0x23, frames * 128},
         {0x24, frames - 1}, {0x25, frames / 2}, {0x26, frames / 2 - 1}, {0x27, 0},
         {0x43, 0x18b4ec}, {0x59219, 65536}, {0x4a, 0x126201}, {0x4b, 0x322d7}}})
        y(setting.first, setting.second);
    // Actual P566C6 controls are a separate upstream endpoint. Supply only
    // their working words here. Identity zero selects the nonzero original
    // resident ROM waveform at P5FB87, with no manufactured cache table.
    x(0x566b9, 0x200000);
    x(0x566ba, 0x300000);
    x(0x566bb, 0);
    x(0x566bc, 0);
    x(0x566bd, 0);
    x(0x566be, 0);
    x(0x566c3, 65536);
    require(!ref.bits(MemArea_X, 0x5ff2b), "ROM source zero contract changed");

    const auto live = [&](unsigned masterAddress) {
        return records.live + (masterAddress - records.master);
    };
    const auto& classic = manifest.nodes[manifest.sources[0].firstNode];
    require(classic.constructor == 0x5678c, "Classic copy node missing");
    const auto classicInput = ref.bits(MemArea_X, live(classic.arguments));
    std::cout << "classic port addresses input=" << std::hex << classicInput
              << " output=" << ref.bits(MemArea_X, live(classic.arguments + 1))
              << std::dec << std::endl;
    const auto& phase = manifest.nodes[manifest.sources[1].firstNode + 2];
    require(phase.constructor == 0x58f42, "Wavetable retained phase node missing");
    const auto phaseWord = live(phase.arguments + 7);
    for (unsigned i = 0; i < frames + 2; ++i)
        y(classicInput + i, int((i * 61) % 193) * 2048 - 0x30000);
    auto native = std::make_unique<NativeMemory>(ref);
    const auto read = [&](source::Space bank, unsigned address) -> std::optional<int> {
        if (address >= 0xc0000) return {};
        return native->read(bank, address);
    };
    auto writes = std::make_unique<source::Journal>();
    const auto& gain = manifest.nodes[manifest.sources[1].firstNode + manifest.sources[1].nodeCount];
    require(gain.constructor == 0x5af4f, "active Wavetable gain successor missing");
    const auto gainControl = ref.bits(MemArea_X, live(gain.arguments));
    require(gainControl == 0x566bf, "Wavetable gain is not its actual descriptor control");
    const auto masterGainHistory = ref.get(MemArea_X, gain.arguments + 3);
    unsigned visits = 0, movingPhase = 0, classicNonzero = 0, waveNonzero = 0;
    unsigned mixerVisits = 0, mixerNonzero = 0, gainChanges = 0;
    for (unsigned turn = 0; turn < 4; ++turn) {
        const int pitch = 0x200000 + int(turn * 0x60000);
        const int target = std::array<int, 4>{{0x200000, 0x200000, 0, -0x200000}}[turn];
        x(0x566b9, pitch);
        native->put(source::Space::x, 0x566b9, pitch);
        x(gainControl, target);
        native->put(source::Space::x, gainControl, target);
        for (unsigned i = 0; i < manifest.sourceCount; ++i) {
            const auto& invocation = manifest.sources[i];
            const auto entryRecord = live(invocation.firstRecord);
            const auto entryPc = ref.bits(MemArea_X, entryRecord);
            const auto successor = live(invocation.endRecord);
            const auto successorPc = ref.bits(MemArea_X, successor);
            const auto phaseBefore = ref.get(MemArea_X, phaseWord);
            require(manifest.nodes[invocation.firstNode + invocation.nodeCount].source ==
                        compiler::noSource,
                    "cohort must exercise an actual non-source successor");
            ref.resetRegisters();
            ref.reg(Reg_SR, 0x300);
            ref.reg(Reg_R3, entryRecord + 1);
            ref.reg(Reg_R5, entryPc);
            ref.dsp.setPC(entryPc);
            writes->clear();
            source::Result output;
            const auto status = source::processLive(manifest, records, entryPc, ref.reg(Reg_R3),
                                                    read, *writes, output);
            ref.runTo(successorPc);
            std::cout << "source turn=" << turn << " model=" << invocation.model
                      << " next_R3=" << std::hex << ref.reg(Reg_R3)
                      << " next_R5=" << ref.reg(Reg_R5)
                      << " exit_M6=" << ref.reg(Reg_M6) << std::dec << std::endl;
            if (status != source::Status::applied) {
                const auto& first = manifest.nodes[invocation.firstNode];
                const auto& next = manifest.nodes[invocation.firstNode + invocation.nodeCount];
                std::cerr << "live source rejected model=" << invocation.model
                          << " status=" << unsigned(status)
                          << " invocation_completed=" << invocation.completed
                          << " first_offset=" << std::hex << invocation.firstRecord - records.master
                          << " first_record=" << first.record - records.master
                          << " first_arguments=" << first.arguments - records.master
                          << " first_count=" << first.count
                          << " end_offset=" << invocation.endRecord - records.master
                          << " successor_record=" << next.record - records.master
                          << " successor_arguments=" << next.arguments - records.master
                          << " successor_count=" << next.count << std::dec
                          << " directory_valid=" << source::detail::validDirectory(manifest)
                          << " span_valid=" << source::detail::validSpan(records)
                          << " successor_valid="
                          << source::detail::validSuccessor(next, invocation.endRecord,
                                                           records.master + records.words)
                          << " valid_first="
                          << source::detail::validRecord(first, invocation.firstRecord,
                                                         invocation.endRecord)
                          << " valid_constructor=" << source::detail::validConstructor(first)
                          << " geometry=" << *read(source::Space::y, 0x16) << ','
                          << *read(source::Space::y, 0x22) << ',' << *read(source::Space::y, 0x25)
                          << ',' << *read(source::Space::y, 0x27) << '\n';
                throw std::runtime_error("native controlled source rejected");
            }
            native->publish(*writes);
            require(ref.reg(Reg_R3) == output.r3 && ref.reg(Reg_R5) == output.r5 &&
                        output.successorRecord == successor && output.r3 == successor + 1 &&
                        output.r5 == successorPc,
                    "original/native successor PC, live R3 or R5 differs");
            native->compare(ref);
            auto& nonzero = invocation.model == 0 ? classicNonzero : waveNonzero;
            for (unsigned frame = 0; frame < output.frames; ++frame)
                if (ref.get(MemArea_X, output.output + output.offset + frame)) ++nonzero;
            if (invocation.model == 2 && ref.get(MemArea_X, phaseWord) != phaseBefore) ++movingPhase;
            require(ref.get(MemArea_X, phase.arguments + 7) == 0,
                    "live phase leaked into master record");
            if (invocation.model == 2) {
                // Continue directly from the reference's real R3/R5. The
                // source and gain share the same retained native and original
                // memories. The next gate is neither skipped nor replaced
                // in the fixture; it is the comparison stop boundary.
                const auto argBase = live(gain.arguments);
                const auto gainHistory = argBase + 3;
                const auto before = ref.get(MemArea_X, gainHistory);
                writes->clear();
                mix::Result copied;
                require(mix::process(gain, successor, read, *writes, copied) == mix::Status::applied,
                        "native gain successor rejected");
                native->publish(*writes);
                ref.runTo(copied.r5);
                require(ref.reg(Reg_R3) == copied.r3 && ref.reg(Reg_R5) == copied.r5 &&
                            copied.successorRecord == successor + 5,
                        "gain successor's real continuation differs");
                native->compare(ref);
                const auto gainOutput = ref.bits(MemArea_X, argBase + 2);
                for (unsigned frame = 0; frame < output.frames; ++frame)
                    if (ref.get(MemArea_X, gainOutput + output.offset + frame)) ++mixerNonzero;
                if (ref.get(MemArea_X, gainHistory) != before) ++gainChanges;
                require(ref.get(MemArea_X, gainHistory) == target &&
                            ref.get(MemArea_X, gain.arguments + 3) == masterGainHistory,
                        "gain history failed to stay in the live record");
                std::cout << "mixer turn=" << turn << " constructor=5af4f "
                          << " next_R3=" << std::hex << copied.r3 << " next_R5=" << copied.r5
                          << std::dec << '\n';
                ++mixerVisits;
            }
            ++visits;
        }
    }
    require(visits == 8 && movingPhase == 4 && classicNonzero && waveNonzero,
            "retained mixed source witness is vacuous");
    std::cout << "PASS actual relocated controlled sources, real successor boundary and independent "
              << "retained X/Y state: visits=" << visits << " moving_phase=" << movingPhase
              << " classic_nonzero=" << classicNonzero << " wave_nonzero=" << waveNonzero
              << " image_words_per_visit=" << native->x.size() + native->y.size() << '\n';
    require(mixerVisits == 4 && mixerNonzero && gainChanges == 3,
            "actual Wavetable gain witness is vacuous");
    std::cout << "PASS direct Wavetable-to-gain continuation: mixer_visits=" << mixerVisits
              << " nonzero=" << mixerNonzero << " history_changes=" << gainChanges << '\n';
}

constexpr unsigned voicePart = 0x70040, voiceExpanded = 0x45c80;

void prepareVoiceVisit(Reference& ref, bool dualWavetable = false) {
    // A compact ordinary-quality caller derived from
    // canonical_work_voice_graph_check.cpp. Keep the original two 563DD/56421
    // source producers and the actual work-body continuation in this cohort.
    constexpr unsigned part = voicePart, partY = part + 0x169;
    constexpr unsigned physical = 0x50, expanded = voiceExpanded;
    const auto x = [&](unsigned address, int value) { ref.put(MemArea_X, address, value); };
    const auto y = [&](unsigned address, int value) { ref.put(MemArea_Y, address, value); };
    for (unsigned at = part - 0x40; at < partY + 0x130; ++at) x(at, 0);
    for (unsigned i = 0; i < 50; ++i) {
        x(physical + i, 0);
        y(physical + i, 0);
    }
    for (unsigned i = 0; i < 59; ++i) x(expanded + i, 0);
    x(0, part);
    y(0, partY);
    x(2, physical);
    y(2, expanded);
    x(0x1f8b, physical);
    x(0x1f84, 0);
    x(0x1f86, 0x7fffff);
    x(0x1f74, 0x10000);
    x(0x1f50, 0x90000);
    x(0x1f51, 0x92000);
    x(0x484b5, 0x3e8000);
    x(0x484b7, 0);
    x(0x4816d, 0);
    x(0x485a3, 0);
    x(0x46d02, 0xbe8);
    x(0x46d04, 0xbf7);
    x(0x54139, 0);
    y(0x55247, 0x4a000);
    x(0x55249, 0);
    x(0x5524a, 0);
    y(0x56267, 9);
    y(0x4856b, 7);
    y(0x4856c, 512);
    y(0x4856d, 511);
    y(0x4856e, 256);
    y(0x4856f, 9);
    y(0x48570, 0);
    y(0x48571, 0);
    y(0x20, 9);
    y(0x22, 512);
    y(0x23, 65536);
    y(0x24, 511);
    y(0x25, 256);
    y(0x26, 255);
    y(0x27, 0);
    y(0x545fd, 0);
    y(0x46a5c, 64);
    y(0x46a5d, 1);
    y(0x46a5e, 0);
    y(0x481a4, 0);
    x(part, 0x200000);
    y(partY, 0x200000);
    y(partY - 1, -0x800000);
    x(part + 4, ref.get(MemArea_Y, 0x40002) + 0x400000);
    x(part + 5, ref.get(MemArea_Y, 0x40003));
    x(part + 9, 0x685);
    x(part + 0x127, dualWavetable ? 0x20000 : 0);
    y(partY + 0x127, 0x20000);
    x(part + 0x1f, 0xa58);
    x(part + 0x20, 0xa92);
    x(part + 0x21, 0xa58);
    x(part + 0x22, 0xaf1);
    y(partY + 0x1f, 0x46af4);
    y(partY + 0x20, 0xb3a);
    y(partY + 0x21, 0x46af4);
    x(part + 0x23, 0x200000);
    x(part + 0x24, 0x101);
    x(part + 0x25, 256);
    y(partY + 0x25, 0x45b61);
    x(part + 0x26, 0x40000);
    x(part + 0x27, 0x200000);
    y(partY + 0x111, 0x10000);
    x(part - 0x28, 0x1000);
    x(0x48163, 1);
    y(physical + 0x12, 0x400000);
    x(physical + 0x2b, expanded);
    x(physical + 0x2c, part);
    x(physical + 0x2e, 60 * 65536);
    x(physical + 0x26, 0x430000);
    x(physical + 0x27, 0x36000);
    y(physical + 0x27, 0x600);
    x(physical + 0x28, 0xf0000);
    y(physical + 0x28, 0x100000);
    y(physical + 0x29, 0x100000);
    for (unsigned lane = 0; lane < 4; ++lane) {
        const unsigned stage = part - 0x40 + 2 * lane;
        const unsigned position = physical + 3 * lane;
        x(position, 0x200000);
        x(position + 1, stage);
        x(stage, 0x1000);
        y(stage + 0x169, 0x7fffff);
    }
    for (unsigned lane = 0; lane < 3; ++lane) {
        const auto lfo = part - 0x27 + 8 * lane;
        x(lfo, 0x100000);
        x(lfo + 1, 0x4f51a);
        x(lfo + 3, 2);
        x(lfo + 4, 0x100000);
        y(lfo + 0x169, 0x300000);
    }
}

void beginOriginalTransition(Reference& ref) {
    ref.resetRegisters();
    ref.reg(Reg_R7, 0x4a800);
    ref.put(MemArea_X, 0x1f7e, 0x30000);
    ref.put(MemArea_X, 0x1f7f, 0x50000);
    require(ref.dsp.writeReg(Reg_A, TReg56(0x30000ULL << 24)), "current mode A");
    require(ref.dsp.writeReg(Reg_B, TReg56(0x50000ULL << 24)), "previous mode B");
    ref.call(0x543d0);
}

#ifndef VIRION_COMPILED_WORK_ENGINE
void compareOriginalMixerPath(Reference& ref, const compiler::Emission& manifest,
                              source::LiveRecords records) {
    const auto readNode = [&](unsigned address) -> const compiler::EmittedNode& {
        require(address >= records.live && address - records.live < records.words,
                "work dispatch left the allocated live range");
        const unsigned master = records.master + (address - records.live);
        for (unsigned i = 0; i < manifest.nodeCount; ++i)
            if (manifest.nodes[i].record == master) return manifest.nodes[i];
        throw std::runtime_error("original dispatch points between compiler records");
    };
    const auto entry = records.live + manifest.nodes[1].record - records.master;
    ref.runToDispatch(unsigned(manifest.nodes[1].runtime), entry + 1);
    // This one snapshot is the authentic original voice source/descriptor
    // producer boundary. Everything thereafter evolves independently until
    // the next fixed 56421 voice/control body. No gates or ports are primed.
    auto native = std::make_unique<NativeMemory>(ref);
    const auto read = [&](source::Space bank, unsigned address) -> std::optional<int> {
        if (address >= 0xc0000) return {};
        return native->read(bank, address);
    };
    auto writes = std::make_unique<source::Journal>();
    unsigned visited = 0, compiled = 0, mixed = 0, gated = 0;
    std::array<unsigned, 2> signal{};
    while (visited < manifest.nodeCount) {
        const unsigned r3 = ref.reg(Reg_R3);
        require(r3 != 0, "original work lost R3");
        const auto& node = readNode(r3 - 1);
        const auto pc = unsigned(ref.dsp.getPC().var);
        require(pc == unsigned(node.runtime) && pc == ref.reg(Reg_R5), "original resume disagrees with live record");
        if (node.constructor == 0x5641a) break;
        writes->clear();
        unsigned nextR3 = 0, nextR5 = 0, outputAddress = 0, outputFrames = 0, sourceIndex = 0;
        if (node.source != compiler::noSource) {
            source::Result result;
            require(source::processLive(manifest, records, pc, r3, read, *writes, result) ==
                        source::Status::applied,
                    "native source on original-selected work path rejected");
            nextR3 = result.r3;
            nextR5 = result.r5;
            outputAddress = result.output + result.offset;
            outputFrames = result.frames;
            sourceIndex = result.source;
            ++compiled;
        } else if (mix::supported(node.constructor)) {
            mix::Result result;
            require(mix::process(node, r3 - 1, read, *writes, result) == mix::Status::applied,
                    "native mixer on original-selected work path rejected");
            nextR3 = result.r3;
            nextR5 = result.r5;
            ++mixed;
        } else {
            gates::Result result;
            require(gates::process(node, r3 - 1, r3, read, *writes, result) == gates::Status::applied,
                    "native gate on original-selected work path rejected");
            nextR3 = result.r3;
            nextR5 = result.r5;
            ++gated;
        }
        native->publish(*writes);
        std::cout << "source original_graph constructor=" << std::hex << node.constructor
                  << " R3=" << r3 << " R5=" << pc << " M6=" << ref.reg(Reg_M6)
                  << " SR=" << ref.reg(Reg_SR) << " next_R3=" << nextR3
                  << " next_R5=" << nextR5 << std::dec << std::endl;
        ref.runToDispatch(nextR5, nextR3);
        native->compare(ref);
        for (unsigned frame = 0; frame < outputFrames; ++frame)
            if (ref.get(MemArea_X, outputAddress + frame)) ++signal.at(sourceIndex);
        ++visited;
    }
    require(visited < manifest.nodeCount && compiled == 2 && mixed && gated && signal[0] && signal[1],
            "natural P565BA segment did not exercise mixed audible source paths");
    std::cout << "PASS original-selected P565BA segment: nodes=" << visited << " sources="
              << compiled << " mixers=" << mixed << " gates=" << gated
              << " classic_nonzero=" << signal[0] << " wave_nonzero=" << signal[1] << '\n';
}
#endif

void checkOriginalReturn(Reference& ref, PrimarySites* primary = nullptr) {
    ref.runTo(returnPc, primary);
    TReg5 sc;
    require(ref.dsp.readReg(Reg_SC, sc) && !sc.var && !ref.reg(Reg_SP),
            "original caller did not unwind");
    std::cout << "PASS uncut original completion through P5641A and P0F60" << '\n';
}

#ifdef VIRION_COMPILED_WORK_ENGINE
template<class Resource>
Resource loadResource(const char* path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file), {}};
    const auto parsed = Resource::parse(bytes.data(), bytes.size());
    require(bool(parsed), "invalid Engine control resource");
    return *parsed;
}

construction::Registers readCallerRegisters(Reference& ref) {
    construction::Registers registers;
    for (unsigned i = 0; i < 8; ++i) {
        registers.r[i] = ref.reg(EReg(Reg_R0 + i));
        registers.n[i] = ref.reg(EReg(Reg_N0 + i));
        registers.m[i] = ref.reg(EReg(Reg_M0 + i));
    }
    registers.x0 = ti2::source_bindings::stored(ref.reg(Reg_X0));
    registers.x1 = ti2::source_bindings::stored(ref.reg(Reg_X1));
    registers.y0 = ti2::source_bindings::stored(ref.reg(Reg_Y0));
    registers.y1 = ti2::source_bindings::stored(ref.reg(Reg_Y1));
    TReg56 accumulator;
    require(ref.dsp.readReg(Reg_A, accumulator), "invalid original caller A");
    registers.a = dsp_lab::sign_extend(accumulator.var, 56);
    require(ref.dsp.readReg(Reg_B, accumulator), "invalid original caller B");
    registers.b = dsp_lab::sign_extend(accumulator.var, 56);
    return registers;
}

void compareEngineWork(Reference& ref, const construction::Plan& plan,
                       source::LiveRecords records, char** files, unsigned entry,
                       bool dualWavetable = false) {
    const auto primary = loadResource<ti2::primary_receivers::Resources>(files[0]);
    const auto metadata = loadResource<virion::ti2_control_receivers::Metadata>(files[1]);
    const auto lfo = loadResource<ti2::lfo_control::Resources>(files[2]);
    const auto envelope = loadResource<ti2::part_control::Resources>(files[3]);
    const auto noise = loadResource<ti2::noise_color::Resources>(files[4]);
    const auto matrix = loadResource<ti2::matrix_words::Resources>(files[5]);
    auto engine = std::make_unique<virion::Engine>();
    virion::VirusSingle carrier;
    carrier.parameters[0] = 12;
    require(engine->configureFreshTI2CanonicalControls({{primary, lfo, envelope}, noise},
                                                       metadata, voicePart, voiceExpanded,
                                                       carrier, &matrix),
            "Engine could not initialize actual resource interfaces");
    auto native = std::make_unique<NativeMemory>(ref);
    auto journal = std::make_unique<virion::Engine::TI2CanonicalControlJournal>();
    const auto read = [&](source::Space bank, unsigned address) -> std::optional<int> {
        if (address >= 0xc0000) return {};
        return native->read(bank, address);
    };
    const auto readCode = [&](unsigned address) -> std::optional<int> {
        if (address >= 0xc0000) return {};
        return address >= 0x20000 ? native->x[address] : native->p[address];
    };
    const auto advance = [](unsigned address, int increment, unsigned modifier) {
        return dsp_lab::runtime::advanceDsp56300Address24(
            address, increment, modifier, dsp_lab::runtime::AddressDirection::add);
    };
    auto input = readCallerRegisters(ref);
    std::vector<int> master;
    for (unsigned i = 0; i < records.words; ++i)
        master.push_back(ref.get(MemArea_X, records.master + i));
    std::array<unsigned, 2> phaseOffsets{};
    if (dualWavetable) {
        const auto& manifest = plan.graphs[1];
        for (unsigned i = 0; i < 2; ++i) {
            const auto& phase = manifest.nodes[manifest.sources[i].firstNode + 2];
            require(phase.constructor == 0x58f42, "dual Wavetable phase record missing");
            phaseOffsets[i] = phase.arguments + 7 - records.master;
        }
        require(phaseOffsets[0] != phaseOffsets[1], "dual Wavetable phases alias their records");
    }
    using Epoch = ti2::quality_owner::OscillatorCode;
    namespace work = ti2::canonical_work_voice_graph;
    auto joined = input;
    const auto result = engine->processTI2CanonicalRetainedWork(
        entry, plan, Epoch::ordinary, joined, read, readCode, *journal, advance);
    const auto mode = result ? "joined" : "staged";
    unsigned steps = 1, stores = 0;
    if (result) {
        stores = unsigned(journal->size());
        native->publish(*journal);
        input = joined;
    } else {
        using SupervisorStatus = ti2::canonical_program_supervisor::Status;
        if (result.status != SupervisorStatus::capacity)
            std::cerr << "joined Supervisor rejected status=" << unsigned(result.status)
                      << " endpoint=" << std::hex << result.endpoint << std::dec << '\n';
        require(result.status == SupervisorStatus::capacity && result.endpoint == 0xf60,
                "joined Engine work call failed before the known journal bound");
        require(journal->size() == 0 && joined.r == input.r && joined.n == input.n &&
                    joined.m == input.m && joined.a == input.a && joined.b == input.b,
                "failed joined call changed the initial context");
        std::cout << "source joined capacity preserved at P0F60; staged work uses its own journals"
                  << '\n';
        auto cursor = entry == workBodyPc ? work::Cursor{} : work::Cursor::forTransition(entry);
        work::Result next;
        unsigned compiled = 0;
        steps = 0;
        while (steps < 64 && !next.complete) {
            journal->clear();
            const auto status = engine->stepTI2CanonicalWorkVoiceGraph(
                cursor, Epoch::ordinary, input, read, readCode, *journal, next, advance, &plan);
            std::cout << "source staged " << steps << " status=" << unsigned(status)
                      << " nextEntry=" << std::hex << cursor.nextEntry << " R3=" << input.r[3]
                      << " R5=" << input.r[5] << std::dec << '\n';
            require(status == work::Status::applied, "staged Engine work did not advance");
            native->publish(*journal);
            stores += unsigned(journal->size());
            compiled += next.compiledSources;
            ++steps;
        }
        require(next.complete && compiled == 2, "staged Engine work did not run both sources and return");
    }
    PrimarySites primarySites;
    checkOriginalReturn(ref, &primarySites);
    const auto live = ref.bits(MemArea_X, liveCell);
    require(live != records.master && live &&
                (entry == workBodyPc ? live == records.live : live != records.live),
            "original live block has the wrong lifetime");
    for (unsigned i = 0; i < records.words; ++i)
        require(master[i] == ref.get(MemArea_X, records.master + i),
                "original processing changed the master graph");
    require(ref.reg(Reg_R3) == input.r[3] && ref.reg(Reg_R5) == input.r[5],
            "original and native complete work dispatch registers differ");
    native->compare(ref);
    if (dualWavetable) {
        require(primarySites.frontend && primarySites.advanced && !primarySites.ordinary,
                "dual Wavetable did not run original P72F/P566C6 with P430 bypass");
        for (unsigned offset : phaseOffsets)
            require(ref.get(MemArea_X, live + offset) != master.at(offset),
                    "dual Wavetable phase did not advance");
        unsigned nonzero = 0;
        for (unsigned i = 0; i < 512; ++i)
            if (ref.get(MemArea_Y, 0xc00 + i)) ++nonzero;
        require(nonzero != 0, "dual Wavetable mixer output is silent");
        std::cout << "PASS dual Wavetable original frontend P72F=" << primarySites.frontend
                  << " P566C6=" << primarySites.advanced << " P430=" << primarySites.ordinary
                  << " two_advanced_phases=2 nonzero_mixer_words=" << nonzero << '\n';
    }
    std::cout << "PASS complete Engine versus original call; entry=" << std::hex << entry
              << " live=" << live << " final_R3=" << input.r[3] << " final_R5=" << input.r[5]
              << std::dec << " mode=" << mode
              << " steps=" << steps << " stores=" << stores << " work_words=" << records.words
              << " exact_image_words=" << native->p.size() + native->x.size() + native->y.size() << '\n';
}
#endif
} // namespace

int main(int argc, char** argv) {
    try {
#ifdef VIRION_COMPILED_WORK_ENGINE
        const bool transition = argc == 10 && std::string_view(argv[9]) == "transition";
        const bool dualWavetable = argc == 10 && std::string_view(argv[9]) == "dual-wavetable";
        require(argc == 9 || transition || dualWavetable,
                "usage: check LOADER BINDINGS PRIMARY METADATA LFO ENVELOPE NOISE MATRIX [transition|dual-wavetable]");
#else
        constexpr bool dualWavetable = false;
        require(argc == 3, "usage: check LOADER_SEED SOURCE_BINDINGS");
#endif
        auto ref = std::make_unique<Reference>();
        ref->seed(argv[1]);
        std::ifstream resource(argv[2], std::ios::binary);
        const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(resource), {}};
        const auto bindings = ti2::source_bindings::Resources::parse(bytes.data(), bytes.size());
        require(bool(bindings), "invalid firmware bindings resource");
        prepareConstruction(*ref, dualWavetable ? 2 : 0, 2);
        ref->resetRegisters();
        construction::Registers registers;
        registers.m.fill(0xffffff);
        auto plan = std::make_unique<construction::Plan>();
        require(plan->initialize(0x6f900, 0x100000), "native Plan is unavailable");
        auto journal = std::make_unique<ti2::wave_cache::Writes>();
        ti2::program_code::Programs programs;
        const auto read = [&](construction::Space area, unsigned address) -> std::optional<int> {
            if (address >= 0xc0000) return {};
            return ref->get(area == construction::Space::x ? MemArea_X : MemArea_Y, address);
        };
        const auto writable = [](unsigned address) { return address < 0xc0000; };
        const auto result = construction::process(construction::Phase::control5513D, *bindings,
                                                  *plan, registers, programs, read,
                                                  writable, writable, *journal);
        require(bool(result), "native P5513D metadata prediction rejected");
        ref->call(0x5513d);
        ref->runTo(returnPc);
        const auto master = ref->bits(MemArea_X, masterCell);
        const auto length = ref->bits(MemArea_X, lengthCell);
        require(journal->latest(masterCell) == int(master) &&
                    journal->latest(lengthCell) == int(length),
                "independent P5513D root or size mismatch");
        for (unsigned i = 0; i < length; ++i)
            require(journal->latest(master + i) == ref->get(MemArea_X, master + i),
                    "independent P5513D compiled record mismatch");
        auto& manifest = plan->graphs[1];
        require(manifest.sourceCount == 2 && manifest.sources[0].model ==
                    (dualWavetable ? 2u : 0u) && manifest.sources[1].model == 2,
                "missing selected original source pair");
        qualifyPhysicalBinding(*ref, master, length);
#ifdef VIRION_COMPILED_WORK_ENGINE
        if (transition) {
            prepareVoiceVisit(*ref);
            beginOriginalTransition(*ref);
            compareEngineWork(*ref, *plan, {master, ref->bits(MemArea_X, liveCell), length},
                              argv + 3, 0x543d0);
            return 0;
        }
#endif
        beginOriginalTransition(*ref);
        ref->runTo(workBodyPc);
        const auto live = ref->bits(MemArea_X, liveCell);
        require(ref->reg(Reg_R3) == live, "P543D0 did not dispatch live graph");
        qualifyConstruction(*ref, manifest, master, live, length);
        std::cout << "PASS original P5513D -> P543D0 before P0F59: "
                  << "master=" << std::hex << master << " live=" << live
                  << " initial_R3=" << ref->reg(Reg_R3) << std::dec
                  << " length=" << length << " oscillator_invocations=" << manifest.sourceCount
                  << " copy_exact=" << length << std::endl;
        qualifyPrefix(*ref, manifest, live);
        if (!dualWavetable) qualifyRetainedSources(*ref, manifest, {master, live, length});
        prepareVoiceVisit(*ref, dualWavetable);
        ref->resetRegisters();
        ref->reg(Reg_R3, live);
        ref->reg(Reg_R7, 0x4a800);
        ref->call(workBodyPc);
#ifdef VIRION_COMPILED_WORK_ENGINE
        compareEngineWork(*ref, *plan, {master, live, length}, argv + 3, workBodyPc, dualWavetable);
#else
        compareOriginalMixerPath(*ref, manifest, {master, live, length});
        checkOriginalReturn(*ref);
#endif
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
