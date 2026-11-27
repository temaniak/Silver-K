#include "commandAudioDevice.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace novation::controller::command;

namespace {
constexpr auto Frames = CommandAudioDevice::MaximumHostBlock;
constexpr double SampleRate = 48000;

struct WorkerState {
    std::atomic<bool> hold{false}, parked{false};
    std::array<uint8_t, 6> midi{};
    size_t midiSize = 0;
};

class Echo final : public CommandAudioEngine {
public:
    explicit Echo(WorkerState& state) : state_(state) {}
    double nativeRate() const noexcept override { return SampleRate; }
    std::array<int32_t, 4> render(int32_t adc) override {
        if (state_.hold.load()) {
            state_.parked.store(true);
            while (state_.hold.load())
                std::this_thread::yield();
        }
        return {adc, 0, 0, 0};
    }
    bool enqueueMidiByte(uint8_t byte) override {
        if (state_.midiSize == state_.midi.size()) return false;
        state_.midi[state_.midiSize++] = byte;
        return true;
    }
    bool enqueueControl(const ControllerEvent&) override { return true; }
    bool enqueueHostPosition(novation::controller::MusicalClock::Position) override { return true; }
    void setMidiSink(CommandMidiSink) noexcept override {}
    NativeEditorState editorState() const override { return {}; }
    bool checkpointReady() const noexcept override { return true; }
    std::vector<uint8_t> saveState() const override { return {1}; }
    void stop() override {}
private:
    WorkerState& state_;
};

class Device final : public CommandAudioDevice {
public:
    explicit Device(WorkerState& state)
        : CommandAudioDevice({SampleRate, Frames, 0}, [&](Format) { return std::make_unique<Echo>(state); }) {}
};

template<class Predicate> bool waitFor(Predicate ready) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!ready() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::yield();
    return ready();
}

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
}

int main() try {
    WorkerState worker;
    Device device(worker);
    std::array<float, Frames> input, output;
    input.fill(0.25f);
    using MidiBytes = std::array<uint8_t, 3>;
    constexpr MidiBytes noteOn{0x90, 60, 100}, noteOff{0x80, 60, 0};
    const auto block = [&](bool hasInput, bool offline = false, const MidiBytes* bytes = nullptr) {
        CommandAudioDevice::MidiInput midi{&bytes, [](void* context, CommandAudioDevice::MidiEvent& event) noexcept {
            const auto*& next = *static_cast<const MidiBytes**>(context);
            if (!next) return false;
            event = {0, next->data(), next->size()};
            next = nullptr;
            return true;
        }};
        device.process({{output.data(), nullptr, nullptr, nullptr}, hasInput ? input.data() : nullptr,
                        nullptr, Frames, {}, offline}, midi);
    };

    // Freeze the consumer after it has taken the first input frame. Two
    // blocks fit and the third provably exceeds the existing queue capacity.
    worker.hold.store(true);
    block(true);
    const bool parked = waitFor([&] { return worker.parked.load(); });
    if (parked) {
        block(true);
        block(true, false, &noteOn);
        block(false, false, &noteOff);
    }
    worker.hold.store(false);
    require(parked, "Could not hold the audio worker");
    require(device.error() == CommandAudioDevice::Error::None, "ADC overrun stopped the audio worker");
    require(device.metrics().inputOverflows == 1, "Did not account for exactly one lost input block");
    require(waitFor([&] { return device.metrics().renderedFrames >= 5 * Frames; }), "Audio worker did not catch up");
    require(worker.midiSize == worker.midi.size() && worker.midi == std::array<uint8_t, 6>{0x90, 60, 100, 0x80, 60, 0},
            "MIDI was lost or reordered across the overrun");

    input.fill(-0.25f);
    block(true, true);
    block(false, true);
    require(std::abs(output[Frames / 2] + 0.25f) < 1e-5f, "External input did not resume at its expected time");
    block(false, true);
    require(std::abs(output[Frames / 2]) < 1e-5f, "Unconnected input did not render as silence");
    require(device.error() == CommandAudioDevice::Error::None && device.metrics().inputOverflows == 1,
            "Audio recovery changed the overrun count or failed");
    std::cout << "PASS: ADC overflow preserves MIDI order, resumption, and unconnected input silence\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
