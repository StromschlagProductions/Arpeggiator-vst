#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ArpEngine.h"

class ArpeggiatorProcessor : public juce::AudioProcessor
{
public:
    ArpeggiatorProcessor();
    ~ArpeggiatorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Arpeggiator"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Schrittmuster (wird mit dem Projekt gespeichert, nicht automatisierbar)
    void setStepOn (int i, bool on) { if (valid (i)) stepOn[(size_t) i].store (on); }
    void setStepPitch (int i, int semitones) { if (valid (i)) stepPitch[(size_t) i].store (arp::clampInt (semitones, -24, 24)); }
    void setStepVelocity (int i, int velocity) { if (valid (i)) stepVelocity[(size_t) i].store (arp::clampInt (velocity, 1, 127)); }
    bool getStepOn (int i) const { return valid (i) && stepOn[(size_t) i].load(); }
    int getStepPitch (int i) const { return valid (i) ? stepPitch[(size_t) i].load() : 0; }
    int getStepVelocity (int i) const { return valid (i) ? stepVelocity[(size_t) i].load() : 100; }
    void resetPattern();

    // Anzeige
    int getCurrentStep() const { return currentStep.load(); }
    int getHeldNotes() const { return heldNotes.load(); }
    uint64_t getBlockCounter() const { return blockCounter.load(); }

    std::atomic<int> uiTheme { 0 }, uiWidth { 760 }, uiHeight { 560 };

private:
    static bool valid (int i) { return i >= 0 && i < arp::kMaxSteps; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void readParams (arp::Params&) const;
    void emit (const arp::Event*, int count, juce::MidiBuffer&, int offset) const;

    arp::Engine engine;
    std::array<arp::Event, arp::kMaxEvents> events {};
    double sampleRate = 48000;
    double freePpq = 0;
    bool lastWasHost = false;
    juce::MidiBuffer outputMidi;
    std::atomic<bool> resetPending { false };

    std::array<std::atomic<bool>, arp::kMaxSteps> stepOn;
    std::array<std::atomic<int>, arp::kMaxSteps> stepPitch, stepVelocity;
    std::atomic<int> currentStep { -1 }, heldNotes { 0 };
    std::atomic<uint64_t> blockCounter { 0 };

    std::atomic<float>* pRate = nullptr;
    std::atomic<float>* pTempo = nullptr;
    std::atomic<float>* pDirection = nullptr;
    std::atomic<float>* pOctaves = nullptr;
    std::atomic<float>* pGate = nullptr;
    std::atomic<float>* pSwing = nullptr;
    std::atomic<float>* pSteps = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpeggiatorProcessor)
};
