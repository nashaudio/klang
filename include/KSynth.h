//
//  KEffect.h
//  KEffect Plugin Header File
//
//  Internal adapter for Klang-based effect mini-plugin
//

#include "plugin.h"
//#include "klang.h"

#pragma once

class KSynth : public MiniPlugin::Synth
{
public:
    template<class SYNTH>
    class Note : public MiniPlugin::Note
    {
    public:
        // constructor (initialise variables, etc.)
        Note(MiniPlugin::Synth* synth, typename SYNTH::Note* note) : MiniPlugin::Note(synth), note(note) {}
        ~Note() { delete note; } // destructor (clean up, free memory, etc.)

        KSynth* getSynth() { return (KSynth*)synth; }
    
        void onStartNote(int pitch, float velocity) {
            if (note) {
                applyParameterChanges();
                note->start(pitch, velocity);

                refreshParameters();
            }
        }
        bool onStopNote(float velocity) {
            if (note)
                return note->release(velocity);
            return true;
        }

        void onControl(int param, float value) {
            if (note) {
                applyParameterChanges();
                if (param >= 0 && param < int(parameters.count)) {
                    parameters[param].set(value);
                    note->controls[param].value = static_cast<float>(parameters[param]);
                }
                note->onControl(param, value);
                refreshParameters();
            }
        }
        void onPreset(int preset) {
            if (note) {
                applyParameterChanges();
                note->onPreset(preset);
                refreshParameters();
            }
        }

        void onPitchWheel (int value) { }
        void onControlChange(int controller, int value) {
            if (note)
                note->controlChange(controller, value);
        }
    
        bool process(float** outputBuffers, int numChannels, int numSamples) {
            for(int c=0; c<numChannels; c++)
                memset(outputBuffers[c], 0, numSamples * sizeof(float));

            bool bContinue = false;
            if (note) {
                const int nbParameters = std::min(parameters.count, note->controls.size());
                applyParameterChanges();

                // wrap in klang buffer
                klang::buffer buffer[] = {
                    { outputBuffers[0], numSamples },
                    { outputBuffers[1], numSamples },
                };

                // debug buffer
                klang::Debug::Session debug(outputBuffers[numChannels], numSamples, klang::Debug::Buffer::Notes);

                // apply audio processing
                bContinue = note->process(buffer);
                if(note->out.channels() == 1)
                    buffer[1] = buffer[0];

                refreshParameters();
            }
            return bContinue;
        }

        void setSampleRate(float sampleRate){ klang::fs = sampleRate; }
        float getSampleRate() const { return klang::fs; };
       
        void presetLoaded(int iPresetNum, const char *sPresetName) { }
        void optionChanged(int iOptionMenu, int iItem) { }
        void buttonPressed(int iButton) { }

    private:
        void applyParameterChanges() {
            if (!note) return;
            // Note::parameters aliases its Synth's flat cache, so every voice
            // must use the root's one publication ledger.
            auto* host = getSynth();
            host->applyParameterChanges();
            const unsigned int count = std::min(parameters.count, note->controls.size());
            for (unsigned int index = 0; index < count; ++index)
                note->controls[index].value = host->synth.control(index);
        }
        void refreshParameters() {
            if (!note) return;
            auto* host = getSynth();
            const unsigned int count = std::min(parameters.count, note->controls.size());
            float current[128] {};
            for (unsigned int index = 0; index < count; ++index) current[index] = note->controls[index];
            for (unsigned int index = 0; index < count; ++index) host->synth.control(index) = current[index];
            host->refreshParameters();
        }
        // Declare shared member variables here
        typename SYNTH::Note* note;
    };

    template<class TYPE>
    KSynth(TYPE* synth) : synth(synth) {
        parameters = synth->controls;
        presets = synth->presets;
        refreshParameters();

        for (int n = 0; n < 128; n++) // create synthesiser's notes
            notes[n] = new Note<TYPE>(this, synth->notes[n]);

        if (klang::graph->isActive())
            debug.graph = klang::graph;
        if (klang::debug.console.length)
            debug.console = &klang::debug.console;
    }

    void setSampleRate(float sampleRate){ klang::fs = sampleRate; }
    float getSampleRate() const { return klang::fs; };
    
    void process(const float** inputBuffers, float** outputBuffers, int numSamples) { 
        // copy input to output for in-place/replacing processing
        memcpy(outputBuffers[0], inputBuffers[0], numSamples * sizeof(float));
        memcpy(outputBuffers[1], inputBuffers[1], numSamples * sizeof(float));

        if (synth) {
            const int nbParameters = std::min(parameters.count, synth.controls());
            applyParameterChanges();

            // wrap in klang buffer
            klang::mono::buffer buffers[] = {
                { outputBuffers[0], numSamples },
                { outputBuffers[1], numSamples },
            };

            klang::Debug::Session kdbg(nullptr, numSamples, klang::Debug::Buffer::Synth);

            // apply audio processing
            if (synth.isMono()) {
                synth.mono->process(buffers[0]);
                buffers[1] = buffers[0];
            } else {
                klang::stereo::buffer buffer = { buffers[0], buffers[1] };
                synth.stereo->process(buffer);
            }

            debug.reset();
            if (kdbg.hasAudio()) {
                debug.buffer = kdbg.getAudio();
                debug.size = numSamples;
            }
            if (klang::graph->isActive())
                debug.graph = klang::graph.ptr.get();
            if (klang::debug.console.length)
                debug.console = &klang::debug.console;

            refreshParameters();
        }
    }

    void onControl(int parameter, float value) {
        if (synth) {
            applyParameterChanges();
            if (parameter >= 0 && parameter < int(parameters.count)) {
                parameters[parameter].set(value);
                synth.control(parameter) = static_cast<float>(parameters[parameter]);
            }
            if (synth.isMono())
                synth.mono->onControl(parameter, value);
            else
                synth.stereo->onControl(parameter, value);
            refreshParameters();
        }
    }

    void onPreset(int preset) {
        if (synth) {
            applyParameterChanges();
            if (synth.isMono())
                synth.mono->onPreset(preset);
            else
                synth.stereo->onPreset(preset);
            refreshParameters();
        }
    }

    //void presetLoaded(int iPresetNum, const char *sPresetName) { }
    //void optionChanged(int iOptionMenu, int iItem) { }
    //void buttonPressed(int iButton) { }

private:
    float published[128] {};
    void applyParameterChanges() {
        const unsigned int count = std::min(parameters.count, synth.controls());
        for (unsigned int index = 0; index < count; ++index)
            if (static_cast<float>(parameters[index]) != published[index]) synth.control(index) = static_cast<float>(parameters[index]);
    }
    void refreshParameters() {
        const unsigned int count = std::min(parameters.count, synth.controls());
        for (unsigned int index = 0; index < count; ++index) parameters[index].value = published[index] = synth.control(index);
    }
    // Class to accomodate mono/stereo versions of the synth
    struct Synth {
        Synth(klang::mono::Synth* mono) : mono(mono) { }
        Synth(klang::stereo::Synth* stereo) : stereo(stereo) { }
        ~Synth() { delete mono; delete stereo; }

        bool isMono() const { return mono; }
        bool isStereo() const { return stereo; }
        operator bool() const { return mono || stereo; }

        unsigned int controls() { return isMono() ? mono->controls.count : stereo->controls.count; }
        float& control(int index) { return isMono() ? mono->controls[index].value : stereo->controls[index].value; }

        klang::mono::Synth* mono = nullptr;
        klang::stereo::Synth* stereo = nullptr;
    } synth;
};
