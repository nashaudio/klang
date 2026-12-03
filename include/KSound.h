//
//  KSound.h
//  KSound Plugin Header File
//
//  Internal adapter for Klang-based sound mini-plugin
//

#include "plugin.h"

#pragma once

class KSound : public MiniPlugin::Effect
{
public:
    template<class TYPE>
    KSound(TYPE* sound) : sound(sound) {
        parameters = sound->controls;
        presets = sound->presets;
        refreshParameters();

        if (klang::graph.isActive())
            debug.graph = klang::graph;
        if (klang::debug.console.length)
            debug.console = &klang::debug.console;
    }

	virtual ~KSound() {}

    void setSampleRate(float rate) override { sampleRate = rate; klang::fs = rate; }
    float getSampleRate() const override { return sampleRate; }
    int getNumChannels() const { return sound.isMono() ? 1 : 2; }
    unsigned int getControlMetadataVersion() const { return Metadata<klang::Controls>::value ? 1 : 0; }
    const char* getControlKey(int index) const { const auto& controls = sound.descriptions(); return index >= 0 && index < int(controls.count) ? controlKey(controls, index) : ""; }
    const char* getControlScope(int index) const { const auto& controls = sound.descriptions(); return index >= 0 && index < int(controls.count) ? controlScope(controls, index) : ""; }
    int getControlScopeStart(int index) const { const auto& controls = sound.descriptions(); return index >= 0 && index < int(controls.count) ? scopeStart(controls, index) : 0; }
    int getControlScopeSize(int index) const { const auto& controls = sound.descriptions(); return index >= 0 && index < int(controls.count) ? scopeSize(controls, index) : 0; }
    bool isControlInput(int index) const { const auto& controls = sound.descriptions(); return index >= 0 && index < int(controls.count) ? controlInput(controls, index) : false; }
    float getControlValue(int index) { return index >= 0 && index < int(sound.controls()) ? sound.control(index) : 0.f; }
    int getControlCanonicalIndex(int index) const {
        const auto& controls = sound.descriptions();
        if (index < 0 || index >= int(controls.count)) return -1;
        const auto* target = &controls[index];
        for (int previous = 0; previous < index; ++previous) if (&controls[previous] == target) return previous;
        return index;
    }

    void process(const float** inputBuffers, float** outputBuffers, int numSamples) override {
        klang::fs = sampleRate;
        // Seed Klang's processing buffer with the optional reference input.
        // Sound's default process() clears its output, so input is only audible
        // when the model explicitly uses it.
        if (inputBuffers) {
            memcpy(outputBuffers[0], inputBuffers[0], numSamples * sizeof(float));
            memcpy(outputBuffers[1], inputBuffers[1], numSamples * sizeof(float));
        } else {
            memset(outputBuffers[0], 0, numSamples * sizeof(float));
            memset(outputBuffers[1], 0, numSamples * sizeof(float));
        }

        if (sound) {
            applyParameterChanges();

            // wrap in klang buffer
            klang::buffer buffers[] = {
                { outputBuffers[0], numSamples },
                { outputBuffers[1], numSamples },
            };

            klang::Debug::Session kdbg(nullptr, numSamples, klang::Debug::Buffer::Effect);

            // apply audio processing (stereo)
            if (sound.isMono()) {
                sound.mono->process(buffers[0]);
                buffers[1] = buffers[0];
            } else if (sound.isStereo()) {
                klang::stereo::buffer buffer = { buffers[0], buffers[1] };
                sound.stereo->process(buffer);
            }

            debug.reset();
            if (kdbg.hasAudio()) {
                debug.buffer = kdbg.getAudio();
                debug.size = numSamples;
            }
            if (klang::graph.isActive())
                debug.graph = klang::graph;
            if (klang::debug.console.length)
                debug.console = &klang::debug.console;

            refreshParameters();
        }
    }

    void onControl(int parameter, float value) override {
        if (sound && parameter >= 0 && parameter < parameters.count) {
            applyParameterChanges();
            parameters[parameter].value = std::max(parameters[parameter].min, std::min(parameters[parameter].max, value));
            sound.control(parameter) = parameters[parameter].value;
            if(sound.isMono())
                sound.mono->onControl(parameter, value);
            else
                sound.stereo->onControl(parameter, value);
            refreshParameters();
        }
	}

    void onPreset(int preset) override {
		if (sound) {
            applyParameterChanges();
			if (preset >= 0 && preset < static_cast<int>(presets.count)) {
				const auto& values = presets[preset].values;
				const unsigned int count = std::min(values.count, std::min(parameters.count, sound.controls()));
				for (unsigned int p = 0; p < count; ++p) {
                    if (isControlInput(static_cast<int>(p))) continue;
					parameters[p].set(values[p]);
					sound.control(p) = static_cast<float>(parameters[p]);
				}
			}
			if(sound.isMono())
				sound.mono->onPreset(preset);
			else
				sound.stereo->onPreset(preset);
            refreshParameters();
		}
	}

private:
    template<class C, class = void> struct Metadata : std::false_type {};
    template<class C> struct Metadata<C, std::void_t<decltype(std::declval<const C&>().key(0)),
        decltype(std::declval<const C&>().scope(0)), decltype(std::declval<const C&>().isInput(0))>> : std::true_type {};
    template<class C> static const char* controlKey(const C& controls, int index) {
        if constexpr (Metadata<C>::value) return controls.key(index); else return "";
    }
    template<class C> static const char* controlScope(const C& controls, int index) {
        if constexpr (Metadata<C>::value) return controls.scope(index); else return "root";
    }
    template<class C> static int scopeStart(const C& controls, int index) {
        if constexpr (Metadata<C>::value) return controls.scopeStart(index); else return 0;
    }
    template<class C> static int scopeSize(const C& controls, int index) {
        if constexpr (Metadata<C>::value) return controls.scopeSize(index); else return int(controls.count);
    }
    template<class C> static bool controlInput(const C& controls, int index) {
        if constexpr (Metadata<C>::value) return controls.isInput(index); else return false;
    }
    float published[128] {};
    void applyParameterChanges() {
        const unsigned int count = std::min(parameters.count, sound.controls());
        for (unsigned int index = 0; index < count; ++index)
            if (static_cast<float>(parameters[index]) != published[index]) sound.control(index) = static_cast<float>(parameters[index]);
    }
    void refreshParameters() {
        const unsigned int count = std::min(parameters.count, sound.controls());
        for (unsigned int index = 0; index < count; ++index) parameters[index].value = published[index] = sound.control(index);
    }
    float sampleRate = klang::fs;
    struct Sound {
        Sound(klang::mono::Sound* mono) : mono(mono) { }
        Sound(klang::stereo::Sound* stereo) : stereo(stereo) { }
        ~Sound() {
            delete mono; delete stereo;
        }

        bool isMono() const { return mono; }
        bool isStereo() const { return stereo; }
        operator bool() const { return mono || stereo; }

        const klang::Controls& descriptions() const { return isMono() ? mono->controls : stereo->controls; }
        unsigned int controls() { return isMono() ? mono->controls.count : stereo->controls.count; }
        float& control(int index) { return isMono() ? mono->controls[index].value : stereo->controls[index].value; }

        klang::mono::Sound* mono = nullptr;
        klang::stereo::Sound* stereo = nullptr;
    } sound;
};
