#include "Envelope8Editor.h"

#include "Envelope8Renderer.h"
#include "LookAndFeel.h"
#include "Parameters.h"

#include <algorithm>
#include <cmath>

namespace cz101
{
namespace
{
void configureTab (juce::ToggleButton& button, int radioGroup)
{
    button.setClickingTogglesState (true);
    button.setRadioGroupId (radioGroup, juce::dontSendNotification);
}

void configureValueSlider (juce::Slider& slider)
{
    slider.setRange (0.0, 99.0, 1.0);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.setNumDecimalPlacesToDisplay (0);
}
}

Envelope8Editor::Envelope8Editor (CZ101Processor& processor)
    : proc (processor)
{
    setInterceptsMouseClicks (true, true);
    setWantsKeyboardFocus (true);

    juce::ToggleButton* targets[] = { &targetDca, &targetDcw, &targetDco };
    for (int i = 0; i < 3; ++i)
    {
        configureTab (*targets[i], 7301);
        targets[i]->setTooltip ("Select the " + targets[i]->getButtonText() + " envelope");
        addAndMakeVisible (*targets[i]);
        targets[i]->onClick = [this, i] { selectTarget (i); };
    }

    juce::ToggleButton* lines[] = { &line1Button, &line2Button };
    for (int i = 0; i < 2; ++i)
    {
        configureTab (*lines[i], 7302);
        lines[i]->setTooltip (i == 0 ? "Edit line 1; used by both lines in 1+1' mode"
                                     : "Edit the independent line 2 envelope");
        addAndMakeVisible (*lines[i]);
        lines[i]->onClick = [this, i] { selectLine (i); };
    }

    sustainSelector.addItem ("SUSTAIN NONE", 1);
    for (int i = 0; i < 8; ++i)
    {
        endSelector.addItem ("END " + juce::String (i + 1), i + 1);
        sustainSelector.addItem ("SUSTAIN " + juce::String (i + 1), i + 2);
    }

    for (auto* box : { &endSelector, &sustainSelector })
    {
        box->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (*box);
    }

    endSelector.setTooltip ("Last active step for this envelope");
    sustainSelector.setTooltip ("Step held until note-off, or NONE");
    endSelector.onChange = [this] { writeEndStep (endSelector.getSelectedId() - 1); };
    sustainSelector.onChange = [this]
    {
        const int selected = sustainSelector.getSelectedId();
        writeSustainStep (selected <= 1 ? -1 : selected - 2);
    };

    configureValueSlider (rateSlider);
    configureValueSlider (levelSlider);
    addAndMakeVisible (rateSlider);
    addAndMakeVisible (levelSlider);

    rateSlider.onValueChange = [this] { if (! updatingControls) writeStepValue (true); };
    levelSlider.onValueChange = [this] { if (! updatingControls) writeStepValue (false); };

    directionButton.setClickingTogglesState (true);
    directionButton.setTooltip ("Direction for the selected step");
    addAndMakeVisible (directionButton);
    directionButton.onClick = [this] { writeDirection(); };

    refresh();
    startTimerHz (15);
}

Envelope8Editor::~Envelope8Editor()
{
    stopTimer();
}

const Patch::Envelope8Data& Envelope8Editor::currentEnvelope (const Patch& patch) const noexcept
{
    if (lineIndex == 0)
    {
        switch (targetIndex)
        {
            case 1:  return patch.dcwEnv8;
            case 2:  return patch.dcoEnv8;
            default: return patch.dcaEnv8;
        }
    }

    switch (targetIndex)
    {
        case 1:  return patch.dcwEnv8Line2;
        case 2:  return patch.dcoEnv8Line2;
        default: return patch.dcaEnv8Line2;
    }
}

const char* Envelope8Editor::currentNodeName() const noexcept
{
    static const char* line1[] = { "dca", "dcw", "dco" };
    static const char* line2[] = { "dca2", "dcw2", "dco2" };
    const int target = juce::jlimit (0, 2, targetIndex);
    return lineIndex == 0 ? line1[target] : line2[target];
}

Envelope8Renderer::Options Envelope8Editor::renderOptions (const Patch& patch) const noexcept
{
    bool resonanceWave = false;
    if (targetIndex == 1)
    {
        const auto& line = (lineIndex == 0 || patch.lineSelect == 2) ? patch.line1
                                                                    : patch.line2;
        resonanceWave = line.wave == 6 || (line.wave2Present && line.wave2 == 6);
    }

    const double sampleRate = proc.getSampleRate();
    return Envelope8Renderer::Options (proc.getEngineStatus().lastNote, resonanceWave,
                                       sampleRate > 0.0 ? sampleRate : 40000.0);
}

juce::ValueTree Envelope8Editor::getOrCreateNode()
{
    auto& state = proc.parameters().state;
    auto env8 = state.getChildWithName ("env8");

    if (! env8.isValid() || ! env8.getChildWithName (currentNodeName()).isValid())
    {
        Patch patch = Parameters::readPatch (proc.parameters());
        patch.use8StageEnvelopes = true;
        Parameters::writeEnvelope8 (proc.parameters(), patch);
        env8 = state.getChildWithName ("env8");
    }

    if (! env8.isValid())
        return {};

    env8.setProperty ("use8Stage", true, nullptr);
    auto node = env8.getChildWithName (currentNodeName());
    if (node.isValid())
        node.setProperty ("enabled", true, nullptr);

    return node;
}

juce::Rectangle<int> Envelope8Editor::graphPlotArea() const
{
    const bool compact = isCompactLayout();
    return graphCell.reduced (compact ? 3 : 6).withTrimmedTop (compact ? 10 : 16);
}

int Envelope8Editor::stepAtPosition (juce::Point<float> position) const noexcept
{
    if (stepStripCell.getWidth() <= 0 || ! stepStripCell.contains (position.toInt()))
        return -1;

    const float x = position.x - (float) stepStripCell.getX();
    return juce::jlimit (0, 7, (int) (x * 8.0f / (float) stepStripCell.getWidth()));
}

void Envelope8Editor::selectTarget (int index)
{
    targetIndex = juce::jlimit (0, 2, index);
    refresh();
}

void Envelope8Editor::selectLine (int index)
{
    lineIndex = juce::jlimit (0, 1, index);
    refresh();
}

void Envelope8Editor::selectStep (int index)
{
    stepIndex = juce::jlimit (0, 7, index);
    refresh();
}

void Envelope8Editor::setExpanded (bool expanded)
{
    if (expandedLayout == expanded)
        return;

    expandedLayout = expanded;
    resized();
}

void Envelope8Editor::updateSliderStyles()
{
    const bool compact = isCompactLayout();

    for (auto* slider : { &rateSlider, &levelSlider })
    {
        slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false,
                                 compact ? 34 : 46, compact ? 12 : 18);
    }
}

void Envelope8Editor::layoutStepCells()
{
    for (int i = 0; i < 8; ++i)
    {
        const int x1 = stepStripCell.getX() + i * stepStripCell.getWidth() / 8;
        const int x2 = stepStripCell.getX() + (i + 1) * stepStripCell.getWidth() / 8;
        stepCells[(size_t) i] = { x1, stepStripCell.getY(), x2 - x1, stepStripCell.getHeight() };
        stepCells[(size_t) i] = stepCells[(size_t) i].reduced (1, 0);
    }
}

void Envelope8Editor::resized()
{
    updateSliderStyles();
    const bool compact = isCompactLayout();
    const int gap = compact ? 4 : 6;
    auto area = getLocalBounds().reduced (compact ? 2 : 6);
    auto header = area.removeFromTop (compact ? 22 : 30);
    area.removeFromTop (compact ? 2 : 6);

    targetCell = header.removeFromLeft (compact ? 162 : 190);
    header.removeFromLeft (gap);
    lineCell = header.removeFromLeft (compact ? 82 : 100);
    header.removeFromLeft (gap);
    sustainCell = header.removeFromRight (compact ? 136 : 170);
    header.removeFromRight (gap);
    endCell = header.removeFromRight (compact ? 112 : 140);
    statusCell = header;

    juce::ToggleButton* targets[] = { &targetDca, &targetDcw, &targetDco };
    auto targetBounds = targetCell;
    const int targetWidth = (targetCell.getWidth() - 2 * gap) / 3;
    for (auto* button : targets)
    {
        button->setBounds (targetBounds.removeFromLeft (targetWidth).reduced (0, 1));
        targetBounds.removeFromLeft (gap);
    }

    juce::ToggleButton* lines[] = { &line1Button, &line2Button };
    auto lineBounds = lineCell;
    const int lineWidth = (lineCell.getWidth() - gap) / 2;
    for (auto* button : lines)
    {
        button->setBounds (lineBounds.removeFromLeft (lineWidth).reduced (0, 1));
        lineBounds.removeFromLeft (gap);
    }

    endSelector.setBounds (endCell.reduced (0, 1));
    sustainSelector.setBounds (sustainCell.reduced (0, 1));

    if (compact)
    {
        stepStripCell = area.removeFromBottom (30);
        area.removeFromBottom (2);
        auto body = area;
        const int inspectorWidth = juce::jlimit (230, 280, body.getWidth() / 3);
        inspectorCell = body.removeFromRight (inspectorWidth);
        body.removeFromRight (4);
        graphCell = body;

        auto inspector = inspectorCell;
        const int knobWidth = juce::jmin (84, inspector.getWidth() / 3);
        rateCell = inspector.removeFromLeft (knobWidth);
        levelCell = inspector.removeFromLeft (knobWidth);
        directionCell = inspector;

        rateSlider.setBounds (rateCell.withTrimmedTop (10).reduced (2, 0));
        levelSlider.setBounds (levelCell.withTrimmedTop (10).reduced (2, 0));
        directionButton.setBounds (directionCell.withSizeKeepingCentre (
            juce::jmin (96, directionCell.getWidth()),
            juce::jmin (24, directionCell.getHeight())));
    }
    else
    {
        graphCell = area.removeFromTop (juce::jlimit (110, 180, area.getHeight() * 42 / 100));
        area.removeFromTop (6);
        stepStripCell = area.removeFromTop (58);
        area.removeFromTop (6);
        inspectorCell = area;

        const int knobWidth = juce::jmin (150, inspectorCell.getWidth() / 4);
        rateCell = inspectorCell.removeFromLeft (knobWidth);
        levelCell = inspectorCell.removeFromLeft (knobWidth);
        directionCell = inspectorCell;

        rateSlider.setBounds (rateCell.withTrimmedTop (14).reduced (4, 0));
        levelSlider.setBounds (levelCell.withTrimmedTop (14).reduced (4, 0));
        directionButton.setBounds (directionCell.withSizeKeepingCentre (
            juce::jmin (160, directionCell.getWidth()), 30).reduced (4, 0));
    }

    layoutStepCells();
}

void Envelope8Editor::refresh()
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    targetIndex = juce::jlimit (0, 2, targetIndex);
    stepIndex = juce::jlimit (0, 7, stepIndex);

    if (patch.lineSelect == 2)
        lineIndex = 0;
    lineIndex = juce::jlimit (0, 1, lineIndex);

    const auto& env = currentEnvelope (patch);
    const int endStep = juce::jlimit (0, 7, env.endStep);
    const int sustainStep = juce::jlimit (-1, endStep, env.sustainStep);
    const auto& step = env.steps[(size_t) stepIndex];

    updatingControls = true;
    targetDca.setToggleState (targetIndex == 0, juce::dontSendNotification);
    targetDcw.setToggleState (targetIndex == 1, juce::dontSendNotification);
    targetDco.setToggleState (targetIndex == 2, juce::dontSendNotification);
    line1Button.setToggleState (lineIndex == 0, juce::dontSendNotification);
    line2Button.setToggleState (lineIndex == 1, juce::dontSendNotification);
    line1Button.setEnabled (true);
    line2Button.setEnabled (patch.lineSelect != 2);

    endSelector.setSelectedId (endStep + 1, juce::dontSendNotification);
    for (int i = 0; i < 8; ++i)
        sustainSelector.setItemEnabled (i + 2, i <= endStep);
    sustainSelector.setSelectedId (sustainStep >= 0 ? sustainStep + 2 : 1,
                                   juce::dontSendNotification);

    if (! rateSlider.isMouseButtonDown())
        rateSlider.setValue (step.rate, juce::dontSendNotification);
    if (! levelSlider.isMouseButtonDown())
        levelSlider.setValue (step.level, juce::dontSendNotification);

    directionButton.setToggleState (step.directionDown, juce::dontSendNotification);
    directionButton.setButtonText (step.directionDown ? "DOWN" : "UP");
    rateSlider.setTooltip ("Rate for step " + juce::String (stepIndex + 1)
                           + ". Drag or type a value; double-click for zero.");
    levelSlider.setTooltip ("Level for step " + juce::String (stepIndex + 1)
                            + ". Drag or type a value; double-click for zero.");
    updatingControls = false;

    std::uint32_t hash = (std::uint32_t) targetIndex * 3u + (std::uint32_t) lineIndex;
    hash = hash * 33u + (std::uint32_t) stepIndex;
    hash = hash * 33u + (std::uint32_t) patch.lineSelect;
    hash = hash * 33u + (std::uint32_t) (env.enabled ? 1 : 0);
    hash = hash * 33u + (std::uint32_t) endStep;
    hash = hash * 33u + (std::uint32_t) (sustainStep + 1);
    hash = hash * 33u + (std::uint32_t) env.keyFollowScale;
    hash = hash * 33u + (std::uint32_t) proc.getEngineStatus().lastNote;
    hash = hash * 33u + (std::uint32_t) proc.getSampleRate();
    hash = hash * 33u + (std::uint32_t) (renderOptions (patch).resonanceWave ? 1 : 0);

    for (const auto& item : env.steps)
    {
        hash = hash * 33u + (std::uint32_t) item.rate;
        hash = hash * 33u + (std::uint32_t) item.level;
        hash = hash * 33u + (std::uint32_t) (item.directionDown ? 1 : 0);
    }

    if (! hasLastHash || hash != lastHash)
    {
        lastHash = hash;
        hasLastHash = true;
        repaint();
    }
}

void Envelope8Editor::timerCallback()
{
    refresh();
}

void Envelope8Editor::writeStepValue (bool rate)
{
    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    const int value = (int) std::lround ((rate ? rateSlider : levelSlider).getValue());
    node.setProperty ((rate ? "rate" : "level") + juce::String (stepIndex),
                      juce::jlimit (0, 99, value), nullptr);
    refresh();
}

void Envelope8Editor::writeEndStep (int step)
{
    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    const int end = juce::jlimit (0, 7, step);
    node.setProperty ("endStep", end, nullptr);
    const int sustain = (int) node.getProperty ("sustainStep", -1);
    if (sustain > end)
        node.setProperty ("sustainStep", -1, nullptr);
    refresh();
}

void Envelope8Editor::writeSustainStep (int step)
{
    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    const int end = juce::jlimit (0, 7, (int) node.getProperty ("endStep", 7));
    const int sustain = step < 0 ? -1 : juce::jlimit (0, end, step);
    node.setProperty ("sustainStep", sustain, nullptr);
    refresh();
}

void Envelope8Editor::writeDirection()
{
    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    node.setProperty ("dir" + juce::String (stepIndex),
                      directionButton.getToggleState(), nullptr);
    refresh();
}

void Envelope8Editor::zeroStepValues (int step)
{
    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    const int index = juce::jlimit (0, 7, step);
    node.setProperty ("rate" + juce::String (index), 0, nullptr);
    node.setProperty ("level" + juce::String (index), 0, nullptr);
    refresh();
}

void Envelope8Editor::showStepMenu (int step)
{
    const Patch patch = Parameters::readPatch (proc.parameters());
    const auto& env = currentEnvelope (patch);
    const int index = juce::jlimit (0, 7, step);

    juce::PopupMenu menu;
    menu.addItem (1, env.sustainStep == index ? "Clear sustain" : "Set sustain here",
                  index <= env.endStep, env.sustainStep == index);
    menu.addItem (2, "Set end here", true, env.endStep == index);
    menu.addItem (3, "Zero Rate/Level");

    juce::Component::SafePointer<Envelope8Editor> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options(), [safeThis, index] (int result)
    {
        if (safeThis == nullptr)
            return;

        if (result == 1)
        {
            const Patch current = Parameters::readPatch (safeThis->proc.parameters());
            const int sustain = safeThis->currentEnvelope (current).sustainStep;
            safeThis->writeSustainStep (sustain == index ? -1 : index);
        }
        else if (result == 2)
            safeThis->writeEndStep (index);
        else if (result == 3)
            safeThis->zeroStepValues (index);
    });
}

void Envelope8Editor::mouseDown (const juce::MouseEvent& event)
{
    if (stepStripCell.contains (event.position.toInt()))
    {
        const int step = stepAtPosition (event.position);
        if (step < 0)
            return;

        grabKeyboardFocus();
        selectStep (step);

        if (event.mods.isRightButtonDown())
            showStepMenu (step);
        else if (event.mods.isShiftDown())
            writeEndStep (step);
        return;
    }

    const auto plot = graphPlotArea();
    if (! plot.contains (event.position.toInt()))
        return;

    const Patch patch = Parameters::readPatch (proc.parameters());
    const auto& env = currentEnvelope (patch);
    const int step = Envelope8Renderer::hitTest (event.position, plot, env,
                                                 renderOptions (patch));
    if (step < 0)
        return;

    grabKeyboardFocus();
    selectStep (step);

    if (event.mods.isRightButtonDown())
    {
        writeSustainStep (env.sustainStep == step ? -1 : step);
        return;
    }

    if (event.mods.isShiftDown())
    {
        writeEndStep (step);
        return;
    }

    dragging = true;
    dragStartPos = event.position;
    dragStartRate = env.steps[(size_t) step].rate;
    dragStartLevel = env.steps[(size_t) step].level;
}

void Envelope8Editor::mouseDrag (const juce::MouseEvent& event)
{
    if (! dragging)
        return;

    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    const float deltaX = event.position.x - dragStartPos.x;
    const float deltaY = event.position.y - dragStartPos.y;
    const int rate = juce::jlimit (0, 99, dragStartRate + (int) (deltaX / 2.0f));
    const int level = juce::jlimit (0, 99, dragStartLevel - (int) deltaY);
    node.setProperty ("rate" + juce::String (stepIndex), rate, nullptr);
    node.setProperty ("level" + juce::String (stepIndex), level, nullptr);
    refresh();
}

void Envelope8Editor::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
}

void Envelope8Editor::mouseWheelMove (const juce::MouseEvent& event,
                                               const juce::MouseWheelDetails& wheel)
{
    int step = stepAtPosition (event.position);

    if (step < 0 && graphPlotArea().contains (event.position.toInt()))
    {
        const Patch patch = Parameters::readPatch (proc.parameters());
        step = Envelope8Renderer::hitTest (event.position, graphPlotArea(),
                                           currentEnvelope (patch), renderOptions (patch));
    }

    if (step < 0)
        return;

    selectStep (step);
    auto node = getOrCreateNode();
    if (! node.isValid())
        return;

    const Patch patch = Parameters::readPatch (proc.parameters());
    const juce::String key = "rate" + juce::String (step);
    const int current = (int) node.getProperty (key, currentEnvelope (patch).steps[(size_t) step].rate);
    node.setProperty (key, juce::jlimit (0, 99, current + (wheel.deltaY > 0 ? 1 : -1)), nullptr);
    refresh();
}

bool Envelope8Editor::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::leftKey) || key.isKeyCode (juce::KeyPress::rightKey))
    {
        selectStep (stepIndex + (key.isKeyCode (juce::KeyPress::rightKey) ? 1 : -1));
        return true;
    }

    if (key.isKeyCode (juce::KeyPress::upKey) || key.isKeyCode (juce::KeyPress::downKey))
    {
        auto node = getOrCreateNode();
        if (! node.isValid())
            return true;

        const bool rate = key.getModifiers().isShiftDown();
        const Patch patch = Parameters::readPatch (proc.parameters());
        const auto& step = currentEnvelope (patch).steps[(size_t) stepIndex];
        const juce::String property = (rate ? "rate" : "level") + juce::String (stepIndex);
        const int fallback = rate ? step.rate : step.level;
        const int current = (int) node.getProperty (property, fallback);
        const int delta = key.isKeyCode (juce::KeyPress::upKey) ? 1 : -1;
        node.setProperty (property, juce::jlimit (0, 99, current + delta), nullptr);
        refresh();
        return true;
    }

    return false;
}

void Envelope8Editor::paint (juce::Graphics& g)
{
    const bool compact = isCompactLayout();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);

    const Patch patch = Parameters::readPatch (proc.parameters());
    const auto& env = currentEnvelope (patch);
    static const char* targetNames[] = { "DCA", "DCW", "DCO" };
    const int target = juce::jlimit (0, 2, targetIndex);

    juce::String status = "STEP " + juce::String (stepIndex + 1) + "  "
                        + targetNames[target] + " L" + juce::String (lineIndex + 1);
    if (patch.lineSelect == 2)
        status += "  1+1' SHARED";
    if (! env.enabled)
        status += "  BYPASSED";
    const bool afterEnd = stepIndex > env.endStep;
    if (afterEnd)
        status += "  AFTER END";

    g.setColour (env.enabled && ! afterEnd ? colours::printing
                                           : colours::accent.brighter (0.25f));
    g.setFont (printedFont (compact ? 8.0f : 10.0f, true));
    g.drawText (status, statusCell.reduced (2, 0), juce::Justification::centredLeft, false);

    if (graphCell.getWidth() > 0 && graphCell.getHeight() > 0)
    {
        g.setColour (colours::lcd);
        g.fillRoundedRectangle (graphCell.toFloat(), 3.0f);
        g.setColour (colours::panelDark);
        g.drawRoundedRectangle (graphCell.toFloat().reduced (0.5f), 3.0f, 1.0f);

        auto graphText = graphCell.reduced (compact ? 3 : 6);
        auto labelArea = graphText.removeFromTop (compact ? 10 : 14);
        const juce::String label = juce::String (targetNames[target]) + " L"
                                 + juce::String (lineIndex + 1) + "  "
                                 + Envelope8Renderer::label (env, renderOptions (patch));
        g.setColour (colours::lcdText.withMultipliedAlpha (colours::lcdSecondaryInkAlpha));
        g.setFont (printedFont (compact ? 7.5f : 9.0f, true));
        g.drawText (label, labelArea, juce::Justification::centredLeft, false);

        Envelope8Renderer::draw (g, graphPlotArea(), env,
                                 colours::lcdTrace.withMultipliedAlpha (0.85f),
                                 colours::lcdTrace.withMultipliedAlpha (0.15f),
                                 colours::accent, stepIndex, renderOptions (patch));
    }

    for (int i = 0; i < 8; ++i)
    {
        auto cell = stepCells[(size_t) i];
        if (cell.getWidth() <= 0 || cell.getHeight() <= 0)
            continue;

        const auto& step = env.steps[(size_t) i];
        const bool selected = i == stepIndex;
        const bool active = i <= env.endStep;
        const bool sustain = i == env.sustainStep;
        const bool end = i == env.endStep;

        g.setColour (selected ? colours::accent
                              : colours::panelDark.withMultipliedAlpha (active ? 1.0f : 0.45f));
        g.fillRoundedRectangle (cell.toFloat(), 2.0f);
        g.setColour (selected ? colours::accent.brighter (0.25f)
                              : colours::accentDim.withMultipliedAlpha (active ? 0.9f : 0.35f));
        g.drawRoundedRectangle (cell.toFloat().reduced (0.5f), 2.0f, 1.0f);

        const auto textColour = selected ? juce::Colours::white
                                         : colours::printing.withMultipliedAlpha (active ? 1.0f : 0.35f);
        auto top = cell.removeFromTop (cell.getHeight() / 2);
        g.setColour (textColour);
        g.setFont (printedFont (compact ? 7.0f : 9.0f, true));
        g.drawText (juce::String (i + 1) + (step.directionDown ? " DN" : " UP"),
                    top.reduced (3, 0), juce::Justification::centredLeft, false);

        juce::String badges;
        if (sustain) badges += "S";
        if (end) badges += "E";
        if (badges.isNotEmpty())
        {
            g.setColour (selected ? juce::Colours::white : colours::lcdText);
            g.drawText (badges, top.reduced (3, 0), juce::Justification::centredRight, false);
        }

        g.setColour (textColour);
        g.setFont (printedFont (compact ? 8.0f : 11.0f, true));
        g.drawText ("R" + juce::String (step.rate) + " L" + juce::String (step.level),
                    cell.reduced (2, 0), juce::Justification::centred, false);
    }

    g.setColour (colours::printing);
    if (compact)
    {
        g.setFont (printedFont (7.0f, true));
        g.drawText ("RATE", rateCell.withHeight (10),
                    juce::Justification::centred, false);
        g.drawText ("LEVEL", levelCell.withHeight (10),
                    juce::Justification::centred, false);
        g.drawText ("DIR", directionCell.withHeight (10),
                    juce::Justification::centred, false);
    }
    else
    {
        g.setFont (printedFont (8.0f, true));
        auto rateCaption = rateCell.removeFromTop (12);
        auto levelCaption = levelCell.removeFromTop (12);
        auto directionCaption = directionCell.removeFromTop (12);
        g.drawText ("RATE", rateCaption, juce::Justification::centred, false);
        g.drawText ("LEVEL", levelCaption, juce::Justification::centred, false);
        g.drawText ("DIRECTION", directionCaption, juce::Justification::centred, false);

        auto hints = directionCell.removeFromBottom (34);
        g.setColour (colours::printing.withMultipliedAlpha (0.65f));
        g.setFont (printedFont (8.0f));
        g.drawText ("Right-click a step for sustain/end/reset",
                    hints.removeFromTop (14), juce::Justification::centred, false);
        g.drawText ("Left/Right select   Up/Down Level   Shift+Up/Down Rate",
                    hints.removeFromTop (14), juce::Justification::centred, false);
    }
}

} // namespace cz101
