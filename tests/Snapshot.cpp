// Renders the editor to PNG while audio flows, for visual inspection
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? argv[1] : "/tmp");
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    auto& proc = *dynamic_cast<mus::Processor*> (p.get());
    const double sr = 48000.0; const int bs = 512;
    p->setPlayConfigDetails (2, 2, sr, bs);
    p->prepareToPlay (sr, bs);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorIfNeeded());
    ed->setSize (1000, 660);
    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi; juce::Random rng (5);
    double t = 0;
    std::vector<std::function<void()>> tasks;
    auto audio = [&] (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < bs; ++i, t += 1.0 / sr)
            {
                const double bp = std::fmod (t, 0.5);
                float s = (float) (std::sin (2 * juce::MathConstants<double>::pi * 55 * t) * std::exp (-bp * 8)) * 0.6f;
                s += (float) (std::sin (2 * juce::MathConstants<double>::pi * 330 * t) + 0.5 * std::sin (2 * juce::MathConstants<double>::pi * 440 * t)) * 0.12f;
                s += (rng.nextFloat() - 0.5f) * (float) std::exp (-std::fmod (t, 0.25) * 40) * 0.3f;
                buf.setSample (0, i, s); buf.setSample (1, i, s * 0.9f);
            }
            p->processBlock (buf, midi);
        }
    };
    // each "pump" = n ticks of ~10 ms where 1 audio block is processed per tick (real-time-ish)
    auto pump = [&] (int n) { for (int k = 0; k < n; ++k) tasks.push_back ([&] { audio (1); }); };
    auto later = [&] (std::function<void()> f) { tasks.push_back (f); };
    auto shot = [&] (const juce::String& name)
    {
        later ([&, name] {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png; auto f = outDir.getChildFile (name); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
        });
    };
    auto clickText = [&] (const juce::String& text, int wantState)
    {
        later ([&, text, wantState] {
            std::function<void (juce::Component*)> find = [&] (juce::Component* c)
            {
                for (auto* ch : c->getChildren())
                {
                    if (auto* b = dynamic_cast<juce::TextButton*> (ch))
                        if (b->getButtonText() == text && (wantState < 0 || (int) b->getToggleState() != wantState)) b->triggerClick();
                    find (ch);
                }
            };
            find (ed.get());
        });
    };
    struct Shot { int preset; const char* name; bool adv; int tab; bool freeze; };
    const Shot shots[] = { { 0, "main_bloom.png", false, 0, false }, { 8, "main_particle_perc.png", false, 0, false },
                           { 12, "main_halo_freeze.png", false, 0, true }, { 4, "adv_engine.png", true, 0, false },
                           { 21, "adv_mod.png", true, 1, false }, { 14, "adv_feedback.png", true, 3, false }, { 29, "adv_random.png", true, 4, false } };
    static const char* tabs[] = { "ENGINE", "MODULATION", "RHYTHM", "FEEDBACK", "RANDOM" };
    for (auto& s : shots)
    {
        later ([&, s] { proc.loadFactoryPreset (s.preset); });
        if (s.freeze) { pump (150); later ([&] { proc.apvts.getParameter ("freeze")->setValueNotifyingHost (1.0f); }); }
        pump (240);
        if (s.adv) { clickText ("ADVANCED", 1); pump (4); clickText (tabs[s.tab], -1); pump (8); }
        shot (s.name);
        if (s.freeze) later ([&] { proc.apvts.getParameter ("freeze")->setValueNotifyingHost (0.0f); });
        if (s.adv) clickText ("ADVANCED", 0);
    }
    later ([&] { for (int m = 0; m < 3; ++m) for (int k = 0; k < 20; ++k) { proc.inspire (m); audio (4); } proc.inspire (1); });
    pump (200);
    shot ("main_inspired.png");
    later ([&] { std::cout << "preset after inspire: " << proc.getPresetName() << "\n"; juce::MessageManager::getInstance()->stopDispatchLoop(); });

    struct Driver : juce::Timer
    {
        std::vector<std::function<void()>>& q; size_t i = 0;
        explicit Driver (std::vector<std::function<void()>>& qq) : q (qq) { startTimer (10); }
        void timerCallback() override { if (i < q.size()) q[i++](); }
    } driver (tasks);
    juce::MessageManager::getInstance()->runDispatchLoop();
    ed.reset();
    return 0;
}
