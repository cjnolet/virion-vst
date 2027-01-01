#include "virion/ti2_canonical_board_prelude.hpp"
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>

namespace board = virion::ti2::canonical_board_prelude;
namespace audio = board::audio;
namespace hdi = board::hdi;
namespace dma = board::dma;
namespace irq = board::irq;
namespace timers = board::timers;

namespace {
constexpr std::uint64_t boundary = 200;
constexpr std::uint64_t audioStart = boundary - 4;
constexpr unsigned dmaControl = 0xffffec;
constexpr unsigned timerControl = 0xffff8f;
const audio::clock::Counters counters{boundary, boundary, true, false};
const irq::Context context{boundary, {0, 3, irq::Processing::ordinary, false}, true, true};

enum class HostPath { idle, receive, transmit };

template<std::size_t Capacity>
board::State<Capacity> prepare(HostPath path, std::uint64_t lastReceive = 0) {
    board::State<Capacity> state;
    audio::port::DMA dmaControls;
    dmaControls.prepared = true;
    for (unsigned i = 0; i < 2; ++i) {
        auto& port = state.audio.ports[i];
        assert(port.prepareActualReset(i ? audio::port::Bank::y : audio::port::Bank::x,
                                       false, true, true) == audio::port::Status::applied);
        assert(port.writeTCR(-4194303, false, dmaControls, {true, true}).status == audio::port::Status::applied);
        assert(port.writeRCR(1).status == audio::port::Status::applied);
    }
    // The shared low-clock ESAI/DAX fixture reaches one frame at the same
    // synthetic retired-instruction boundary as HDI and the timer requests.
    audio::clock::Snapshot clock;
    clock.prepared = clock.phaseKnown = clock.ratioKnown = clock.enabled = true;
    clock.pctl = 0xf02000;
    clock.externalHz = 12288000;
    clock.samplerate = 24000;
    clock.speedPercent = 100;
    clock.interfaceCount = 2;
    clock.instructionsPerCycle = 32768;
    for (auto& interface : clock.interfaces) interface.transmit = interface.receive = true;
    assert(state.audio.serialClock.prepareActualRestart(clock, {audioStart, audioStart, true, false}) == audio::clock::Status::ready);
    assert(state.audio.serialClock.snapshot().period == 4);

    audio::digital::Snapshot digital;
    digital.control = 9;
    digital.coreHz = 192000;
    digital.aciHz = 12288000;
    digital.period = 4;
    digital.lastFrameClock = audioStart;
    digital.portDirection = digital.portControl = 1;
    digital.pinsEnabled = digital.callbackAttached = digital.framePending = true;
    digital.channelA = 123;
    digital.channelB = -456;
    digital.prepared = digital.clockKnown = digital.phaseKnown = true;
    assert(state.audio.dax.prepareActual(digital, audioStart) == audio::digital::Status::applied);
    assert(state.audio.interrupts.prepareActual(context, nullptr, 0, true) == irq::Status::ready);

    hdi::Snapshot host;
    host.prepared = true;
    host.status = 2;
    host.portControl = 0x40;
    host.lastReceiveAt = lastReceive;
    const hdi::Word word = 0x543210;
    const auto receiveCount = path == HostPath::receive ? 1u : 0u;
    assert(state.host.prepareActual(host, &word, receiveCount, nullptr, 0) == hdi::Status::applied);
    if (path != HostPath::idle) {
        const auto enable = path == HostPath::receive ? 1 : 2;
        assert(state.host.write(hdi::Space::x, hdi::hcr, enable, audioStart).status == hdi::Status::applied);
    }
    assert(state.dma0.prepareActualDisabled(0, 0, 0, 0, false));
    assert(state.dmaClock.reset(audioStart));
    return state;
}

void enableTimers(std::optional<timers::Owner>& timer, unsigned interval = 4) {
    timer.emplace();
    assert(timer->prepareCold(interval) == timers::Status::applied);
    assert(timer->service(audioStart));
    for (unsigned i = 0; i < 3; ++i) {
        const auto control = timerControl - 4 * i;
        assert(timer->write(control - 1, 0xfffffe, audioStart) == timers::Status::applied);
        assert(timer->write(control - 2, 0xffffff, audioStart) == timers::Status::applied);
        assert(timer->write(control, 0x1277, audioStart) == timers::Status::applied);
    }
}

template<std::size_t Capacity, class Writes>
void armDma(board::State<Capacity>& state, Writes& writes, std::uint64_t completesAt) {
    assert(state.dmaClock.reset(completesAt - 8));
    assert(writes.stage(0xffffef, 0x4d));
    assert(writes.stage(0xffffee, 0x80000));
    assert(writes.stage(0xffffed, 3));
    const auto control = dma::Word(dsp_lab::sign_extend(0xd802c1, 24));
    assert(writes.stage(dmaControl, control));
    const auto read = [](dma::Space space, unsigned address) -> std::optional<dma::Word> {
        if (space == dma::Space::y && address == 0x4d) return 0x123456;
        return {};
    };
    assert(dma::arm(state.dma0, state.dmaClock, read, writes) == dma::TransferStatus::applied);
    assert(writes.size() == 9 && state.dma0.completionAt == completesAt);
}

template<std::size_t Capacity>
audio::Input inputs(const board::State<Capacity>& state, const audio::port::RxFrame& frame) {
    audio::Input input;
    input.serialInput.dma.prepared = true;
    input.serialInput.dma.control[0] = state.dma0.control;
    input.serialInput.receive = {&frame, &frame};
    input.serialInput.output = {audio::port::OutputCapacity{true, true}, audio::port::OutputCapacity{true, true}};
    input.digitalOutput = {true, true};
    return input;
}

template<std::size_t Capacity, class Writes>
board::Result checkService(board::State<Capacity>& state, const audio::Input& input, Writes& writes,
                           std::optional<unsigned> externalDelay = {}) {
    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    const auto result = board::service(state, counters, context, input, writes, externalDelay);
    allocation_probe::trackAllocations = false;
    assert(allocation_probe::allocations == 0);
    return result;
}

template<std::size_t Capacity, class Writes>
void assertRolledBack(const board::State<Capacity>& state, const Writes& writes, HostPath path) {
    assert(state.audio.serialClock.snapshot().lastClock == audioStart);
    assert(state.audio.dax.snapshot().lastFrameClock == audioStart && state.audio.dax.snapshot().framePending);
    for (const auto& port : state.audio.ports) assert(port.snapshot().txFrames == 0 && port.snapshot().rxFrames == 0);
    assert(state.audio.interrupts.pendingCount() == 0);
    assert(!state.host.snapshot().waitingForReceive && state.host.snapshot().lastReceiveAt == 0);
    assert(state.host.rxCount() == (path == HostPath::receive ? 1u : 0u));
    assert(state.host.snapshot().pendingTransmit == (path == HostPath::transmit ? 1u : 0u));
    assert(state.timer && state.timer->snapshot().lastUpdate == audioStart);
    for (const auto& timer : state.timer->snapshot().timers) assert(timer.count == 0xfffffe && timer.control == 0x277);
    assert(state.dma0.active && !state.dma0.interruptPending);
    assert(state.dmaClock.now() == boundary - 8 && state.dmaClock.size() == 1 && state.dmaClock.next()->at == boundary);
    assert(writes.size() == 9 && writes.latest(dmaControl) == state.dma0.control);
}

void checkSimultaneous(HostPath path, const audio::port::RxFrame& frame) {
    auto state = prepare<16>(path);
    enableTimers(state.timer);
    dsp_lab::runtime::FixedWriteJournal<dma::Word, unsigned, 9> fullJournal;
    armDma(state, fullJournal, boundary);
    const auto input = inputs(state, frame);
    const auto rejected = checkService(state, input, fullJournal);
    assert(rejected.status == board::Status::capacity && !rejected.dmaCompleted);
    assertRolledBack(state, fullJournal, path);

    dsp_lab::runtime::FixedWriteJournal<dma::Word, unsigned, 16> writes;
    for (std::size_t i = 0; i < fullJournal.size(); ++i) {
        const auto& entry = *fullJournal.at(i);
        assert(writes.stage(entry.address, entry.value));
    }
    const auto result = checkService(state, input, writes);
    assert(result && result.nextVisitAt == boundary && result.dmaCompleted);
    assert(result.audio.audioDelayInstructions == 4 && result.audio.serialResult.publicationCount == 4);
    assert(result.audio.digitalResult.published && result.audio.digitalResult.output.a == 123 && result.audio.digitalResult.output.b == -456);
    const auto hostVector = path == HostPath::receive ? hdi::rxVector : hdi::txVector;
    assert(result.host.vector == hostVector);
    assert(state.host.snapshot().waitingForReceive == (path == HostPath::receive));
    assert(state.host.snapshot().pendingTransmit == 0);
    assert(result.timer && result.timer->delayInstructions == 4 && result.timer->eventCount == 6);
    assert(state.timer->snapshot().lastUpdate == boundary);
    assert(!state.dma0.active && state.dma0.interruptPending && state.dmaClock.now() == boundary && !state.dmaClock.size());
    assert(writes.size() == 10 && writes.latest(dmaControl) == 0x5802c1);
    constexpr std::size_t requestCount = 13;
    const std::array<unsigned, requestCount> order{{0x3e, 0x38, 0x7e, 0x78, 0x2e, hostVector,
                                                   0x56, 0x54, 0x5a, 0x58, 0x5e, 0x5c, 0x18}};
    assert(state.audio.interrupts.pendingCount() == order.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto pending = state.audio.interrupts.pendingAt(i);
        assert(pending && pending->vector == order[i] && pending->eligibleAt == boundary + 1);
    }

    auto unmasked = context;
    unmasked.instructions += 1;
    unmasked.mode.mask = 0;
    const auto nextCounters = audio::clock::Counters{boundary + 1, boundary + 1, true, false};
    const auto next = board::service(state, nextCounters, unmasked, inputs(state, frame), writes);
    assert(next.status == board::Status::notScheduled);
    assert(next.audio.serialResult.decision.status == irq::Status::admit);
    assert(next.audio.serialResult.decision.vector == order.front());
    assert(state.audio.interrupts.pendingCount() == order.size() && writes.size() == 10);
    assert(state.timer->snapshot().lastUpdate == boundary && state.dmaClock.now() == boundary);
}

void checkDeadlines(const audio::port::RxFrame& frame) {
    dma::Journal writes;
    auto laterDma = prepare<16>(HostPath::idle);
    armDma(laterDma, writes, boundary + 2);
    auto externalWins = laterDma;
    auto externalJournal = writes;
    const auto dmaResult = checkService(laterDma, inputs(laterDma, frame), writes);
    assert(dmaResult && dmaResult.nextVisitAt == boundary + 2 && !dmaResult.dmaCompleted && !dmaResult.timer);
    assert(laterDma.dma0.active && writes.size() == 9);
    const auto externalResult = checkService(externalWins, inputs(externalWins, frame), externalJournal, 1);
    assert(externalResult && externalResult.nextVisitAt == boundary + 1 && !externalResult.dmaCompleted);

    auto earlyReceive = prepare<16>(HostPath::receive, 1);
    writes.clear();
    const auto hdiResult = checkService(earlyReceive, inputs(earlyReceive, frame), writes);
    assert(hdiResult && hdiResult.nextVisitAt == boundary + 1 && !hdiResult.host.vector);
    assert(!earlyReceive.host.snapshot().waitingForReceive && earlyReceive.host.rxCount() == 1);

    auto timerWins = prepare<16>(HostPath::idle);
    enableTimers(timerWins.timer, 2);
    const auto timerResult = checkService(timerWins, inputs(timerWins, frame), writes);
    assert(timerResult && timerResult.nextVisitAt == boundary && !timerResult.dmaCompleted);
    assert(timerResult.timer && timerResult.timer->eventCount == 6 && timerResult.timer->delayInstructions == 0);
}

void checkUnsupportedAndCapacity(const audio::port::RxFrame& frame) {
    auto state = prepare<12>(HostPath::transmit);
    enableTimers(state.timer);
    dma::Journal writes;
    armDma(state, writes, boundary);
    auto input = inputs(state, frame);
    input.serialInput.dma.control[1] = dma::Word(dsp_lab::sign_extend(0x800000, 24));
    assert(checkService(state, input, writes).status == board::Status::dma);
    assertRolledBack(state, writes, HostPath::transmit);
    input.serialInput.dma.control[1] = 0;
    assert(checkService(state, input, writes).status == board::Status::capacity);
    assertRolledBack(state, writes, HostPath::transmit);
}
} // namespace

int main() {
    audio::port::RxFrame frame;
    frame.count = frame.known = 1;
    frame.slots[0] = {1, 2, 3, 4};
    checkSimultaneous(HostPath::receive, frame);
    checkSimultaneous(HostPath::transmit, frame);
    checkDeadlines(frame);
    checkUnsupportedAndCapacity(frame);
    std::cout << "PASS stock TI2 board prelude order, deadline minima, late rollback and retry, and zero allocations\n";
}
