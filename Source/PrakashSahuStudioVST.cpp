#include <JuceHeader.h>
#include <algorithm>
#include <vector>

namespace PrakashStudio
{
    enum class GenreStyle
    {
        SambalpuriOld = 0,
        SambalpuriModern,
        IndianRagaTaal,
        DesiHipHopTrap,
        BoomBapClassic,
        BollywoodMelodic
    };

    enum class SambalpuriOldStyle
    {
        DalkhaiTraditional = 0,
        RasarkeliOld,
        SajaniGeetBhajan,
        ChherchheraNuakhaiFolk
    };

    enum class SambalpuriModernStyle
    {
        SambalpuriTrap808 = 0,
        SambalpuriEdmClub,
        SambalpuriPopGroove,
        SambalpuriLofiChill
    };

    enum class RagaType
    {
        Bilawal = 0,
        Yaman,
        Bhairav,
        Kafi,
        Bhairavi,
        HarmonicMinor,
        DorianDark
    };

    enum class TaalType
    {
        Teentaal16 = 0,
        Rupak7,
        Dadra6,
        Trap16Eighth,
        BoomBap16
    };

    struct TrackState
    {
        juce::String name;
        bool solo = false;
        bool mute = false;
        int octaveOffset = 0;
        int channel = 1;
    };

    struct GeneratedNote
    {
        int stepIndex = 0;
        int midiNote = 60;
        int lengthSteps = 1;
        int velocity = 100;
        int trackIndex = 0;
    };

    inline std::vector<int> getScaleSemitoneOffsets(RagaType raga)
    {
        switch (raga)
        {
            case RagaType::Yaman:
                return { 0, 2, 4, 6, 7, 9, 11 };
            case RagaType::Bhairav:
                return { 0, 1, 4, 5, 7, 8, 11 };
            case RagaType::Kafi:
                return { 0, 2, 3, 5, 7, 9, 10 };
            case RagaType::Bhairavi:
                return { 0, 1, 3, 5, 7, 8, 10 };
            case RagaType::HarmonicMinor:
                return { 0, 2, 3, 5, 7, 8, 11 };
            case RagaType::DorianDark:
                return { 0, 2, 3, 5, 7, 9, 10 };
            case RagaType::Bilawal:
            default:
                return { 0, 2, 4, 5, 7, 9, 11 };
        }
    }

    inline int getStepCount(GenreStyle genre, TaalType taal)
    {
        if (genre == GenreStyle::SambalpuriOld || genre == GenreStyle::SambalpuriModern)
            return 16;

        if (genre == GenreStyle::DesiHipHopTrap || genre == GenreStyle::BoomBapClassic)
            return 16;

        switch (taal)
        {
            case TaalType::Rupak7:      return 14;
            case TaalType::Dadra6:      return 12;
            case TaalType::Trap16Eighth:
            case TaalType::BoomBap16:
            case TaalType::Teentaal16:
            default:                    return 16;
        }
    }

    inline std::vector<int> getAccentSteps(GenreStyle genre,
                                         SambalpuriOldStyle oldStyle,
                                         SambalpuriModernStyle modStyle,
                                         TaalType taal)
    {
        if (genre == GenreStyle::SambalpuriOld)
        {
            switch (oldStyle)
            {
                case SambalpuriOldStyle::RasarkeliOld:
                    return { 0, 3, 6, 8, 11, 14 };
                case SambalpuriOldStyle::SajaniGeetBhajan:
                    return { 0, 4, 8, 12 };
                case SambalpuriOldStyle::ChherchheraNuakhaiFolk:
                    return { 0, 2, 4, 7, 8, 10, 12, 15 };
                case SambalpuriOldStyle::DalkhaiTraditional:
                default:
                    return { 0, 3, 6, 8, 11, 13 };
            }
        }

        if (genre == GenreStyle::SambalpuriModern)
        {
            switch (modStyle)
            {
                case SambalpuriModernStyle::SambalpuriTrap808:
                    return { 0, 3, 6, 8, 11, 14 };
                case SambalpuriModernStyle::SambalpuriEdmClub:
                    return { 0, 4, 8, 12 };
                case SambalpuriModernStyle::SambalpuriLofiChill:
                    return { 0, 6, 8, 14 };
                case SambalpuriModernStyle::SambalpuriPopGroove:
                default:
                    return { 0, 3, 6, 8, 10, 12 };
            }
        }

        if (genre == GenreStyle::DesiHipHopTrap)
            return { 0, 3, 6, 8, 11, 14 };
        if (genre == GenreStyle::BoomBapClassic)
            return { 0, 4, 8, 12 };

        switch (taal)
        {
            case TaalType::Rupak7:
                return { 0, 6, 10 };
            case TaalType::Dadra6:
                return { 0, 6 };
            case TaalType::Trap16Eighth:
                return { 0, 3, 7, 8, 11, 14 };
            case TaalType::BoomBap16:
            case TaalType::Teentaal16:
            default:
                return { 0, 4, 8, 12 };
        }
    }
}

class PrakashSahuStudioVSTAudioProcessor : public juce::AudioProcessor
{
public:
    PrakashSahuStudioVSTAudioProcessor()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    {
        tracks = {
            { "Lead / Hook", false, false,  0, 1 },
            { "Chords",      false, false,  0, 2 },
            { "808 / Bass",  false, false, -1, 3 },
            { "Dhol / Beat", false, false, -2, 4 }
        };

        rebuildPattern();
    }

    ~PrakashSahuStudioVSTAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        juce::ignoreUnused(samplesPerBlock);
        sampleAccumulator = 0.0;
        currentStep = 0;
        activeNotes.clear();
    }

    void releaseResources() override
    {
        activeNotes.clear();
    }

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
            && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;

        if (layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet())
            return false;

        return true;
    }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override
    {
        juce::ScopedNoDenormals noDenormals;
        buffer.clear();

        const int numSamples = buffer.getNumSamples();
        const double secondsPerBeat = 60.0 / juce::jlimit(50.0, 220.0, tempoBpm);
        const double stepDurationSeconds = secondsPerBeat * 0.5;
        const double samplesPerStep = juce::jmax(1.0, stepDurationSeconds * currentSampleRate);

        juce::MidiBuffer outputMidi;

        for (const auto metadata : midiMessages)
            outputMidi.addEvent(metadata.getMessage(), metadata.samplePosition);

        if (generatorEnabled && !generatedPattern.empty())
        {
            const int totalSteps = PrakashStudio::getStepCount(selectedGenre, selectedTaal);
            const bool anySolo = std::any_of(tracks.begin(), tracks.end(),
                                             [](const PrakashStudio::TrackState& t) { return t.solo; });

            for (int sample = 0; sample < numSamples; ++sample)
            {
                for (auto it = activeNotes.begin(); it != activeNotes.end();)
                {
                    if (--(it->remainingSamples) <= 0)
                    {
                        outputMidi.addEvent(juce::MidiMessage::noteOff(it->channel, it->noteNumber), sample);
                        it = activeNotes.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }

                sampleAccumulator += 1.0;

                if (sampleAccumulator >= samplesPerStep)
                {
                    sampleAccumulator -= samplesPerStep;

                    for (const auto& note : generatedPattern)
                    {
                        if (note.stepIndex == currentStep)
                        {
                            const int tIdx = juce::jlimit(0, (int) tracks.size() - 1, note.trackIndex);
                            const auto& trk = tracks[(size_t) tIdx];
                            const bool audible = trk.mute ? false : (!anySolo || trk.solo);

                            if (audible)
                            {
                                const int clampedNote = juce::jlimit(24, 108, note.midiNote + trk.octaveOffset * 12);
                                const auto vel = (juce::uint8) juce::jlimit(1, 127, note.velocity);

                                outputMidi.addEvent(juce::MidiMessage::noteOn(trk.channel, clampedNote, vel), sample);

                                const int gateSamples = juce::jmax(128, (int) (samplesPerStep * juce::jmax(1, note.lengthSteps) * 0.85));
                                activeNotes.push_back({ trk.channel, clampedNote, gateSamples });
                            }
                        }
                    }

                    currentStep = (currentStep + 1) % juce::jmax(1, totalSteps);
                }
            }
        }

        midiMessages.swapWith(outputMidi);
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Prakash-pagal vst1"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int index) override { juce::ignoreUnused(index); }
    const juce::String getProgramName(int index) override
    {
        juce::ignoreUnused(index);
        return "Default";
    }
    void changeProgramName(int index, const juce::String& newName) override
    {
        juce::ignoreUnused(index, newName);
    }

    void getStateInformation(juce::MemoryBlock& destData) override
    {
        juce::ValueTree state("PrakashPagalVST1State");
        state.setProperty("genre", (int) selectedGenre, nullptr);
        state.setProperty("sambalpuriOldStyle", (int) selectedSambalpuriOld, nullptr);
        state.setProperty("sambalpuriModernStyle", (int) selectedSambalpuriModern, nullptr);
        state.setProperty("raga", (int) selectedRaga, nullptr);
        state.setProperty("taal", (int) selectedTaal, nullptr);
        state.setProperty("rootNote", rootNote, nullptr);
        state.setProperty("tempoBpm", tempoBpm, nullptr);
        state.setProperty("enabled", generatorEnabled, nullptr);
        state.setProperty("variationSeed", variationSeed, nullptr);

        for (int i = 0; i < (int) tracks.size(); ++i)
        {
            juce::ValueTree tNode("Track_" + juce::String(i));
            tNode.setProperty("solo", tracks[(size_t) i].solo, nullptr);
            tNode.setProperty("mute", tracks[(size_t) i].mute, nullptr);
            state.addChild(tNode, -1, nullptr);
        }

        juce::MemoryOutputStream stream(destData, false);
        state.writeToStream(stream);
    }

    void setStateInformation(const void* data, int sizeInBytes) override
    {
        auto tree = juce::ValueTree::readFromData(data, (size_t) sizeInBytes);
        if (!tree.isValid())
            return;

        selectedGenre = (PrakashStudio::GenreStyle) (int) tree.getProperty("genre", 0);
        selectedSambalpuriOld = (PrakashStudio::SambalpuriOldStyle) (int) tree.getProperty("sambalpuriOldStyle", 0);
        selectedSambalpuriModern = (PrakashStudio::SambalpuriModernStyle) (int) tree.getProperty("sambalpuriModernStyle", 0);
        selectedRaga = (PrakashStudio::RagaType) (int) tree.getProperty("raga", 0);
        selectedTaal = (PrakashStudio::TaalType) (int) tree.getProperty("taal", 0);
        rootNote = (int) tree.getProperty("rootNote", 60);
        tempoBpm = (double) tree.getProperty("tempoBpm", 115.0);
        generatorEnabled = (bool) tree.getProperty("enabled", true);
        variationSeed = (int) tree.getProperty("variationSeed", 0);

        for (int i = 0; i < (int) tracks.size(); ++i)
        {
            auto child = tree.getChildWithName("Track_" + juce::String(i));
            if (child.isValid())
            {
                tracks[(size_t) i].solo = (bool) child.getProperty("solo", false);
                tracks[(size_t) i].mute = (bool) child.getProperty("mute", false);
            }
        }

        rebuildPattern();
    }

    void regenerateVariation()
    {
        variationSeed = (variationSeed + 1) % 16;
        rebuildPattern();
    }

    void rebuildPattern()
    {
        generatedPattern.clear();

        const auto scale = PrakashStudio::getScaleSemitoneOffsets(selectedRaga);
        const int totalSteps = PrakashStudio::getStepCount(selectedGenre, selectedTaal);
        const auto accents = PrakashStudio::getAccentSteps(selectedGenre,
                                                           selectedSambalpuriOld,
                                                           selectedSambalpuriModern,
                                                           selectedTaal);

        if (scale.empty())
            return;

        for (int step = 0; step < totalSteps; ++step)
        {
            const bool isAccent = std::find(accents.begin(), accents.end(), step) != accents.end();
            const int degree = (step * 2 + variationSeed) % (int) scale.size();
            const int fifthDeg = (degree + 4) % (int) scale.size();
            const int rootSemi = scale[0];
            const int noteSemi = scale[(size_t) degree];
            const int fifthSemi = scale[(size_t) fifthDeg];

            if (selectedGenre == PrakashStudio::GenreStyle::SambalpuriOld)
            {
                if (selectedSambalpuriOld == PrakashStudio::SambalpuriOldStyle::SajaniGeetBhajan)
                {
                    if (step % 2 == 0)
                        generatedPattern.push_back({ step, rootNote + noteSemi, 2, isAccent ? 104 : 80, 0 });

                    if (step == 0 || step == 8)
                    {
                        generatedPattern.push_back({ step, rootNote + rootSemi, 4, 76, 1 });
                        generatedPattern.push_back({ step, rootNote + fifthSemi, 4, 72, 1 });
                        generatedPattern.push_back({ step, rootNote + rootSemi - 12, 4, 96, 2 });
                    }

                    if (isAccent)
                        generatedPattern.push_back({ step, 36, 1, 95, 3 });
                }
                else
                {
                    const int folkDeg = (step * 3 + variationSeed) % (int) scale.size();
                    generatedPattern.push_back({ step, rootNote + scale[(size_t) folkDeg], 1, isAccent ? 118 : 88, 0 });

                    if (isAccent)
                    {
                        generatedPattern.push_back({ step, rootNote + rootSemi, 2, 82, 1 });
                        generatedPattern.push_back({ step, rootNote + fifthSemi, 2, 76, 1 });
                        generatedPattern.push_back({ step, rootNote + rootSemi - 12, 2, 108, 2 });
                    }

                    if (step % 2 == 0)
                        generatedPattern.push_back({ step, isAccent ? 36 : 38, 1, isAccent ? 124 : 88, 3 });
                }
            }
            else if (selectedGenre == PrakashStudio::GenreStyle::SambalpuriModern)
            {
                if (selectedSambalpuriModern == PrakashStudio::SambalpuriModernStyle::SambalpuriTrap808)
                {
                    if (step % 2 == 0 || isAccent)
                        generatedPattern.push_back({ step, rootNote + noteSemi, 1, isAccent ? 114 : 84, 0 });

                    if (step == 0 || step == 8)
                    {
                        generatedPattern.push_back({ step, rootNote + rootSemi, 4, 80, 1 });
                        generatedPattern.push_back({ step, rootNote + fifthSemi, 4, 74, 1 });
                    }

                    if (step == 0 || step == 3 || step == 8 || step == 14)
                    {
                        const int subNote = (step == 14) ? (rootNote + fifthSemi - 12) : (rootNote + rootSemi - 12);
                        generatedPattern.push_back({ step, subNote, 2, (step == 0) ? 125 : 105, 2 });
                    }

                    if (step == 0 || step == 7 || step == 10)
                        generatedPattern.push_back({ step, 36, 1, 122, 3 });
                    if (step == 4 || step == 12)
                        generatedPattern.push_back({ step, 38, 1, 114, 3 });
                    generatedPattern.push_back({ step, 42, 1, (step % 2 == 0) ? 92 : 70, 3 });
                }
                else if (selectedSambalpuriModern == PrakashStudio::SambalpuriModernStyle::SambalpuriEdmClub)
                {
                    const int arpDeg = (step + variationSeed) % (int) scale.size();
                    generatedPattern.push_back({ step, rootNote + scale[(size_t) arpDeg], 1, isAccent ? 118 : 90, 0 });

                    if (step % 4 == 0)
                    {
                        generatedPattern.push_back({ step, rootNote + rootSemi, 3, 84, 1 });
                        generatedPattern.push_back({ step, rootNote + fifthSemi, 3, 78, 1 });
                    }

                    generatedPattern.push_back({ step, rootNote + rootSemi - 12, 1, (step % 2 == 0) ? 116 : 94, 2 });

                    if (step % 4 == 0)
                        generatedPattern.push_back({ step, 36, 1, 124, 3 });
                    if (step % 8 == 4)
                        generatedPattern.push_back({ step, 38, 1, 115, 3 });
                }
                else if (selectedSambalpuriModern == PrakashStudio::SambalpuriModernStyle::SambalpuriLofiChill)
                {
                    if (step % 2 == 0 && !isAccent)
                        generatedPattern.push_back({ step, rootNote + noteSemi, 2, 76, 0 });

                    if (step == 0 || step == 8)
                    {
                        generatedPattern.push_back({ step, rootNote + rootSemi, 6, 68, 1 });
                        generatedPattern.push_back({ step, rootNote + fifthSemi, 6, 64, 1 });
                        generatedPattern.push_back({ step, rootNote + rootSemi - 12, 6, 88, 2 });
                    }

                    if (step == 0 || step == 10)
                        generatedPattern.push_back({ step, 36, 1, 86, 3 });
                    if (step == 4 || step == 12)
                        generatedPattern.push_back({ step, 38, 1, 78, 3 });
                }
                else
                {
                    generatedPattern.push_back({ step, rootNote + noteSemi, 1, isAccent ? 110 : 86, 0 });

                    if (isAccent)
                    {
                        generatedPattern.push_back({ step, rootNote + rootSemi, 2, 80, 1 });
                        generatedPattern.push_back({ step, rootNote + fifthSemi, 2, 74, 1 });
                        generatedPattern.push_back({ step, rootNote + rootSemi - 12, 2, 104, 2 });
                    }

                    if (step % 4 == 0)
                        generatedPattern.push_back({ step, 36, 1, 114, 3 });
                    else if (step % 4 == 2)
                        generatedPattern.push_back({ step, 38, 1, 98, 3 });
                }
            }
            else if (selectedGenre == PrakashStudio::GenreStyle::DesiHipHopTrap)
            {
                if (step % 2 == 0 || isAccent)
                    generatedPattern.push_back({ step, rootNote + noteSemi, 1, isAccent ? 112 : 84, 0 });

                if (step == 0 || step == 8)
                {
                    generatedPattern.push_back({ step, rootNote + rootSemi, 4, 82, 1 });
                    generatedPattern.push_back({ step, rootNote + fifthSemi, 4, 76, 1 });
                }

                if (step == 0 || step == 3 || step == 8 || step == 14)
                {
                    const int glideNote = (step == 14) ? (rootNote + fifthSemi - 12) : (rootNote + rootSemi - 12);
                    generatedPattern.push_back({ step, glideNote, 2, (step == 0) ? 124 : 104, 2 });
                }

                if (step == 0 || step == 7 || step == 10)
                    generatedPattern.push_back({ step, 36, 1, 122, 3 });
                if (step == 4 || step == 12)
                    generatedPattern.push_back({ step, 38, 1, 114, 3 });
                generatedPattern.push_back({ step, 42, 1, (step % 2 == 0) ? 92 : 70, 3 });
            }
            else if (selectedGenre == PrakashStudio::GenreStyle::BoomBapClassic)
            {
                if (step % 2 == 0)
                    generatedPattern.push_back({ step, rootNote + noteSemi, 1, isAccent ? 105 : 85, 0 });

                if (step == 0 || step == 6 || step == 8 || step == 14)
                {
                    generatedPattern.push_back({ step, rootNote + rootSemi, 2, 80, 1 });
                    generatedPattern.push_back({ step, rootNote + fifthSemi, 2, 74, 1 });
                }

                if (step == 0 || step == 3 || step == 8 || step == 11)
                    generatedPattern.push_back({ step, rootNote + rootSemi - 12, 2, 108, 2 });

                if (step == 0 || step == 6 || step == 10)
                    generatedPattern.push_back({ step, 36, 1, 118, 3 });
                if (step == 4 || step == 12)
                    generatedPattern.push_back({ step, 38, 1, 112, 3 });
                if (step % 2 == 0)
                    generatedPattern.push_back({ step, 42, 1, 84, 3 });
            }
            else if (selectedGenre == PrakashStudio::GenreStyle::BollywoodMelodic)
            {
                generatedPattern.push_back({ step, rootNote + noteSemi, 1, isAccent ? 108 : 88, 0 });

                if (isAccent)
                {
                    generatedPattern.push_back({ step, rootNote + rootSemi, 3, 78, 1 });
                    generatedPattern.push_back({ step, rootNote + fifthSemi, 3, 74, 1 });
                    generatedPattern.push_back({ step, rootNote + rootSemi - 12, 3, 100, 2 });
                }

                if (step % 4 == 0)
                    generatedPattern.push_back({ step, 36, 1, 112, 3 });
                else if (step % 4 == 2)
                    generatedPattern.push_back({ step, 38, 1, 96, 3 });
            }
            else
            {
                generatedPattern.push_back({ step, rootNote + noteSemi, 1, isAccent ? 115 : 88, 0 });

                if (isAccent)
                {
                    generatedPattern.push_back({ step, rootNote + fifthSemi, 2, 82, 1 });
                    generatedPattern.push_back({ step, rootNote + rootSemi - 12, 2, 105, 2 });
                }

                if (step % 2 == 0)
                    generatedPattern.push_back({ step, isAccent ? 36 : 38, 1, isAccent ? 120 : 80, 3 });
            }
        }
    }

    PrakashStudio::GenreStyle selectedGenre = PrakashStudio::GenreStyle::SambalpuriOld;
    PrakashStudio::SambalpuriOldStyle selectedSambalpuriOld = PrakashStudio::SambalpuriOldStyle::DalkhaiTraditional;
    PrakashStudio::SambalpuriModernStyle selectedSambalpuriModern = PrakashStudio::SambalpuriModernStyle::SambalpuriTrap808;
    PrakashStudio::RagaType selectedRaga = PrakashStudio::RagaType::Bilawal;
    PrakashStudio::TaalType selectedTaal = PrakashStudio::TaalType::Teentaal16;
    int rootNote = 60;
    double tempoBpm = 115.0;
    bool generatorEnabled = true;
    int variationSeed = 0;
    int currentStep = 0;
    std::vector<PrakashStudio::TrackState> tracks;
    std::vector<PrakashStudio::GeneratedNote> generatedPattern;

private:
    struct ActiveNote
    {
        int channel = 1;
        int noteNumber = 60;
        int remainingSamples = 0;
    };

    double currentSampleRate = 44100.0;
    double sampleAccumulator = 0.0;
    std::vector<ActiveNote> activeNotes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrakashSahuStudioVSTAudioProcessor)
};

class PrakashSahuStudioVSTAudioProcessorEditor : public juce::AudioProcessorEditor,
                                                  private juce::Timer
{
public:
    explicit PrakashSahuStudioVSTAudioProcessorEditor(PrakashSahuStudioVSTAudioProcessor& p)
        : AudioProcessorEditor(&p), audioProcessor(p)
    {
        setSize(860, 520);

        genreBox.addItem("Sambalpuri Old", 1);
        genreBox.addItem("Sambalpuri Modern", 2);
        genreBox.addItem("Indian Raga & Taal", 3);
        genreBox.addItem("Desi Hip-Hop / Trap", 4);
        genreBox.addItem("Boom Bap Classic", 5);
        genreBox.addItem("Bollywood Melodic", 6);
        genreBox.setSelectedId((int) audioProcessor.selectedGenre + 1, juce::dontSendNotification);
        genreBox.onChange = [this]()
        {
            audioProcessor.selectedGenre = (PrakashStudio::GenreStyle) (genreBox.getSelectedId() - 1);
            syncSambalpuriSubListVisibility();
            audioProcessor.rebuildPattern();
            resized();
            repaint();
        };
        addAndMakeVisible(genreBox);

        sambalpuriOldBox.addItem("Old: Dalkhai Traditional", 1);
        sambalpuriOldBox.addItem("Old: Rasarkeli Classic", 2);
        sambalpuriOldBox.addItem("Old: Sajani / Geet / Bhajan", 3);
        sambalpuriOldBox.addItem("Old: Chherchhera / Nuakhai", 4);
        sambalpuriOldBox.setSelectedId((int) audioProcessor.selectedSambalpuriOld + 1, juce::dontSendNotification);
        sambalpuriOldBox.onChange = [this]()
        {
            audioProcessor.selectedSambalpuriOld = (PrakashStudio::SambalpuriOldStyle) (sambalpuriOldBox.getSelectedId() - 1);
            audioProcessor.rebuildPattern();
            repaint();
        };
        addAndMakeVisible(sambalpuriOldBox);

        sambalpuriModernBox.addItem("Modern: Sambalpuri Trap / 808", 1);
        sambalpuriModernBox.addItem("Modern: Sambalpuri EDM / Club", 2);
        sambalpuriModernBox.addItem("Modern: Sambalpuri Pop Groove", 3);
        sambalpuriModernBox.addItem("Modern: Sambalpuri Lo-Fi Chill", 4);
        sambalpuriModernBox.setSelectedId((int) audioProcessor.selectedSambalpuriModern + 1, juce::dontSendNotification);
        sambalpuriModernBox.onChange = [this]()
        {
            audioProcessor.selectedSambalpuriModern = (PrakashStudio::SambalpuriModernStyle) (sambalpuriModernBox.getSelectedId() - 1);
            audioProcessor.rebuildPattern();
            repaint();
        };
        addAndMakeVisible(sambalpuriModernBox);

        ragaBox.addItem("Bilawal", 1);
        ragaBox.addItem("Yaman", 2);
        ragaBox.addItem("Bhairav", 3);
        ragaBox.addItem("Kafi", 4);
        ragaBox.addItem("Bhairavi", 5);
        ragaBox.addItem("Harmonic Minor", 6);
        ragaBox.addItem("Dorian Dark", 7);
        ragaBox.setSelectedId((int) audioProcessor.selectedRaga + 1, juce::dontSendNotification);
        ragaBox.onChange = [this]()
        {
            audioProcessor.selectedRaga = (PrakashStudio::RagaType) (ragaBox.getSelectedId() - 1);
            audioProcessor.rebuildPattern();
            repaint();
        };
        addAndMakeVisible(ragaBox);

        taalBox.addItem("Teentaal (16)", 1);
        taalBox.addItem("Rupak (7)", 2);
        taalBox.addItem("Dadra (6)", 3);
        taalBox.addItem("Trap 16", 4);
        taalBox.addItem("Boom Bap 16", 5);
        taalBox.setSelectedId((int) audioProcessor.selectedTaal + 1, juce::dontSendNotification);
        taalBox.onChange = [this]()
        {
            audioProcessor.selectedTaal = (PrakashStudio::TaalType) (taalBox.getSelectedId() - 1);
            audioProcessor.rebuildPattern();
            repaint();
        };
        addAndMakeVisible(taalBox);

        rootBox.addItem("C", 60);
        rootBox.addItem("C#", 61);
        rootBox.addItem("D", 62);
        rootBox.addItem("D#", 63);
        rootBox.addItem("E", 64);
        rootBox.addItem("F", 65);
        rootBox.addItem("F#", 66);
        rootBox.addItem("G", 67);
        rootBox.addItem("G#", 68);
        rootBox.addItem("A", 69);
        rootBox.addItem("A#", 70);
        rootBox.addItem("B", 71);
        rootBox.setSelectedId(audioProcessor.rootNote, juce::dontSendNotification);
        rootBox.onChange = [this]()
        {
            audioProcessor.rootNote = rootBox.getSelectedId();
            audioProcessor.rebuildPattern();
            repaint();
        };
        addAndMakeVisible(rootBox);

        regenButton.setButtonText("New Variation");
        regenButton.onClick = [this]()
        {
            audioProcessor.regenerateVariation();
            repaint();
        };
        addAndMakeVisible(regenButton);

        for (int i = 0; i < (int) audioProcessor.tracks.size(); ++i)
        {
            auto* soloBtn = new juce::TextButton("S");
            soloBtn->setClickingTogglesState(true);
            soloBtn->setToggleState(audioProcessor.tracks[(size_t) i].solo, juce::dontSendNotification);
            soloBtn->onClick = [this, i, soloBtn]()
            {
                audioProcessor.tracks[(size_t) i].solo = soloBtn->getToggleState();
                repaint();
            };
            soloButtons.add(soloBtn);
            addAndMakeVisible(soloBtn);

            auto* muteBtn = new juce::TextButton("M");
            muteBtn->setClickingTogglesState(true);
            muteBtn->setToggleState(audioProcessor.tracks[(size_t) i].mute, juce::dontSendNotification);
            muteBtn->onClick = [this, i, muteBtn]()
            {
                audioProcessor.tracks[(size_t) i].mute = muteBtn->getToggleState();
                repaint();
            };
            muteButtons.add(muteBtn);
            addAndMakeVisible(muteBtn);
        }

        syncSambalpuriSubListVisibility();
        startTimerHz(20);
    }

    ~PrakashSahuStudioVSTAudioProcessorEditor() override = default;

    void timerCallback() override
    {
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff12151b));

        g.setColour(juce::Colour(0xff1c212b));
        g.fillRect(0, 0, getWidth(), 54);

        g.setColour(juce::Colour(0xfff0b429));
        g.setFont(juce::Font(19.0f, juce::Font::bold));
        g.drawText("Prakash-pagal vst1  |  SAMBALPURI OLD & MODERN MIDI STUDIO",
                   18, 12, getWidth() - 36, 30, juce::Justification::centredLeft);

        g.setColour(juce::Colour(0xff181c24));
        g.fillRect(14, 108, 210, getHeight() - 122);

        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(13.0f, juce::Font::bold));
        g.drawText("TRACKS (SOLO / MUTE)", 24, 116, 190, 24, juce::Justification::centredLeft);

        for (int i = 0; i < (int) audioProcessor.tracks.size(); ++i)
        {
            const int rowY = 152 + i * 82;
            g.setColour(juce::Colour(0xff232936));
            g.fillRoundedRectangle(22.0f, (float) rowY, 194.0f, 68.0f, 6.0f);

            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(13.0f, juce::Font::bold));
            g.drawText(audioProcessor.tracks[(size_t) i].name, 30, rowY + 12, 105, 22, juce::Justification::centredLeft);
        }

        const int gridX = 238;
        const int gridY = 108;
        const int gridW = getWidth() - gridX - 14;
        const int gridH = getHeight() - gridY - 14;

        g.setColour(juce::Colour(0xff171b22));
        g.fillRect(gridX, gridY, gridW, gridH);

        const int totalSteps = juce::jmax(1, PrakashStudio::getStepCount(audioProcessor.selectedGenre, audioProcessor.selectedTaal));
        const int rows = 14;
        const float cellW = (float) gridW / (float) totalSteps;
        const float cellH = (float) gridH / (float) rows;

        const int activeCol = audioProcessor.currentStep % totalSteps;
        g.setColour(juce::Colour(0x28f0b429));
        g.fillRect((float) gridX + activeCol * cellW, (float) gridY, cellW, (float) gridH);

        g.setColour(juce::Colour(0xff2b3242));
        for (int r = 0; r <= rows; ++r)
        {
            const float y = (float) gridY + r * cellH;
            g.drawHorizontalLine((int) y, (float) gridX, (float) (gridX + gridW));
        }
        for (int c = 0; c <= totalSteps; ++c)
        {
            const float x = (float) gridX + c * cellW;
            g.drawVerticalLine((int) x, (float) gridY, (float) (gridY + gridH));
        }

        for (const auto& note : audioProcessor.generatedPattern)
        {
            if (note.stepIndex >= totalSteps)
                continue;

            const int pitchRow = juce::jlimit(0, rows - 1, rows - 1 - ((note.midiNote - (audioProcessor.rootNote - 12)) % rows));
            const float nx = (float) gridX + note.stepIndex * cellW + 2.0f;
            const float ny = (float) gridY + pitchRow * cellH + 2.0f;
            const float nw = juce::jmax(4.0f, cellW * note.lengthSteps - 4.0f);
            const float nh = juce::jmax(4.0f, cellH - 4.0f);

            juce::Colour noteColour = juce::Colour(0xff38bdf8);
            if (note.trackIndex == 1) noteColour = juce::Colour(0xffa78bfa);
            else if (note.trackIndex == 2) noteColour = juce::Colour(0xff34d399);
            else if (note.trackIndex == 3) noteColour = juce::Colour(0xfff59e0b);

            g.setColour(noteColour);
            g.fillRoundedRectangle(nx, ny, nw, nh, 3.0f);
        }
    }

    void resized() override
    {
        genreBox.setBounds(14, 64, 165, 32);

        if (audioProcessor.selectedGenre == PrakashStudio::GenreStyle::SambalpuriOld)
        {
            sambalpuriOldBox.setBounds(187, 64, 205, 32);
            ragaBox.setBounds(400, 64, 140, 32);
            taalBox.setBounds(548, 64, 125, 32);
            rootBox.setBounds(681, 64, 72, 32);
            regenButton.setBounds(761, 64, 85, 32);
        }
        else if (audioProcessor.selectedGenre == PrakashStudio::GenreStyle::SambalpuriModern)
        {
            sambalpuriModernBox.setBounds(187, 64, 205, 32);
            ragaBox.setBounds(400, 64, 140, 32);
            taalBox.setBounds(548, 64, 125, 32);
            rootBox.setBounds(681, 64, 72, 32);
            regenButton.setBounds(761, 64, 85, 32);
        }
        else
        {
            ragaBox.setBounds(187, 64, 165, 32);
            taalBox.setBounds(360, 64, 155, 32);
            rootBox.setBounds(523, 64, 100, 32);
            regenButton.setBounds(631, 64, 150, 32);
        }

        for (int i = 0; i < soloButtons.size(); ++i)
        {
            const int rowY = 152 + i * 82;
            soloButtons[i]->setBounds(136, rowY + 18, 34, 32);
            muteButtons[i]->setBounds(174, rowY + 18, 34, 32);
        }
    }

private:
    void syncSambalpuriSubListVisibility()
    {
        const bool isOld = (audioProcessor.selectedGenre == PrakashStudio::GenreStyle::SambalpuriOld);
        const bool isModern = (audioProcessor.selectedGenre == PrakashStudio::GenreStyle::SambalpuriModern);

        sambalpuriOldBox.setVisible(isOld);
        sambalpuriModernBox.setVisible(isModern);
    }

    PrakashSahuStudioVSTAudioProcessor& audioProcessor;

    juce::ComboBox genreBox;
    juce::ComboBox sambalpuriOldBox;
    juce::ComboBox sambalpuriModernBox;
    juce::ComboBox ragaBox;
    juce::ComboBox taalBox;
    juce::ComboBox rootBox;
    juce::TextButton regenButton;

    juce::OwnedArray<juce::TextButton> soloButtons;
    juce::OwnedArray<juce::TextButton> muteButtons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrakashSahuStudioVSTAudioProcessorEditor)
};

juce::AudioProcessorEditor* PrakashSahuStudioVSTAudioProcessor::createEditor()
{
    return new PrakashSahuStudioVSTAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PrakashSahuStudioVSTAudioProcessor();
}
