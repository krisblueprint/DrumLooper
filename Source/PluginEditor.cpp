#include "PluginEditor.h"

static juce::Colour channelColour (int row)
{
    return juce::Colour::fromHSV ((float) row / (float) DrumLooperProcessor::numChannels * 0.85f, 0.65f, 0.95f, 1.0f);
}

//==============================================================================
// StepGrid

bool StepGrid::cellAt (juce::Point<int> pos, int& row, int& step) const
{
    if (! getLocalBounds().contains (pos))
        return false;

    const float cw = (float) getWidth()  / (float) DrumLooperProcessor::numSteps;
    const float rh = (float) getHeight() / (float) DrumLooperProcessor::numChannels;
    step = juce::jlimit (0, DrumLooperProcessor::numSteps - 1, (int) ((float) pos.x / cw));
    row  = juce::jlimit (0, DrumLooperProcessor::numChannels - 1, (int) ((float) pos.y / rh));
    return true;
}

void StepGrid::paint (juce::Graphics& g)
{
    const float cw = (float) getWidth()  / (float) DrumLooperProcessor::numSteps;
    const float rh = (float) getHeight() / (float) DrumLooperProcessor::numChannels;

    for (int r = 0; r < DrumLooperProcessor::numChannels; ++r)
    {
        for (int s = 0; s < DrumLooperProcessor::numSteps; ++s)
        {
            auto cell = juce::Rectangle<float> ((float) s * cw, (float) r * rh, cw, rh).reduced (2.0f);
            const bool on = proc.getStep (r, s);
            const bool darkGroup = ((s / 4) % 2) == 0;

            g.setColour (on ? channelColour (r)
                            : (darkGroup ? juce::Colour (0xff2e333b) : juce::Colour (0xff252930)));
            g.fillRoundedRectangle (cell, 4.0f);

            if (s == playhead)
            {
                g.setColour (juce::Colours::white.withAlpha (on ? 0.45f : 0.14f));
                g.fillRoundedRectangle (cell, 4.0f);
            }
        }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    int r = 0, s = 0;
    if (cellAt (e.getPosition(), r, s))
    {
        paintValue = ! proc.getStep (r, s);
        proc.setStep (r, s, paintValue);
        repaint();
    }
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    int r = 0, s = 0;
    if (cellAt (e.getPosition(), r, s) && proc.getStep (r, s) != paintValue)
    {
        proc.setStep (r, s, paintValue);
        repaint();
    }
}

//==============================================================================
// Editor

DrumLooperEditor::DrumLooperEditor (DrumLooperProcessor& p)
    : AudioProcessorEditor (&p), proc (p), grid (p)
{
    auto& apvts = proc.apvts;

    // --- bovenbalk ---
    bpmLabel.setText ("Tempo", juce::dontSendNotification);
    masterLabel.setText ("Master", juce::dontSendNotification);
    addAndMakeVisible (bpmLabel);
    addAndMakeVisible (masterLabel);

    bpmSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 80, 24);
    bpmSlider.setTextValueSuffix (" BPM");
    addAndMakeVisible (bpmSlider);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (apvts, "bpm", bpmSlider));

    masterSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    masterSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (masterSlider);
    sliderAttachments.push_back (std::make_unique<SliderAttachment> (apvts, "master", masterSlider));

    playButton.setClickingTogglesState (true);
    playButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2e9e4f));
    addAndMakeVisible (playButton);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (apvts, "play", playButton));

    followButton.setClickingTogglesState (true);
    followButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a78c2));
    addAndMakeVisible (followButton);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (apvts, "follow", followButton));

    clearButton.onClick = [this] { proc.clearPattern(); grid.repaint(); };
    addAndMakeVisible (clearButton);

    // --- kanaalrijen ---
    for (int ch = 0; ch < DrumLooperProcessor::numChannels; ++ch)
    {
        const auto n = juce::String (ch + 1);
        const auto idx = (size_t) ch;

        loadButtons[idx].onClick = [this, ch] { chooseFile (ch); };
        loadButtons[idx].setColour (juce::TextButton::textColourOffId, channelColour (ch));
        addAndMakeVisible (loadButtons[idx]);

        menuButtons[idx].setButtonText ("...");
        menuButtons[idx].setTooltip ("Ingebouwd geluid, sample laden of leegmaken");
        menuButtons[idx].onClick = [this, ch] { showMenu (ch); };
        addAndMakeVisible (menuButtons[idx]);

        previewButtons[idx].setButtonText (">");
        previewButtons[idx].setTooltip ("Sample afspelen");
        previewButtons[idx].onClick = [this, ch] { proc.requestPreview (ch); };
        addAndMakeVisible (previewButtons[idx]);

        muteButtons[idx].setButtonText ("M");
        muteButtons[idx].setClickingTogglesState (true);
        muteButtons[idx].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffc23a3a));
        addAndMakeVisible (muteButtons[idx]);
        buttonAttachments.push_back (std::make_unique<ButtonAttachment> (apvts, "mute" + n, muteButtons[idx]));

        volSliders[idx].setSliderStyle (juce::Slider::LinearHorizontal);
        volSliders[idx].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        volSliders[idx].setPopupDisplayEnabled (true, true, this);
        volSliders[idx].setDoubleClickReturnValue (true, 0.8);
        addAndMakeVisible (volSliders[idx]);
        sliderAttachments.push_back (std::make_unique<SliderAttachment> (apvts, "vol" + n, volSliders[idx]));

        panSliders[idx].setSliderStyle (juce::Slider::LinearHorizontal);
        panSliders[idx].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        panSliders[idx].setPopupDisplayEnabled (true, true, this);
        panSliders[idx].setDoubleClickReturnValue (true, 0.0);
        addAndMakeVisible (panSliders[idx]);
        sliderAttachments.push_back (std::make_unique<SliderAttachment> (apvts, "pan" + n, panSliders[idx]));
    }

    addAndMakeVisible (grid);
    refreshNames();

    setSize (1102, 470);
    startTimerHz (30);
}

void DrumLooperEditor::refreshNames()
{
    for (int ch = 0; ch < DrumLooperProcessor::numChannels; ++ch)
    {
        const auto name = proc.getSampleName (ch);
        loadButtons[(size_t) ch].setButtonText (juce::String (ch + 1) + ":  "
                                                + (name.isEmpty() ? juce::String ("(leeg: klik of sleep een sample)") : name));
    }
}

void DrumLooperEditor::showMenu (int ch)
{
    juce::PopupMenu menu, builtIn;
    for (int i = 0; i < BuiltInDrums::count; ++i)
        builtIn.addItem (100 + i, BuiltInDrums::displayName (i));

    menu.addItem (1, "Sample laden...");
    menu.addSubMenu ("Ingebouwd geluid", builtIn);
    menu.addSeparator();
    menu.addItem (2, "Kanaal leegmaken");

    juce::Component::SafePointer<DrumLooperEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButtons[(size_t) ch]),
                        [safe, ch] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;
                            if (result == 1)
                                safe->chooseFile (ch);
                            else if (result == 2)
                                safe->proc.clearSample (ch);
                            else
                                safe->proc.loadBuiltIn (ch, result - 100);
                            safe->refreshNames();
                        });
}

void DrumLooperEditor::chooseFile (int ch)
{
    chooser = std::make_unique<juce::FileChooser> ("Kies een sample voor kanaal " + juce::String (ch + 1),
                                                   lastDir, "*.wav;*.aif;*.aiff;*.flac;*.ogg");

    juce::Component::SafePointer<DrumLooperEditor> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, ch] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              const auto f = fc.getResult();
                              if (! f.existsAsFile())
                                  return;

                              safe->lastDir = f.getParentDirectory();
                              if (safe->proc.loadSample (ch, f))
                                  safe->refreshNames();
                              else
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                          "Laden mislukt",
                                                                          "Dit bestand kon niet als audio gelezen worden.");
                          });
}

void DrumLooperEditor::filesDropped (const juce::StringArray& files, int, int y)
{
    // Sleep je meerdere bestanden op een rij, dan vullen ze de volgende kanalen op.
    int row = juce::jlimit (0, DrumLooperProcessor::numChannels - 1, (y - grid.getY()) / rowH);
    for (const auto& path : files)
    {
        if (row >= DrumLooperProcessor::numChannels)
            break;
        if (proc.loadSample (row, juce::File (path)))
            ++row;
    }
    refreshNames();
}

void DrumLooperEditor::timerCallback()
{
    grid.setPlayhead (proc.getCurrentStep());
}

void DrumLooperEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1e23));

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::FontOptions (13.0f));

    g.drawText ("Volume", volSliders[0].getX(), headerBounds.getY(), volSliders[0].getWidth(), headerH, juce::Justification::centred);
    g.drawText ("Pan", panSliders[0].getX(), headerBounds.getY(), panSliders[0].getWidth(), headerH, juce::Justification::centred);
    g.drawText ("Sample", 12, headerBounds.getY(), 170, headerH, juce::Justification::centredLeft);

    const float cw = (float) grid.getWidth() / (float) DrumLooperProcessor::numSteps;
    for (int s = 0; s < DrumLooperProcessor::numSteps; ++s)
        g.drawText (juce::String (s + 1), (int) ((float) grid.getX() + (float) s * cw), headerBounds.getY(),
                    (int) cw, headerH, juce::Justification::centred);
}

void DrumLooperEditor::resized()
{
    auto area = getLocalBounds().reduced (12, 8);

    // bovenbalk
    auto top = area.removeFromTop (34);
    bpmLabel.setBounds (top.removeFromLeft (50));
    bpmSlider.setBounds (top.removeFromLeft (300));
    top.removeFromLeft (16);
    playButton.setBounds (top.removeFromLeft (90).reduced (0, 3));
    top.removeFromLeft (6);
    followButton.setBounds (top.removeFromLeft (90).reduced (0, 3));
    top.removeFromLeft (6);
    clearButton.setBounds (top.removeFromLeft (100).reduced (0, 3));
    top.removeFromLeft (16);
    masterLabel.setBounds (top.removeFromLeft (55));
    masterSlider.setBounds (top.removeFromLeft (150));

    area.removeFromTop (8);
    headerBounds = area.removeFromTop (headerH);

    auto rows = area.removeFromTop (rowH * DrumLooperProcessor::numChannels);
    auto left = rows.removeFromLeft (leftW);
    grid.setBounds (rows);

    for (int ch = 0; ch < DrumLooperProcessor::numChannels; ++ch)
    {
        auto row = left.removeFromTop (rowH).reduced (0, 4);
        const auto idx = (size_t) ch;

        loadButtons[idx].setBounds (row.removeFromLeft (170));
        row.removeFromLeft (4);
        menuButtons[idx].setBounds (row.removeFromLeft (28));
        row.removeFromLeft (4);
        previewButtons[idx].setBounds (row.removeFromLeft (28));
        row.removeFromLeft (4);
        muteButtons[idx].setBounds (row.removeFromLeft (28));
        row.removeFromLeft (4);
        volSliders[idx].setBounds (row.removeFromLeft (84));
        row.removeFromLeft (4);
        panSliders[idx].setBounds (row.removeFromLeft (70));
    }
}
