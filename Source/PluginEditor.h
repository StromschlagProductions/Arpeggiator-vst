#pragma once
#include "PluginProcessor.h"

// Onboard-Hilfe: formatierter Text (Überschriften fett in Akzentfarbe), scrollbar in einem Viewport
class HelpView : public juce::Component
{
public:
    void setAttributed (const juce::AttributedString& s) { text = s; relayout(); }
    void setWidth (int w) { if (w != laidOutW) { laidOutW = w; relayout(); } }
    void paint (juce::Graphics& g) override { tl.draw (g, getLocalBounds().toFloat().reduced (14.0f, 10.0f)); }
private:
    void relayout()
    {
        const int w = juce::jmax (120, laidOutW);
        tl.createLayout (text, (float) (w - 28));
        setSize (w, (int) std::ceil (tl.getHeight()) + 24);
        repaint();
    }
    juce::AttributedString text;
    juce::TextLayout tl;
    int laidOutW = 0;
};

class HelpPanel : public juce::Viewport
{
public:
    juce::Colour fill, edge;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (fill);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    }
};

// Die 16 Schritte: Nummer (Klick = Pause/Ton), Velocity-Balken, Tonhöhen-Balken (Halbtöne zur gespielten Note)
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (ArpeggiatorProcessor& p) : processor (p) {}
    void colours (juce::Colour background, juce::Colour foreground, juce::Colour muted, juce::Colour highlight, juce::Colour border)
    { bg = background; text = foreground; dim = muted; accent = highlight; line = border; repaint(); }
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void setVisibleSteps (int n) { visibleSteps = juce::jlimit (1, arp::kMaxSteps, n); repaint(); }
    int getVisibleSteps() const { return visibleSteps; }

    static constexpr float kLabelW = 56.0f, kHeaderH = 24.0f, kVelTop = 32.0f, kVelH = 100.0f, kPitchTop = 146.0f, kPitchH = 100.0f;
    static constexpr float kValueH = 18.0f;   // oberer Bereich jeder Leiste mit dem Zahlenwert (Doppelklick = Eingabe)

private:
    enum class Area { none, header, velocity, pitch };
    int cellAt (float x) const;
    Area areaAt (float y) const;
    bool onValueLabel (Area area, float y) const;
    void apply (const juce::MouseEvent&);
    void openEntry (int step, Area area);
    void closeEntry (bool commit);
    float cellWidth() const { return (float) (getWidth() - kLabelW) / (float) visibleSteps; }
    int visibleSteps = 16;

    ArpeggiatorProcessor& processor;
    juce::Colour bg, text, dim, accent, line;
    Area dragArea = Area::none;
    bool dragOn = true;
    int shownStep = -2, shownHeld = -1;
    std::unique_ptr<juce::TextEditor> entry;
    int entryStep = -1;
    Area entryArea = Area::none;
    bool closing = false;
};

class ArpeggiatorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ArpeggiatorEditor (ArpeggiatorProcessor&);
    ~ArpeggiatorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider slider; juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box; juce::Label label;
        std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
    };
    struct Theme { juce::Colour bg, panel, accent, text, dim, line; bool dark; };

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text);
    void setupChoice (Choice&, const juce::String& paramId, const juce::String& text);
    void applyTheme();
    void timerCallback() override;
    void updateStatus();
    static Theme darkTheme();
    static Theme lightTheme();

    static constexpr int kBaseW = 760, kBaseH = 560;

    ArpeggiatorProcessor& processor;
    juce::LookAndFeel_V4 look;
    juce::Component content;      // feste Fläche 760 x 560, wird skaliert
    float uiScale = 1.0f;
    Theme theme;
    bool sizeReady = false;
    juce::Image logo;

    Choice rate, tempo, direction, octaves;
    Knob gate, swing, steps;
    StepGrid grid { processor };
    juce::Label status, hint;

    juce::TextButton themeButton, helpButton, resetButton, viewButton;
    HelpPanel helpScroll;
    HelpView helpText;
    juce::TooltipWindow tooltipWindow { this, 400 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpeggiatorEditor)
};
