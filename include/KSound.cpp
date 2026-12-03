#define KLANG 1
#include "KSound.h"

#ifndef PLUGIN_NAME
#define PLUGIN_NAME MySound
#endif

#define STR(x) #x
#define FILE(NAME,EXT) STR(NAME.EXT)
#define PLUGIN_K FILE(PLUGIN_NAME,k)

#ifdef PLUGIN_HEADER
#include PLUGIN_HEADER
#else
#include PLUGIN_K
#endif

#define CATCH_ALL                                   \
    catch (...) {                                   \
        return 1;                                   \
    }

extern "C" {
    PLUGIN(MiniPlugin::Effect)

    PTR_FUNCTION effectCreate(float sampleRate) {
        try {
            klang::fs = sampleRate;
            //::stk::Stk::setSampleRate(sampleRate);
            return dynamic_cast<MiniPlugin::Effect*>(new KSound(new ::PLUGIN_NAME()));
        } catch(...) {
			return nullptr;
		}
    }

    VOID_FUNCTION effectDestroy(void* effect) {
        try { delete (KSound*)effect; }
        catch (...) { }
    }

    INT_FUNCTION effectOnControl(void* effect, int param, float value) {
        try { ((MiniPlugin::Effect*)effect)->onControl(param, value); return 0; }
        catch (...) { return 1; }
    }

    INT_FUNCTION effectOnPreset(void* effect, int param) {
        try { ((MiniPlugin::Effect*)effect)->onPreset(param); return 0; }
        catch (...) { return 1; }
    }

    INT_FUNCTION effectProcess(void* effect, const float** inputBuffers, float** outputBuffers, int numSamples) {
        try { ((KSound*)effect)->process(inputBuffers, outputBuffers, numSamples); return 0;
        } CATCH_ALL
    }
}
// Sound entry points use the existing mini-plugin calling convention and handle.
extern "C" {
    PTR_FUNCTION soundCreate(float sampleRate) { return effectCreate(sampleRate); }
    VOID_FUNCTION soundDestroy(void* sound) { effectDestroy(sound); }
    INT_FUNCTION soundOnControl(void* sound, int parameter, float value) {
        return effectOnControl(sound, parameter, value);
    }
    INT_FUNCTION soundOnPreset(void* sound, int preset) { return effectOnPreset(sound, preset); }
    INT_FUNCTION soundGetNumChannels(void* sound) { return ((KSound*)sound)->getNumChannels(); }
    INT_FUNCTION soundGetNumControls(void* sound) {
        return sound ? ((MiniPlugin::Effect*)sound)->parameters.count : 0;
    }
    STRING_FUNCTION soundGetControlName(void* sound, int parameter) {
        if (!sound) return "";
        const auto& controls = ((MiniPlugin::Effect*)sound)->parameters;
        return parameter >= 0 && parameter < controls.count ? controls[parameter].name.c_str() : "";
    }
    INT_FUNCTION soundGetControlType(void* sound, int parameter) {
        if (!sound) return klang::Control::NONE;
        const auto& controls = ((MiniPlugin::Effect*)sound)->parameters;
        return parameter >= 0 && parameter < controls.count ? controls[parameter].type : klang::Control::NONE;
    }
    FLOAT_FUNCTION soundGetControlMin(void* sound, int parameter) {
        if (!sound) return 0.f;
        const auto& controls = ((MiniPlugin::Effect*)sound)->parameters;
        return parameter >= 0 && parameter < controls.count ? controls[parameter].min : 0.f;
    }
    FLOAT_FUNCTION soundGetControlMax(void* sound, int parameter) {
        if (!sound) return 0.f;
        const auto& controls = ((MiniPlugin::Effect*)sound)->parameters;
        return parameter >= 0 && parameter < controls.count ? controls[parameter].max : 0.f;
    }
    FLOAT_FUNCTION soundGetControlDefault(void* sound, int parameter) {
        if (!sound) return 0.f;
        const auto& controls = ((MiniPlugin::Effect*)sound)->parameters;
        return parameter >= 0 && parameter < controls.count ? controls[parameter].initial : 0.f;
    }
    FLOAT_FUNCTION soundGetControlValue(void* sound, int parameter) {
        if (!sound) return 0.f;
        try { return ((KSound*)sound)->getControlValue(parameter); }
        catch (...) { return 0.f; }
    }
    // Optional reference-control metadata; native ABI records remain flat snapshots.
    UINT_FUNCTION soundGetControlMetadataVersion(void* sound) { try { return sound ? ((KSound*)sound)->getControlMetadataVersion() : 0; } catch (...) { return 0; } }
    STRING_FUNCTION soundGetControlKey(void* sound, int index) { try { return sound ? ((KSound*)sound)->getControlKey(index) : ""; } catch (...) { return ""; } }
    STRING_FUNCTION soundGetControlScope(void* sound, int index) { try { return sound ? ((KSound*)sound)->getControlScope(index) : ""; } catch (...) { return ""; } }
    INT_FUNCTION soundGetControlScopeStart(void* sound, int index) { try { return sound ? ((KSound*)sound)->getControlScopeStart(index) : 0; } catch (...) { return 0; } }
    INT_FUNCTION soundGetControlScopeSize(void* sound, int index) { try { return sound ? ((KSound*)sound)->getControlScopeSize(index) : 0; } catch (...) { return 0; } }
    INT_FUNCTION soundIsControlInput(void* sound, int index) { try { return sound && ((KSound*)sound)->isControlInput(index) ? 1 : 0; } catch (...) { return 0; } }
    INT_FUNCTION soundGetControlCanonicalIndex(void* sound, int index) { try { return sound ? ((KSound*)sound)->getControlCanonicalIndex(index) : -1; } catch (...) { return -1; } }
    INT_FUNCTION soundGetPresetValueCount(void* sound, int index) {
        auto* plugin = (KSound*)sound;
        return plugin && index >= 0 && index < int(plugin->presets.count) ? int(plugin->presets[index].values.count) : 0;
    }
    FLOAT_FUNCTION soundGetPresetControlValue(void* sound, int preset, int index) {
        auto* plugin = (KSound*)sound;
        return plugin && preset >= 0 && preset < int(plugin->presets.count) && index >= 0 && index < int(plugin->presets[preset].values.count)
            ? plugin->presets[preset].values[index] : 0.f;
    }
    // Studio's mini-plugin buffers are planar stereo; mono is duplicated to both outputs.
    INT_FUNCTION soundProcess(void* sound, float** outputBuffers, int numSamples) {
        return effectProcess(sound, nullptr, outputBuffers, numSamples);
    }
    // Optional Sound extensions; plain generators need only soundProcess.
    INT_FUNCTION soundProcessWithInput(void* sound, const float** inputBuffers, float** outputBuffers, int frames) {
        return effectProcess(sound, inputBuffers, outputBuffers, frames);
    }
    INT_FUNCTION soundGetNumPresets(void* sound) { return sound ? ((KSound*)sound)->presets.count : 0; }
    STRING_FUNCTION soundGetPresetName(void* sound,int index) {
        auto* plugin=(KSound*)sound;
        return plugin && index>=0 && index<(int)plugin->presets.count ? plugin->presets[index].name.c_str() : "";
    }
}
