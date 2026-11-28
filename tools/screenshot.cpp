// Rendert die echten JUCE-Oberflächen-Komponenten; keine nachträgliche Bildbearbeitung. Argument: Zielordner.
#include "PluginProcessor.h"
#include <iostream>

class Capture final : private juce::Timer
{
public:
    explicit Capture (juce::File destination) : output (std::move (destination))
    {
        output.createDirectory();
        parameter ("rate", (float) arp::kDefaultRate);
        parameter ("direction", 2.0f);          // Auf/Ab
        parameter ("octaves", 1.0f);            // 2 Oktaven
        parameter ("gate", 70.0f);
        parameter ("swing", 25.0f);
        parameter ("steps", 12.0f);
        const int pitches[] = { 0, 0, 7, 0, 12, 0, 5, 0, -5, 0, 7, 12 };
        const int vels[] = { 118, 70, 96, 54, 110, 64, 92, 48, 100, 76, 122, 84 };
        for (int i = 0; i < 12; ++i) { processor.setStepPitch (i, pitches[i]); processor.setStepVelocity (i, vels[i]); }
        processor.setStepOn (3, false);
        processor.setStepOn (7, false);
        processor.prepareToPlay (48000, 512);
        // zwei gehaltene Töne und ein Stück Wiedergabe, damit der aktuelle Schritt leuchtet
        juce::MidiBuffer in;
        in.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        in.addEvent (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 100), 0);
        for (int n = 0; n < 28; ++n)
        {
            juce::AudioBuffer<float> audio (2, 512);
            juce::MidiBuffer midi;
            if (n == 0) midi = in;
            processor.processBlock (audio, midi);
        }
        startTimer (100);
    }
    int result = 0;
private:
    void parameter (const char* id, float value)
    {
        auto* p = processor.apvts.getParameter (id);
        if (p != nullptr) p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
    void timerCallback() override
    {
        if (index >= 2)
        {
            auto* manifest = new juce::DynamicObject();
            manifest->setProperty ("version", PLUGIN_VERSION_TEXT);
            manifest->setProperty ("images", images);
            const juce::var data (manifest);
            if (! output.getChildFile ("screenshots.json").replaceWithText (juce::JSON::toString (data)))
            { fail ("Could not write screenshot manifest"); return; }
            stopTimer(); juce::MessageManager::getInstance()->stopDispatchLoop(); return;
        }
        if (! editor)
        {
            juce::MemoryBlock state;
            processor.getStateInformation (state);
            auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            if (! xml) { fail ("Invalid processor state"); return; }
            xml->setAttribute ("theme", index);
            xml->setAttribute ("uiW", 760); xml->setAttribute ("uiH", 560);
            juce::AudioProcessor::copyXmlToBinary (*xml, state);
            processor.setStateInformation (state.getData(), (int) state.getSize());
            editor.reset (processor.createEditor());
            editor->setSize (760, 560); editor->setVisible (true);
            return;   // Anhänge und Timer sich auf der echten Message-Loop setzen lassen
        }
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        auto file = output.getChildFile (index == 0 ? "oberflaeche-dunkel.png" : "oberflaeche-hell.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
        { fail ("Could not write screenshot"); return; }
        std::cout << file.getFullPathName() << std::endl;
        images.add (file.getFileName());
        editor.reset(); ++index;
    }
    void fail (const char* reason)
    {
        std::cerr << reason << std::endl; result = 1; stopTimer();
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }
    ArpeggiatorProcessor processor;
    juce::File output;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::Array<juce::var> images;
    int index = 0;
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialise;
    if (argc != 2) { std::cerr << "Usage: Screenshot <output-directory>" << std::endl; return 1; }
    Capture capture (juce::File (juce::String::fromUTF8 (argv[1])));
    juce::MessageManager::getInstance()->runDispatchLoop();
    return capture.result;
}
