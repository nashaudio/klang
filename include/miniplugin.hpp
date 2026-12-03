//
//  miniplugin.hpp
//  Optional C++ lifecycle helpers for Klang Sound mini-plugins
//

#pragma once

#include "miniplugin.h"

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <dlfcn.h>
#else
#error miniplugin.hpp currently supports Windows and macOS
#endif

namespace MiniPlugin::Sound
{
    struct Functions
    {
        GetABIVersionFunction getMiniPluginABIVersion = nullptr;
        GetControlsFunction getControls = nullptr;
        CreateFunction soundCreate = nullptr;
        DestroyFunction soundDestroy = nullptr;
        OnControlFunction soundOnControl = nullptr;
        OnPresetFunction soundOnPreset = nullptr;
        GetNumChannelsFunction soundGetNumChannels = nullptr;
        GetNumControlsFunction soundGetNumControls = nullptr;
        GetControlNameFunction soundGetControlName = nullptr;
        GetControlTypeFunction soundGetControlType = nullptr;
        GetControlMinFunction soundGetControlMin = nullptr;
        GetControlMaxFunction soundGetControlMax = nullptr;
        GetControlDefaultFunction soundGetControlDefault = nullptr;
        GetControlValueFunction soundGetControlValue = nullptr;
        ProcessFunction soundProcess = nullptr;
        ProcessWithInputFunction soundProcessWithInput = nullptr;
        GetNumPresetsFunction soundGetNumPresets = nullptr;
        GetPresetNameFunction soundGetPresetName = nullptr;

        explicit operator bool() const {
            return getMiniPluginABIVersion && getControls && soundCreate && soundDestroy &&
                soundOnControl && soundOnPreset && soundGetNumChannels && soundGetNumControls &&
                soundGetControlName && soundGetControlType && soundGetControlMin &&
                soundGetControlMax && soundGetControlDefault && soundGetControlValue && soundProcess;
        }
    };

    namespace Detail
    {
#if defined(_WIN32)
        using NativeModule = HMODULE;

        inline NativeModule load(const std::filesystem::path& path) {
            return LoadLibraryW(path.c_str());
        }

        inline void unload(NativeModule module) {
            if (module)
                FreeLibrary(module);
        }

        inline void* symbol(NativeModule module, const char* name) {
            return reinterpret_cast<void*>(GetProcAddress(module, name));
        }

        inline std::string loadError() {
            return "LoadLibraryW failed with Windows error " + std::to_string(GetLastError());
        }
#else
        using NativeModule = void*;

        inline NativeModule load(const std::filesystem::path& path) {
            return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        }

        inline void unload(NativeModule module) {
            if (module)
                dlclose(module);
        }

        inline void* symbol(NativeModule module, const char* name) {
            return dlsym(module, name);
        }

        inline std::string loadError() {
            const char* message = dlerror();
            return message ? message : "dlopen failed";
        }
#endif

        struct State
        {
            NativeModule module = nullptr;
            Functions functions;

            ~State() { unload(module); }

            State() = default;
            State(const State&) = delete;
            State& operator=(const State&) = delete;
        };

        template<typename FUNCTION>
        inline FUNCTION resolve(NativeModule module, const char* name) {
            return reinterpret_cast<FUNCTION>(symbol(module, name));
        }

        inline Functions bind(NativeModule module) {
            Functions api;
            api.getMiniPluginABIVersion = resolve<GetABIVersionFunction>(module, "getMiniPluginABIVersion");
            api.getControls = resolve<GetControlsFunction>(module, "getControls");
            api.soundCreate = resolve<CreateFunction>(module, "soundCreate");
            api.soundDestroy = resolve<DestroyFunction>(module, "soundDestroy");
            api.soundOnControl = resolve<OnControlFunction>(module, "soundOnControl");
            api.soundOnPreset = resolve<OnPresetFunction>(module, "soundOnPreset");
            api.soundGetNumChannels = resolve<GetNumChannelsFunction>(module, "soundGetNumChannels");
            api.soundGetNumControls = resolve<GetNumControlsFunction>(module, "soundGetNumControls");
            api.soundGetControlName = resolve<GetControlNameFunction>(module, "soundGetControlName");
            api.soundGetControlType = resolve<GetControlTypeFunction>(module, "soundGetControlType");
            api.soundGetControlMin = resolve<GetControlMinFunction>(module, "soundGetControlMin");
            api.soundGetControlMax = resolve<GetControlMaxFunction>(module, "soundGetControlMax");
            api.soundGetControlDefault = resolve<GetControlDefaultFunction>(module, "soundGetControlDefault");
            api.soundGetControlValue = resolve<GetControlValueFunction>(module, "soundGetControlValue");
            api.soundProcess = resolve<ProcessFunction>(module, "soundProcess");
            api.soundProcessWithInput = resolve<ProcessWithInputFunction>(module, "soundProcessWithInput");
            api.soundGetNumPresets = resolve<GetNumPresetsFunction>(module, "soundGetNumPresets");
            api.soundGetPresetName = resolve<GetPresetNameFunction>(module, "soundGetPresetName");
            return api;
        }
    }

    class Instance
    {
    public:
        Instance() = default;
        ~Instance() { reset(); }

        Instance(const Instance&) = delete;
        Instance& operator=(const Instance&) = delete;

        Instance(Instance&& other) noexcept
            : state(std::move(other.state)), handle(std::exchange(other.handle, nullptr)) {}

        Instance& operator=(Instance&& other) noexcept {
            if (this != &other) {
                reset();
                state = std::move(other.state);
                handle = std::exchange(other.handle, nullptr);
            }
            return *this;
        }

        explicit operator bool() const { return handle != nullptr; }
        Handle get() const { return handle; }

        const Parameters* controls() const {
            return handle ? state->functions.getControls(handle) : nullptr;
        }

        int channels() const {
            return handle ? state->functions.soundGetNumChannels(handle) : 0;
        }

        int controlCount() const {
            return handle ? state->functions.soundGetNumControls(handle) : 0;
        }

        int setControl(int index, float value) const {
            return handle ? state->functions.soundOnControl(handle, index, value) : 1;
        }

        int setPreset(int index) const {
            return handle ? state->functions.soundOnPreset(handle, index) : 1;
        }

        int process(float** outputBuffers, int frameCount) const {
            return handle ? state->functions.soundProcess(handle, outputBuffers, frameCount) : 1;
        }
        int processWithInput(const float** inputBuffers,float** outputBuffers,int frameCount) const {
            if(!handle)return 1;
            return state->functions.soundProcessWithInput
                ? state->functions.soundProcessWithInput(handle,inputBuffers,outputBuffers,frameCount)
                : state->functions.soundProcess(handle,outputBuffers,frameCount);
        }
        bool acceptsInput() const {return handle && state->functions.soundProcessWithInput;}
        int presetCount() const {return handle && state->functions.soundGetNumPresets ? state->functions.soundGetNumPresets(handle) : 0;}
        const char* presetName(int index) const {return handle && state->functions.soundGetPresetName ? state->functions.soundGetPresetName(handle,index) : "";}

        void reset() {
            if (handle) {
                state->functions.soundDestroy(handle);
                handle = nullptr;
            }
            state.reset();
        }

    private:
        friend class Library;

        Instance(std::shared_ptr<const Detail::State> state, Handle handle)
            : state(std::move(state)), handle(handle) {}

        std::shared_ptr<const Detail::State> state;
        Handle handle = nullptr;
    };

    class Library
    {
    public:
        Library() = default;

        static Library load(const std::filesystem::path& path, std::string* error = nullptr) {
            Library library;
            auto state = std::make_shared<Detail::State>();
            state->module = Detail::load(path);
            if (!state->module) {
                if (error)
                    *error = Detail::loadError();
                return library;
            }

            state->functions = Detail::bind(state->module);
            if (!state->functions) {
                if (error)
                    *error = "The library does not export the complete Klang Sound mini-plugin ABI";
                return library;
            }

            if (state->functions.getMiniPluginABIVersion() != ABI_VERSION) {
                if (error)
                    *error = "The Sound mini-plugin ABI version is not supported";
                return library;
            }

            library.state = std::move(state);
            if (error)
                error->clear();
            return library;
        }

        explicit operator bool() const { return state != nullptr; }
        const Functions* functions() const { return state ? &state->functions : nullptr; }

        Instance create(float sampleRate, std::string* error = nullptr) const {
            if (!state) {
                if (error)
                    *error = "No Sound mini-plugin library is loaded";
                return {};
            }
            if (!std::isfinite(sampleRate) || sampleRate <= 0.f) {
                if (error)
                    *error = "The sample rate must be finite and greater than zero";
                return {};
            }

            Handle handle = state->functions.soundCreate(sampleRate);
            if (!handle) {
                if (error)
                    *error = "soundCreate failed";
                return {};
            }

            const int channels = state->functions.soundGetNumChannels(handle);
            const int count = state->functions.soundGetNumControls(handle);
            const Parameters* controls = state->functions.getControls(handle);
            if ((channels != 1 && channels != 2) || count < 0 ||
                count > static_cast<int>(MAX_PARAMETERS) || !controls ||
                controls->count != static_cast<std::uint32_t>(count)) {
                state->functions.soundDestroy(handle);
                if (error)
                    *error = "The Sound mini-plugin returned invalid channel or control metadata";
                return {};
            }

            if (error)
                error->clear();
            return Instance(state, handle);
        }

    private:
        std::shared_ptr<const Detail::State> state;
    };
}
