#include "PluginEditor.h"

namespace mus
{
using namespace ui;

Editor::Editor (Processor& p)
    : AudioProcessorEditor (p), proc (p), visual (p), advanced (p)
{
    setLookAndFeel (&look);
    texture = makeTexture (W, H);
    addAndMakeVisible (content);
    content.setBounds (0, 0, W, H);

    auto& st = proc.apvts;
    engines.onSelect = [this] (int e) { setEngine (e); };
    content.addAndMakeVisible (engines);
    content.addAndMakeVisible (visual);
    content.addChildComponent (advanced);

    const juce::String ids[6] = { id::size, id::density, id::motion, id::space, id::pitch, id::chaos };
    const juce::String names[6] = { "Size", "Density", "Motion", "Space", "Pitch", "Chaos" };
    const juce::String tips[6] = {
        "SIZE - grain, slice, echo and memory length",
        "DENSITY - how many events: grains per second, transformed steps, overlap",
        "MOTION - internal movement: scanning, wow & flutter, modulation speed",
        "SPACE - stereo width, dispersion and diffusion / reverb",
        "PITCH - transposition (quantised by Pitch Mode: Musical, Octaves or Free)",
        "CHAOS - randomness, instability and pattern mutation" };
    for (int i = 0; i < 6; ++i)
    {
        macros.push_back (std::make_unique<Knob> (st, ids[i], names[i], true, col::lichen, i == 4));
        macros.back()->setTooltip (tips[i]);
        content.addAndMakeVisible (*macros.back());
        macroLocks.push_back (std::make_unique<LockToggle> (proc.locks[LockSize + i], names[i]));
        content.addAndMakeVisible (*macroLocks.back());
    }
    mixK = std::make_unique<Knob> (st, id::mix, "Mix", false, col::text);
    outK = std::make_unique<Knob> (st, id::output, "Output", false, col::text);
    content.addAndMakeVisible (*mixK); content.addAndMakeVisible (*outK);

    content.addAndMakeVisible (freeze);
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (st, id::freeze, freeze);

    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &advBtn, &inspireBtn }) content.addAndMakeVisible (b);
    content.addAndMakeVisible (presetBtn);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    saveBtn.onClick = [this] { savePreset(); };
    advBtn.setClickingTogglesState (true);
    advBtn.onClick = [this] { advanced.setVisible (advBtn.getToggleState()); visual.setVisible (! advBtn.getToggleState()); };
    inspireBtn.onClick = [this] { proc.inspire (proc.inspireMode.load()); };
    inspireBtn.setTooltip ("Generate a new, musically coherent configuration (respects the locks)");
    prevBtn.setTooltip ("Previous factory preset"); nextBtn.setTooltip ("Next factory preset");

    static const char* modeNames[3] = { "SUBTLE", "EXPERIMENTAL", "EXTREME" };
    for (int i = 0; i < 3; ++i)
    {
        modeBtns[i].setButtonText (modeNames[i]);
        modeBtns[i].setClickingTogglesState (true);
        modeBtns[i].setRadioGroupId (501);
        modeBtns[i].getProperties().set ("accent", (juce::int64) col::spore.getARGB());
        modeBtns[i].setToggleState (proc.inspireMode.load() == i, juce::dontSendNotification);
        modeBtns[i].onClick = [this, i] { if (modeBtns[i].getToggleState()) proc.inspireMode.store (i); };
        content.addAndMakeVisible (modeBtns[i]);
    }
    inspireBtn.getProperties().set ("accent", (juce::int64) col::spore.getARGB());
    for (auto* m : { &mIn, &mWet, &mOut }) content.addAndMakeVisible (m);

    layout();
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W * 7 / 10, H * 7 / 10, W * 2, H * 2);
    setSize (W, H);
    refreshAccent();
    startTimerHz (30);
}

Editor::~Editor() { setLookAndFeel (nullptr); }

void Editor::resized()
{
    const float s = (float) getWidth() / (float) W;
    content.setTransform (juce::AffineTransform::scale (s));
}

void Editor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

void Editor::layout()
{
    engines.setBounds (16, 70, 184, 400);
    const juce::Rectangle<int> centre (210, 70, 594, 400);
    visual.setBounds (centre);
    advanced.setBounds (centre);

    // header
    prevBtn.setBounds (312, 15, 28, 28);
    presetBtn.setBounds (344, 15, 300, 28);
    nextBtn.setBounds (648, 15, 28, 28);
    saveBtn.setBounds (682, 15, 52, 28);
    advBtn.setBounds (874, 15, 108, 28);

    // right column
    freeze.setBounds (826, 70, 150, 150);
    modeBtns[0].setBounds (816, 236, 50, 22); modeBtns[1].setBounds (868, 236, 70, 22); modeBtns[2].setBounds (940, 236, 44, 22);
    inspireBtn.setBounds (816, 264, 168, 38);
    mIn.setBounds (838, 326, 30, 140); mWet.setBounds (884, 326, 30, 140); mOut.setBounds (930, 326, 30, 140);

    // macro row
    for (int i = 0; i < 6; ++i)
    {
        const juce::Rectangle<int> cell (16 + i * 124, 486, 122, 160);
        macros[(size_t) i]->setBounds (cell.withTrimmedBottom (4));
        macroLocks[(size_t) i]->setBounds (cell.getRight() - 22, cell.getY() + 4, 16, 16);
    }
    mixK->setBounds (784, 506, 96, 124);
    outK->setBounds (884, 506, 96, 124);
    for (auto& b : { &modeBtns[0], &modeBtns[1], &modeBtns[2] }) (*b).setConnectedEdges (0);
}

void Editor::paintContent (juce::Graphics& g)
{
    g.drawImageAt (texture, 0, 0);
    const int eng = juce::jlimit (0, 7, lastEngine < 0 ? 0 : lastEngine);
    const auto accent = engineColour (eng);

    // wordmark
    g.setColour (col::text); g.setFont (font (24.0f, true, 0.42f));
    g.drawText ("MUSCINAE", 20, 10, 220, 28, juce::Justification::centredLeft);
    g.setColour (col::dim); g.setFont (font (10.0f, false, 0.18f));
    g.drawText ("microscopic sound laboratory  /  trockenmoos  /  v" JucePlugin_VersionString, 21, 37, 320, 14, juce::Justification::centredLeft);
    // little spore cluster beside the wordmark
    {
        juce::Random r (11);
        for (int i = 0; i < 9; ++i)
        {
            const float x = 222 + r.nextFloat() * 22, y = 14 + r.nextFloat() * 22, d = 1.5f + r.nextFloat() * 3.5f;
            g.setColour (accent.withAlpha (0.35f + 0.5f * r.nextFloat()));
            g.fillEllipse (x, y, d, d);
        }
    }

    // tempo
    g.setColour (col::text); g.setFont (font (15.0f, true, 0.08f));
    g.drawText (bpmText, 740, 12, 120, 20, juce::Justification::centredRight);
    g.setColour (bpmHost ? accent : col::dim); g.setFont (font (9.5f, true, 0.25f));
    g.drawText (bpmHost ? (bpmRun ? "HOST  /  PLAYING" : "HOST TEMPO") : "INTERNAL CLOCK", 740, 32, 120, 12, juce::Justification::centredRight);

    // separators & section captions
    g.setColour (col::line.withAlpha (0.8f));
    g.drawHorizontalLine (58, 16, (float) W - 16);
    g.drawHorizontalLine (478, 16, (float) W - 16);
    g.setColour (col::dim); g.setFont (font (9.5f, true, 0.3f));
    g.drawText ("ENGINE", 18, 61, 100, 10, juce::Justification::centredLeft);
    g.drawText ("RANDOMISE", 816, 222, 168, 12, juce::Justification::centredLeft);
    g.drawText ("LEVELS", 816, 310, 168, 12, juce::Justification::centredLeft);
    g.drawVerticalLine (776, 494, 640);
}

void Editor::setEngine (int e)
{
    auto* prm = proc.apvts.getParameter (id::engine);
    prm->beginChangeGesture();
    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) e));
    prm->endChangeGesture();
}

void Editor::refreshAccent()
{
    const int e = juce::jlimit (0, 7, (int) proc.apvts.getRawParameterValue (id::engine)->load());
    if (e == lastEngine) return;
    lastEngine = e;
    const auto c = engineColour (e);
    for (auto& m : macros) m->setAccent (c);
    advBtn.getProperties().set ("accent", (juce::int64) c.getARGB());
    engines.setSelected (e);
    advanced.setEngine (e);
    content.repaint();
}

void Editor::timerCallback()
{
    refreshAccent();
    const juce::String ids[6] = { id::size, id::density, id::motion, id::space, id::pitch, id::chaos };
    for (int i = 0; i < 6; ++i)
    {
        const float base = proc.apvts.getParameter (ids[i])->getValue();
        const float eff = proc.effMacro[i].load();
        macros[(size_t) i]->setMod (std::abs (eff - base) > 0.004f ? (double) eff : -1.0);
        macroLocks[(size_t) i]->repaint();
    }
    {
        const float base = proc.apvts.getParameter (id::mix)->getValue(), eff = proc.effMix.load();
        mixK->setMod (std::abs (eff - base) > 0.004f ? (double) eff : -1.0);
    }
    freeze.phase += 0.12f;
    if (freeze.getToggleState()) freeze.repaint();

    const auto t = juce::String (proc.bpmShown.load(), 1) + " BPM";
    if (t != bpmText || bpmHost != proc.hostTempo.load() || bpmRun != proc.hostRunning.load())
    {
        bpmText = t; bpmHost = proc.hostTempo.load(); bpmRun = proc.hostRunning.load();
        content.repaint (700, 8, 170, 42);
    }
    const auto pn = proc.getPresetName();
    const int fi = proc.currentFactoryIndex();
    presetBtn.set (fi >= 0 ? factoryPresets()[(size_t) fi].category.toUpperCase() : (pn.endsWith ("*") ? juce::String ("INSPIRED") : juce::String()), pn);

    mIn.setLevel (proc.meterIn.load(), proc.meterIn.load());
    mWet.setLevel (proc.meterWetL.load(), proc.meterWetR.load());
    mOut.setLevel (proc.meterOut.load(), proc.meterOut.load());
    for (int i = 0; i < 3; ++i)
        if (modeBtns[i].getToggleState() != (proc.inspireMode.load() == i)) modeBtns[i].setToggleState (proc.inspireMode.load() == i, juce::dontSendNotification);
}

void Editor::stepPreset (int delta)
{
    const int n = (int) factoryPresets().size();
    int i = proc.currentFactoryIndex();
    i = i < 0 ? (delta > 0 ? 0 : n - 1) : (i + delta + n) % n;
    proc.loadFactoryPreset (i);
}

void Editor::showPresetMenu()
{
    juce::PopupMenu m;
    const auto& f = factoryPresets();
    for (auto& cat : presetCategories())
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) f.size(); ++i)
            if (f[(size_t) i].category == cat) sub.addItem (1 + i, f[(size_t) i].name, true, i == proc.currentFactoryIndex());
        m.addSubMenu (cat, sub);
    }
    const auto user = proc.userPresets();
    juce::PopupMenu userMenu;
    for (int i = 0; i < user.size(); ++i) userMenu.addItem (1000 + i, user[i].getFileNameWithoutExtension());
    if (user.isEmpty()) userMenu.addItem (999, "(no user presets yet)", false);
    m.addSeparator();
    m.addSubMenu ("User", userMenu);
    m.addSeparator();
    m.addItem (2000, "Save current as...");
    m.addItem (2001, "Load preset file...");
    m.addItem (2002, "Show preset folder");
    m.addItem (2003, "Init patch");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn).withMinimumWidth (presetBtn.getWidth()),
        [this, user] (int r)
        {
            if (r <= 0) return;
            if (r >= 1 && r < 1000) proc.loadFactoryPreset (r - 1);
            else if (r >= 1000 && r < 2000) proc.loadUserPreset (user[r - 1000]);
            else if (r == 2000) savePreset();
            else if (r == 2001)
            {
                chooser = std::make_unique<juce::FileChooser> ("Load MUSCINAE preset", proc.userPresetDir(), "*.muscinae");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                      [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadUserPreset (fc.getResult()); });
            }
            else if (r == 2002) proc.userPresetDir().revealToUser();
            else if (r == 2003) proc.initPatch();
        });
}

void Editor::savePreset()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for your preset:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&look);
    w->addTextEditor ("name", proc.getPresetName().trimCharactersAtEnd (" *"), {});
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r == 1) proc.saveUserPreset (w->getTextEditorContents ("name"));
    }), true);
}
} // namespace mus
