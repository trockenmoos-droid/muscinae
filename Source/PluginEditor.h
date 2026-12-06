// MUSCINAE — editor
#pragma once
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Widgets.h"
#include "ui/Visualizer.h"
#include "ui/Advanced.h"

namespace mus
{
class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int W = 1000, H = 660;

private:
    class Content : public juce::Component
    {
    public:
        explicit Content (Editor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintContent (g); }
        Editor& ed;
    };

    void paintContent (juce::Graphics&);
    void layout();
    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int delta);
    void savePreset();
    void setEngine (int e);
    void refreshAccent();

    Processor& proc;
    ui::Look look;
    juce::Image texture;
    Content content { *this };
    juce::TooltipWindow tooltips { nullptr, 600 };

    ui::EngineSelector engines;
    ui::Visualizer visual;
    ui::AdvancedPanel advanced;
    std::vector<std::unique_ptr<ui::Knob>> macros;
    std::vector<std::unique_ptr<ui::LockToggle>> macroLocks;
    std::unique_ptr<ui::Knob> mixK, outK;
    ui::FreezeButton freeze;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, advBtn { "ADVANCED" }, inspireBtn { "INSPIRATION" };
    juce::TextButton modeBtns[3];
    ui::PresetButton presetBtn;
    ui::Meter mIn { "IN" }, mWet { "WET" }, mOut { "OUT" };
    juce::String bpmText; bool bpmHost = false, bpmRun = false;
    int lastEngine = -1;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
} // namespace mus
