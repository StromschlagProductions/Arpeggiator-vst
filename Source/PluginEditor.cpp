#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
}

// Farben wie bei den anderen Stromschlag-Audio-Plugins (Schiefer-Grün + Orange)
ArpeggiatorEditor::Theme ArpeggiatorEditor::darkTheme()
{
    return { juce::Colour (0xff182326), juce::Colour (0xff233539), juce::Colour (0xfff5781a),
             juce::Colour (0xffe8ecec), juce::Colour (0xff8fa1a5), juce::Colour (0xff35494e), true };
}
ArpeggiatorEditor::Theme ArpeggiatorEditor::lightTheme()
{
    return { juce::Colour (0xffd5dbda), juce::Colour (0xffe8eae9), juce::Colour (0xfff5781a),
             juce::Colour (0xff233539), juce::Colour (0xff5d6e72), juce::Colour (0xffb5bfbe), false };
}

static juce::AttributedString buildHelp (juce::Colour text, juce::Colour accent, juce::Colour dim)
{
    juce::AttributedString s;
    s.setWordWrap (juce::AttributedString::byWord);
    auto head = [&] (const char* t) { s.append (u8 (t) + "\n", juce::Font (juce::FontOptions (14, juce::Font::bold)), accent); };
    auto body = [&] (const char* t) { s.append (u8 (t) + "\n\n", juce::Font (juce::FontOptions (13)), text); };
    head ("ARPEGGIATOR – Hilfe");
    body ("Der Arpeggiator nimmt gehaltene Tasten entgegen und spielt sie als Folge einzelner Noten im Takt des Projekts. Er erzeugt selbst keinen Klang, sondern MIDI: Die Noten gehen an eine andere Instrumentenspur. Eingehende Noten werden nicht durchgereicht.");
    head ("EINRICHTUNG");
    body ("Den Arpeggiator als Instrument laden, Tasten auf dieser Spur spielen oder aufnehmen und den MIDI-Ausgang des Plugins als Eingang der Spur mit dem eigentlichen Klangerzeuger wählen. Wie das in der eigenen DAW heißt, steht in der README.");
    head ("RASTER UND TEMPO");
    body ("Raster: Länge eines Schritts von 1/1 bis 1/32, dazu punktierte Werte (.) und Triolen (T). Tempo: Normal, Doppelt (doppelt so schnell) oder Halb (halb so schnell). Läuft das Projekt nicht, spielt der Arpeggiator im eingestellten Tempo des Hosts weiter.");
    head ("RICHTUNG UND OKTAVEN");
    body ("Auf, Ab, Auf/Ab, Ab/Auf, Zufall oder Reihenfolge (so, wie die Tasten gedrückt wurden). Oktaven erweitert das Muster um bis zu drei Oktaven nach oben.");
    head ("GATE UND SWING");
    body ("Gate: wie lang jede Note im Verhältnis zum Schritt klingt. Swing: verzögert jeden zweiten Schritt.");
    head ("SCHRITT-EDITOR");
    body ("Schritte: wie viele der bis zu 32 Schritte das Muster durchläuft (Voreinstellung 16; jede Zahl von 1 bis 32 ist möglich, etwa 20 für 5/4 oder 24 für 6/4 bei Sechzehnteln). Pro Schritt gibt es die Velocity (obere Reihe) und die Tonhöhe in Halbtönen zur gespielten Note (untere Reihe, −24 bis +24). Ziehen mit der Maus setzt den Wert, auch quer über mehrere Schritte. Doppelklick auf die Zahl öffnet die direkte Eingabe: Zahl tippen, Enter übernimmt, Escape verwirft. Doppelklick auf die Leiste sonst setzt den Schritt zurück. Ein Klick auf die Nummer schaltet den Schritt auf Pause oder wieder ein. „Muster zurücksetzen“ stellt alle Schritte auf den Anfang.");
    head ("BEDIENUNG");
    body ("Doppelklick oder Strg-Klick setzt einen Regler zurück. Zahlenwerte können direkt eingegeben werden. Dunkel/Hell wechselt das Aussehen; die Fenstergröße lässt sich ziehen und wird im Projekt gespeichert.");
    s.append (u8 ("Stromschlag Audio"), juce::Font (juce::FontOptions (12)), dim);
    return s;
}

ArpeggiatorEditor::ArpeggiatorEditor (ArpeggiatorProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    addAndMakeVisible (content);
    setResizable (true, true);
    setResizeLimits (kBaseW / 2, kBaseH / 2, kBaseW * 3, kBaseH * 3);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);

    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    theme = processor.uiTheme.load() == 1 ? lightTheme() : darkTheme();
    setLookAndFeel (&look);

    setupChoice (rate, "rate", "RASTER");
    setupChoice (tempo, "tempo", "TEMPO");
    setupChoice (direction, "direction", "RICHTUNG");
    setupChoice (octaves, "octaves", "OKTAVEN");
    setupKnob (gate, "gate", "GATE");
    setupKnob (swing, "swing", "SWING");
    setupKnob (steps, "steps", "SCHRITTE");

    rate.box.setTooltip (u8 ("Länge eines Schritts. T = Triole, Punkt = punktiert."));
    tempo.box.setTooltip (u8 ("Normal, doppelt so schnell oder halb so schnell."));
    direction.box.setTooltip (u8 ("In welcher Reihenfolge die gehaltenen Töne gespielt werden."));
    octaves.box.setTooltip (u8 ("Das Muster wird um bis zu drei Oktaven nach oben erweitert."));
    gate.slider.setTooltip (u8 ("Notenlänge im Verhältnis zum Schritt."));
    swing.slider.setTooltip (u8 ("Verzögert jeden zweiten Schritt."));
    steps.slider.setTooltip (u8 ("Anzahl der Schritte, die das Muster durchläuft."));

    content.addAndMakeVisible (grid);
    for (auto* l : { &status, &hint })
    {
        l->setFont (juce::FontOptions (11.5f));
        content.addAndMakeVisible (*l);
    }
    status.setJustificationType (juce::Justification::centredRight);
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setText (u8 ("Ziehen setzt Werte · Doppelklick auf eine Zahl: direkte Eingabe · Klick auf die Nummer: Pause/Ton"),
                  juce::dontSendNotification);

    themeButton.onClick = [this]
    {
        theme = theme.dark ? lightTheme() : darkTheme();
        processor.uiTheme.store (theme.dark ? 0 : 1);
        applyTheme();
    };
    content.addAndMakeVisible (themeButton);

    helpButton.setButtonText ("?");
    helpButton.setTooltip (u8 ("Hilfe: was machen die Regler?"));
    helpButton.onClick = [this] { helpScroll.setVisible (! helpScroll.isVisible()); };
    content.addAndMakeVisible (helpButton);

    resetButton.setButtonText (u8 ("Muster zurücksetzen"));
    resetButton.setTooltip (u8 ("Alle Schritte: Ton an, Tonhöhe 0, Velocity 100."));
    resetButton.onClick = [this] { processor.resetPattern(); grid.repaint(); };
    content.addAndMakeVisible (resetButton);

    viewButton.onClick = [this]
    {
        grid.setVisibleSteps (grid.getVisibleSteps() == 16 ? arp::kMaxSteps : 16);
        viewButton.setButtonText (grid.getVisibleSteps() == 16 ? u8 ("Ansicht: 16 Schritte") : u8 ("Ansicht: 32 Schritte"));
        resized();
    };
    viewButton.setButtonText (u8 ("Ansicht: 16 Schritte"));
    viewButton.setTooltip (u8 ("Zwischen 16 und 32 sichtbaren Schritten umschalten. Die Schrittzahl selbst stellt der Regler SCHRITTE ein."));
    content.addAndMakeVisible (viewButton);
    if (processor.apvts.getRawParameterValue ("steps")->load() > 16.5f)
    {
        grid.setVisibleSteps (arp::kMaxSteps);
        viewButton.setButtonText (u8 ("Ansicht: 32 Schritte"));
    }

    helpScroll.setViewedComponent (&helpText, false);
    helpScroll.setScrollBarsShown (true, false);
    helpScroll.setVisible (false);
    content.addChildComponent (helpScroll);

    applyTheme();
    updateStatus();
    startTimerHz (30);

    const int restoredW = juce::jlimit (kBaseW / 2, kBaseW * 3, processor.uiWidth.load());
    setSize (restoredW, juce::roundToInt ((float) restoredW * (float) kBaseH / (float) kBaseW));
    sizeReady = true;
}

ArpeggiatorEditor::~ArpeggiatorEditor() { setLookAndFeel (nullptr); }

void ArpeggiatorEditor::timerCallback()
{
    grid.refresh();
    updateStatus();
}

void ArpeggiatorEditor::updateStatus()
{
    const int held = processor.getHeldNotes();
    status.setText (held == 0 ? u8 ("Keine Taste gehalten") : juce::String (held) + (held == 1 ? u8 (" Ton gehalten") : u8 (" Töne gehalten")),
                    juce::dontSendNotification);
}

void ArpeggiatorEditor::applyTheme()
{
    grid.colours (theme.panel, theme.text, theme.dim, theme.accent, theme.line);
    look.setColour (juce::Slider::thumbColourId, theme.accent);
    look.setColour (juce::Slider::rotarySliderFillColourId, theme.accent);
    look.setColour (juce::Slider::rotarySliderOutlineColourId, theme.line);
    look.setColour (juce::Slider::trackColourId, theme.accent.withAlpha (0.75f));
    look.setColour (juce::Slider::backgroundColourId, theme.line);
    look.setColour (juce::Slider::textBoxTextColourId, theme.text);
    look.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    look.setColour (juce::PopupMenu::backgroundColourId, theme.panel);
    look.setColour (juce::PopupMenu::textColourId, theme.text);
    look.setColour (juce::PopupMenu::highlightedBackgroundColourId, theme.accent);
    look.setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    look.setColour (juce::ComboBox::backgroundColourId, theme.dark ? theme.bg : theme.panel);
    look.setColour (juce::ComboBox::textColourId, theme.text);
    look.setColour (juce::ComboBox::outlineColourId, theme.line);
    look.setColour (juce::ComboBox::arrowColourId, theme.accent);
    look.setColour (juce::Label::textColourId, theme.text);
    look.setColour (juce::TextButton::buttonColourId, theme.dark ? theme.panel : theme.bg);
    look.setColour (juce::TextButton::textColourOffId, theme.text);

    for (auto* l : { &rate.label, &tempo.label, &direction.label, &octaves.label, &gate.label, &swing.label, &steps.label,
                     &status, &hint })
        l->setColour (juce::Label::textColourId, theme.dim);
    themeButton.setButtonText (theme.dark ? "Dunkel" : "Hell");
    helpText.setAttributed (buildHelp (theme.text, theme.accent, theme.dim));
    helpScroll.fill = theme.panel;
    helpScroll.edge = theme.line;
    sendLookAndFeelChange();
    repaint();
}

void ArpeggiatorEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    k.slider.setMouseDragSensitivity (180);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    content.addAndMakeVisible (k.slider);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<APVTS::SliderAttachment> (processor.apvts, paramId, k.slider);
}

void ArpeggiatorEditor::setupChoice (Choice& c, const juce::String& paramId, const juce::String& text)
{
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    c.box.setJustificationType (juce::Justification::centredLeft);
    content.addAndMakeVisible (c.box);
    c.label.setText (text, juce::dontSendNotification);
    c.label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    content.addAndMakeVisible (c.label);
    c.attachment = std::make_unique<APVTS::ComboBoxAttachment> (processor.apvts, paramId, c.box);
}

void ArpeggiatorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme.bg);
    g.addTransform (juce::AffineTransform::scale (uiScale));
    const int W = kBaseW;

    g.setColour (theme.panel);
    g.fillRect (0, 0, W, 64);
    g.setColour (theme.line);
    g.fillRect (0, 63, W, 1);
    g.setColour (theme.accent);
    g.fillRect (0, 0, 5, 64);

    if (logo.isValid())
    {
        g.setColour (theme.text);   // Logo ist eine Tinten-Maske und wird in der Textfarbe gezeichnet
        g.drawImage (logo, juce::Rectangle<float> (14.0f, 4.0f, 56.0f, 56.0f), juce::RectanglePlacement::centred, true);
    }

    g.setColour (theme.text);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("ARPEGGIATOR", 80, 8, 200, 30, juce::Justification::centredLeft);
    g.setColour (theme.accent);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("MIDI-ARPEGGIO MIT SCHRITT-EDITOR", 286, 15, 290, 22, juce::Justification::centredLeft);
    g.setColour (theme.dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (u8 ("STROMSCHLAG AUDIO  \xc2\xb7  v" PLUGIN_VERSION_TEXT), 80, 36, 300, 16, juce::Justification::centredLeft);

    for (auto r : { juce::Rectangle<float> (12.0f, 76.0f, 736.0f, 150.0f), juce::Rectangle<float> (12.0f, 238.0f, 736.0f, 310.0f) })
    {
        g.setColour (theme.panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (theme.line);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    }
    g.drawVerticalLine (404, 92.0f, 210.0f);

    g.setColour (theme.accent);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("SCHRITT-EDITOR", 28, 246, 200, 20, juce::Justification::centredLeft);
}

void ArpeggiatorEditor::resized()
{
    if (sizeReady)
    {
        processor.uiWidth.store (getWidth());
        processor.uiHeight.store (getHeight());
    }
    uiScale = std::min ((float) getWidth() / kBaseW, (float) getHeight() / kBaseH);
    content.setTransform (juce::AffineTransform::scale (uiScale));
    content.setBounds (0, 0, kBaseW, kBaseH);
    repaint();

    const int w = kBaseW;
    themeButton.setBounds (w - 170, 18, 112, 28);
    helpButton.setBounds (w - 48, 18, 32, 28);
    helpScroll.setBounds (12, 76, w - 24, 472);
    helpText.setWidth (helpScroll.getMaximumVisibleWidth());

    auto placeChoice = [] (Choice& c, int x, int y)
    {
        c.label.setBounds (x, y, 176, 18);
        c.box.setBounds (x, y + 20, 176, 28);
    };
    placeChoice (rate, 28, 90);
    placeChoice (tempo, 220, 90);
    placeChoice (direction, 28, 150);
    placeChoice (octaves, 220, 150);

    auto placeKnob = [] (Knob& k, int x)
    {
        k.label.setBounds (x, 88, 100, 18);
        k.slider.setBounds (x, 108, 100, 112);
    };
    placeKnob (gate, 424);
    placeKnob (swing, 540);
    placeKnob (steps, 640);

    grid.setBounds (24, 272, 712, 250);
    viewButton.setBounds (24, 244, 190, 22);
    status.setBounds (w - 250, 248, 226, 18);
    hint.setBounds (28, 524, 520, 16);
    resetButton.setBounds (w - 224, 521, 200, 22);
    helpScroll.toFront (false);
}

// ---------------------------------------------------------------- Schritt-Editor

int StepGrid::cellAt (float x) const
{
    return juce::jlimit (0, visibleSteps - 1, (int) std::floor ((x - kLabelW) / cellWidth()));
}

StepGrid::Area StepGrid::areaAt (float y) const
{
    if (y >= 0 && y < kHeaderH) return Area::header;
    if (y >= kVelTop - 4 && y < kVelTop + kVelH + 4) return Area::velocity;
    if (y >= kPitchTop - 4 && y < kPitchTop + kPitchH + 4) return Area::pitch;
    return Area::none;
}

bool StepGrid::onValueLabel (Area area, float y) const
{
    if (area == Area::velocity) return y >= kVelTop && y < kVelTop + kValueH;
    if (area == Area::pitch) return y >= kPitchTop && y < kPitchTop + kValueH;
    return false;
}

void StepGrid::refresh()
{
    const int step = processor.getHeldNotes() > 0 ? processor.getCurrentStep() : -1;
    if (step != shownStep) { shownStep = step; repaint(); }
}

void StepGrid::apply (const juce::MouseEvent& e)
{
    const int i = cellAt (e.position.x);
    if (dragArea == Area::header)
        processor.setStepOn (i, dragOn);
    else if (dragArea == Area::velocity)
    {
        const float t = 1.0f - (e.position.y - kVelTop) / kVelH;
        processor.setStepVelocity (i, juce::roundToInt (1.0f + juce::jlimit (0.0f, 1.0f, t) * 126.0f));
    }
    else if (dragArea == Area::pitch)
    {
        const float t = ((kPitchTop + kPitchH * 0.5f) - e.position.y) / (kPitchH * 0.5f);
        processor.setStepPitch (i, juce::roundToInt (juce::jlimit (-1.0f, 1.0f, t) * 24.0f));
    }
    repaint();
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    if (entry != nullptr) closeEntry (true);
    if (e.position.x < kLabelW) { dragArea = Area::none; return; }
    dragArea = areaAt (e.position.y);
    if (onValueLabel (dragArea, e.position.y)) { dragArea = Area::none; return; }   // Zahl: nur Doppelklick öffnet die Eingabe
    if (dragArea == Area::header) dragOn = ! processor.getStepOn (cellAt (e.position.x));
    apply (e);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e) { if (dragArea != Area::none) apply (e); }

void StepGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.position.x < kLabelW) return;
    const int i = cellAt (e.position.x);
    const auto area = areaAt (e.position.y);
    if (onValueLabel (area, e.position.y)) { openEntry (i, area); return; }
    if (area == Area::velocity) processor.setStepVelocity (i, 100);
    else if (area == Area::pitch) processor.setStepPitch (i, 0);
    repaint();
}

// Zahleneingabe: Doppelklick auf den Zahlenwert einer Leiste. Enter übernimmt, Escape verwirft.
void StepGrid::openEntry (int step, Area area)
{
    closeEntry (false);
    entryStep = step;
    entryArea = area;
    const float cw = cellWidth();
    const float x = kLabelW + cw * (float) step;
    const float y = area == Area::velocity ? kVelTop : kPitchTop;
    auto box = juce::Rectangle<float> (x + 1.0f, y, cw - 2.0f, kValueH).toNearestInt();

    entry = std::make_unique<juce::TextEditor>();
    entry->setFont (juce::FontOptions (11.0f));
    entry->setJustification (juce::Justification::centred);
    entry->setInputRestrictions (5, area == Area::pitch ? "+-0123456789" : "0123456789");
    entry->setColour (juce::TextEditor::backgroundColourId, bg);
    entry->setColour (juce::TextEditor::textColourId, text);
    entry->setColour (juce::TextEditor::outlineColourId, accent);
    entry->setColour (juce::TextEditor::focusedOutlineColourId, accent);
    entry->setSelectAllWhenFocused (true);
    entry->setText (area == Area::velocity ? juce::String (processor.getStepVelocity (step))
                                           : juce::String (processor.getStepPitch (step)), false);
    entry->setBounds (box);
    entry->onReturnKey = [this] { closeEntry (true); };
    entry->onEscapeKey = [this] { closeEntry (false); };
    entry->onFocusLost = [this] { closeEntry (true); };
    addAndMakeVisible (*entry);
    entry->grabKeyboardFocus();
    entry->selectAll();
}

void StepGrid::closeEntry (bool commit)
{
    if (entry == nullptr || closing) return;
    closing = true;
    const auto value = entry->getText().trim();
    if (commit && value.isNotEmpty())
    {
        const int number = value.getIntValue();
        if (entryArea == Area::velocity) processor.setStepVelocity (entryStep, juce::jlimit (1, 127, number));
        else processor.setStepPitch (entryStep, juce::jlimit (-24, 24, number));
    }
    // Den Editor erst nach dem aktuellen Ereignis löschen, sonst wird eine laufende Rückruffunktion zerstört.
    auto keep = std::make_shared<std::unique_ptr<juce::TextEditor>> (std::move (entry));
    removeChildComponent (keep->get());
    juce::MessageManager::callAsync ([keep] {});
    closing = false;
    repaint();
}

void StepGrid::paint (juce::Graphics& g)
{
    const float cw = cellWidth();
    const int steps = (int) std::lround (processor.apvts.getRawParameterValue ("steps")->load());
    const int current = processor.getHeldNotes() > 0 ? processor.getCurrentStep() : -1;

    g.setColour (dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Schritt", 0, 0, (int) kLabelW - 6, (int) kHeaderH, juce::Justification::centredLeft);
    g.drawText ("Velocity", 0, (int) kVelTop, (int) kLabelW - 6, 18, juce::Justification::centredLeft);
    g.drawText (juce::String::fromUTF8 ("Tonhöhe"), 0, (int) kPitchTop, (int) kLabelW - 6, 18, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (juce::String::fromUTF8 ("Halbtöne"), 0, (int) kPitchTop + 15, (int) kLabelW - 4, 14, juce::Justification::centredLeft);


    for (int i = 0; i < visibleSteps; ++i)
    {
        const float x = kLabelW + cw * (float) i;
        const bool inRange = i < steps, on = processor.getStepOn (i);
        const float fade = inRange ? 1.0f : 0.3f;
        const auto cell = juce::Rectangle<float> (x + 2.0f, 0.0f, cw - 4.0f, kHeaderH);
        const auto velBox = juce::Rectangle<float> (x + 2.0f, kVelTop, cw - 4.0f, kVelH);
        const auto pitchBox = juce::Rectangle<float> (x + 2.0f, kPitchTop, cw - 4.0f, kPitchH);

        // Nummer
        g.setColour ((on && inRange ? accent : line).withAlpha (on ? fade : 0.55f));
        g.fillRoundedRectangle (cell, 4.0f);
        g.setColour (on && inRange ? juce::Colours::white : dim.withAlpha (fade + 0.2f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String (i + 1), cell, juce::Justification::centred);

        // Velocity
        g.setColour (line.withAlpha (0.55f * fade + 0.15f));
        g.fillRoundedRectangle (velBox, 3.0f);
        const int vel = processor.getStepVelocity (i);
        const float vh = kVelH * (float) vel / 127.0f;
        g.setColour ((on ? accent : dim).withAlpha (on ? fade : 0.35f));
        g.fillRoundedRectangle (velBox.withTrimmedTop (kVelH - vh), 3.0f);
        g.setColour (text.withAlpha (fade));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String (vel), velBox.withHeight (16.0f).translated (0, 1), juce::Justification::centred);

        // Tonhöhe
        g.setColour (line.withAlpha (0.55f * fade + 0.15f));
        g.fillRoundedRectangle (pitchBox, 3.0f);
        const int pitch = processor.getStepPitch (i);
        const float mid = kPitchTop + kPitchH * 0.5f;
        const float py = mid - (kPitchH * 0.5f) * (float) pitch / 24.0f;
        g.setColour ((on ? accent : dim).withAlpha (on ? fade : 0.35f));
        g.fillRect (juce::Rectangle<float> (x + 2.0f, std::min (mid, py), cw - 4.0f, std::max (2.0f, std::abs (py - mid))));
        g.setColour (text.withAlpha (0.5f * fade));
        g.fillRect (x + 2.0f, mid - 0.5f, cw - 4.0f, 1.0f);
        g.setColour (text.withAlpha (fade));
        g.drawText (pitch > 0 ? "+" + juce::String (pitch) : juce::String (pitch), pitchBox.withHeight (16.0f).translated (0, 1),
                    juce::Justification::centred);

        // aktueller Schritt
        if (i == current && inRange)
        {
            g.setColour (text);
            g.drawRoundedRectangle (juce::Rectangle<float> (x + 1.0f, 0.5f, cw - 2.0f, kPitchTop + kPitchH + 3.0f), 4.0f, 1.5f);
        }
    }
}
