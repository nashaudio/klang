//
//  miniplugin.h
//  Stable host-facing ABI for Klang mini-plugins
//
//  This header intentionally has no dependency on klang.h. Applications,
//  games and middleware can use it to inspect mini-plugin controls without
//  including Klang's DSP implementation.
//

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>

#if defined(_WIN32)
#define MINIPLUGIN_CALL __stdcall
#else
#define MINIPLUGIN_CALL
#endif

namespace MiniPlugin
{
    inline constexpr std::uint32_t ABI_VERSION = 1;
    inline constexpr std::uint32_t MAX_PARAMETERS = 128;
    inline constexpr std::uint32_t MAX_OPTIONS = 128;
    inline constexpr std::uint32_t MAX_GROUPS = 10;
    inline constexpr std::uint32_t CAPTION_LENGTH = 32;

    template<int SIZE>
    struct Text
    {
        char string[SIZE + 1] = { 0 };

        int capacity() const { return SIZE; }
        operator const char*() const { return string; }
        const char* c_str() const { return string; }

        static Text from(const char* input) {
            Text text;
            text = input;
            return text;
        }

        void operator=(const char* input) {
            if (!input) {
                string[0] = 0;
                return;
            }
            std::strncpy(string, input, SIZE);
            string[SIZE] = 0;
        }

        bool operator==(const char* input) const {
            return input && std::strcmp(string, input) == 0;
        }
        bool operator!=(const char* input) const { return !operator==(input); }
    };

    using Caption = Text<CAPTION_LENGTH>;

    template<typename TYPE, std::uint32_t CAPACITY>
    struct Array
    {
        std::uint32_t count = 0;
        TYPE items[CAPACITY];

        static constexpr std::uint32_t capacity() { return CAPACITY; }
        std::uint32_t size() const { return count; }
        void clear() { count = 0; }

        void add(const TYPE& item) {
            if (count < CAPACITY)
                items[count++] = item;
        }

        TYPE* add() {
            return count < CAPACITY ? &items[count++] : nullptr;
        }

        TYPE& operator[](int index) { return items[index]; }
        const TYPE& operator[](int index) const { return items[index]; }

        Array() = default;
        Array(std::initializer_list<TYPE> values) {
            count = std::min<std::uint32_t>(static_cast<std::uint32_t>(values.size()), CAPACITY);
            std::copy_n(values.begin(), count, items);
        }
    };

    struct Parameter
    {
        enum Type : std::int32_t {
            NONE,
            ROTARY,
            BUTTON,
            TOGGLE,
            SLIDER,
            MENU,
            METER,
            WHEEL,
        };

        struct Size {
            constexpr Size(std::int32_t x = -1, std::int32_t y = -1,
                std::int32_t width = -1, std::int32_t height = -1)
                : x(x), y(y), width(width), height(height) {}

            std::int32_t x = -1;
            std::int32_t y = -1;
            std::int32_t width = -1;
            std::int32_t height = -1;

            bool isAuto() const { return x == -1 && y == -1 && width == -1 && height == -1; }
            bool isRelative() const { return x != -1 && y != -1; }
        };

        struct Group {
            Caption name;
            Size size;
            std::uint32_t start = 0;
            std::uint32_t length = 0;

            bool contains(std::uint32_t index) const {
                return index >= start && index < start + length;
            }
        };

        using Options = Array<Caption, MAX_OPTIONS>;

        Caption name;
        Type type = NONE;
        float min = 0.f;
        float max = 0.f;
        float initial = 0.f;
        Size size;
        Options options;
        float value = 0.f;
        float smoothed = 0.f;

        float range() const { return max - min; }
        float normalise(float input) const {
            return range() ? (input - min) / range() : std::clamp(input, 0.f, 1.f);
        }
        float normalised() const { return normalise(value); }
        void setNormalised(float input) { value = input * range() + min; }
        Parameter& set(float input) {
            value = std::clamp(input, min, max);
            return *this;
        }

        operator float() const { return value; }

        template<typename CONTROL>
        void copyFrom(const CONTROL& control) {
            name = control.name.c_str();
            type = static_cast<Type>(control.type);
            min = control.min;
            max = control.max;
            initial = control.initial;
            size = { control.size.x, control.size.y, control.size.width, control.size.height };
            options.clear();
            for (std::uint32_t option = 0; option < control.options.count && option < options.capacity(); ++option)
                options.add(Caption::from(control.options[option].c_str()));
            value = static_cast<float>(control.value);
            smoothed = static_cast<float>(control.smoothed);
        }
    };

    using Control = Parameter;
    inline constexpr Parameter::Size AUTO_SIZE = { -1, -1, -1, -1 };

    struct Parameters
    {
        std::uint32_t count = 0;
        Parameter items[MAX_PARAMETERS];
        float value[MAX_PARAMETERS] = { 0.f };
        Array<Parameter::Group, MAX_GROUPS> groups;

        static constexpr std::uint32_t capacity() { return MAX_PARAMETERS; }
        std::uint32_t size() const { return count; }
        void clear() { count = 0; }

        void add(const Parameter& parameter) {
            if (count < capacity())
                items[count++] = parameter;
        }

        Parameter* add() {
            return count < capacity() ? &items[count++] : nullptr;
        }

        Parameter& operator[](int index) { return items[index]; }
        const Parameter& operator[](int index) const { return items[index]; }

        void operator+=(const Parameter& parameter) { add(parameter); }

        void operator=(std::initializer_list<Parameter> parameters) {
            clear();
            groups.clear();
            for (const Parameter& parameter : parameters)
                add(parameter);
        }

        template<typename CONTROLS>
        void copyFrom(const CONTROLS& controls) {
            clear();
            groups.clear();
            for (std::uint32_t index = 0; index < controls.count && index < capacity(); ++index) {
                Parameter parameter;
                parameter.copyFrom(controls[index]);
                add(parameter);
            }
            for (std::uint32_t index = 0; index < controls.groups.count && index < groups.capacity(); ++index) {
                const auto& source = controls.groups[index];
                groups.add({ Caption::from(source.name.c_str()),
                    { source.size.x, source.size.y, source.size.width, source.size.height },
                    source.start, source.length });
            }
        }

        template<typename CONTROLS>
        Parameters& operator=(const CONTROLS& controls) {
            copyFrom(controls);
            return *this;
        }

        void add(const char* name, Parameter::Type type = Parameter::ROTARY,
            float min = 0.f, float max = 1.f, float initial = 0.f,
            Parameter::Size size = AUTO_SIZE) {
            if (count >= capacity())
                return;
            Parameter& parameter = items[count++];
            parameter.name = name;
            parameter.type = type;
            parameter.min = min;
            parameter.max = max;
            parameter.initial = initial;
            parameter.size = size;
            parameter.value = initial;
            parameter.smoothed = initial;
        }

        void add(const char* name, Parameter::Type type,
            std::initializer_list<const char*> options,
            Parameter::Size size = AUTO_SIZE) {
            if (count >= capacity())
                return;
            Parameter& parameter = items[count++];
            parameter.name = name;
            parameter.type = type;
            parameter.min = 0.f;
            parameter.max = static_cast<float>(options.size()) - 1.f;
            parameter.initial = 0.f;
            parameter.size = size;
            for (const char* option : options)
                parameter.options.add(Caption::from(option));
            parameter.value = 0.f;
            parameter.smoothed = 0.f;
        }

        bool inGroup(int index) const { return getGroup(index) != nullptr; }

        const Parameter::Group* getGroup(int index) const {
            for (std::uint32_t group = 0; group < groups.count; ++group) {
                if (groups[group].contains(static_cast<std::uint32_t>(index)))
                    return &groups[group];
            }
            return nullptr;
        }

        bool changed() {
            bool result = false;
            for (std::uint32_t parameter = 0; parameter < count; ++parameter) {
                if (items[parameter].value != value[parameter]) {
                    value[parameter] = items[parameter].value;
                    result = true;
                }
            }
            return result;
        }
    };

    inline Parameter Dial(const char* name, float min = 0.f, float max = 1.f,
        float initial = 0.f, Parameter::Size size = AUTO_SIZE) {
        Parameter parameter;
        parameter.name = name;
        parameter.type = Parameter::ROTARY;
        parameter.min = min;
        parameter.max = max;
        parameter.initial = parameter.value = parameter.smoothed = initial;
        parameter.size = size;
        return parameter;
    }

    inline Parameter Button(const char* name, Parameter::Size size = AUTO_SIZE) {
        Parameter parameter = Dial(name, 0.f, 1.f, 0.f, size);
        parameter.type = Parameter::BUTTON;
        return parameter;
    }

    inline Parameter Toggle(const char* name, bool initial = false, Parameter::Size size = AUTO_SIZE) {
        Parameter parameter = Dial(name, 0.f, 1.f, initial ? 1.f : 0.f, size);
        parameter.type = Parameter::TOGGLE;
        return parameter;
    }

    inline Parameter Slider(const char* name, float min = 0.f, float max = 1.f,
        float initial = 0.f, Parameter::Size size = AUTO_SIZE) {
        Parameter parameter = Dial(name, min, max, initial, size);
        parameter.type = Parameter::SLIDER;
        return parameter;
    }

    template<typename... OPTIONS>
    inline Parameter Menu(const char* name, OPTIONS... optionNames) {
        Parameter parameter;
        parameter.name = name;
        parameter.type = Parameter::MENU;
        const char* options[] = { optionNames... };
        for (const char* option : options)
            parameter.options.add(Caption::from(option));
        parameter.max = static_cast<float>(parameter.options.count) - 1.f;
        return parameter;
    }

    using Handle = void*;
    using GetABIVersionFunction = std::uint32_t (MINIPLUGIN_CALL*)();
    using GetControlsFunction = const Parameters* (MINIPLUGIN_CALL*)(Handle plugin);

    namespace Sound
    {
        using CreateFunction = Handle (MINIPLUGIN_CALL*)(float sampleRate);
        using DestroyFunction = void (MINIPLUGIN_CALL*)(Handle sound);
        using OnControlFunction = int (MINIPLUGIN_CALL*)(Handle sound, int index, float value);
        using OnPresetFunction = int (MINIPLUGIN_CALL*)(Handle sound, int index);
        using GetIntegerFunction = int (MINIPLUGIN_CALL*)(Handle sound);
        using GetControlIntegerFunction = int (MINIPLUGIN_CALL*)(Handle sound, int index);
        using GetControlFloatFunction = float (MINIPLUGIN_CALL*)(Handle sound, int index);
        using GetControlNameFunction = const char* (MINIPLUGIN_CALL*)(Handle sound, int index);
        using ProcessFunction = int (MINIPLUGIN_CALL*)(Handle sound, float** outputBuffers, int frameCount);
        // Optional capabilities; their absence does not invalidate a Sound generator.
        using ProcessWithInputFunction = int (MINIPLUGIN_CALL*)(Handle sound, const float** inputBuffers, float** outputBuffers, int frameCount);
        using GetNumPresetsFunction = GetIntegerFunction;
        using GetPresetNameFunction = GetControlNameFunction;

        using GetNumChannelsFunction = GetIntegerFunction;
        using GetNumControlsFunction = GetIntegerFunction;
        using GetControlTypeFunction = GetControlIntegerFunction;
        using GetControlMinFunction = GetControlFloatFunction;
        using GetControlMaxFunction = GetControlFloatFunction;
        using GetControlDefaultFunction = GetControlFloatFunction;
        using GetControlValueFunction = GetControlFloatFunction;
    }
}

static_assert(sizeof(MiniPlugin::Caption) == MiniPlugin::CAPTION_LENGTH + 1,
    "MiniPlugin::Caption ABI changed");
static_assert(sizeof(MiniPlugin::Parameter::Size) == 16,
    "MiniPlugin::Parameter::Size ABI changed");
static_assert(sizeof(MiniPlugin::Parameter::Group) == 60,
    "MiniPlugin::Parameter::Group ABI changed");
static_assert(sizeof(MiniPlugin::Parameter) == 4304,
    "MiniPlugin::Parameter ABI changed");
static_assert(sizeof(MiniPlugin::Parameters) == 552032,
    "MiniPlugin::Parameters ABI changed");
static_assert(offsetof(MiniPlugin::Parameters, items) == 4 &&
    offsetof(MiniPlugin::Parameters, value) == 550916 &&
    offsetof(MiniPlugin::Parameters, groups) == 551428,
    "MiniPlugin::Parameters field layout changed");
static_assert(std::is_standard_layout_v<MiniPlugin::Parameter>,
    "MiniPlugin::Parameter must remain standard-layout");
static_assert(std::is_standard_layout_v<MiniPlugin::Parameters>,
    "MiniPlugin::Parameters must remain standard-layout");
