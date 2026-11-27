#include "au_host_mac.h"

#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>

#include <cstddef>
#include <fstream>
#include <iterator>

namespace {

std::string text(CFStringRef s) {
    if (s == nullptr) return {};
    char buf[512] = {};
    return CFStringGetCString(s, buf, sizeof buf, kCFStringEncodingUTF8) ? std::string(buf) : std::string();
}

OSType code(CFStringRef s) {
    const auto t = text(s);
    if (t.size() != 4) return 0;
    return static_cast<OSType>(static_cast<unsigned char>(t[0])) << 24 |
           static_cast<OSType>(static_cast<unsigned char>(t[1])) << 16 |
           static_cast<OSType>(static_cast<unsigned char>(t[2])) << 8 | static_cast<unsigned char>(t[3]);
}

template <typename T>
T get(CFDictionaryRef d, const char* key) {
    const auto k = CFStringCreateWithCString(nullptr, key, kCFStringEncodingUTF8);
    const auto v = static_cast<T>(CFDictionaryGetValue(d, k));
    CFRelease(k);
    return v;
}

}  // namespace

AuPresetResult auLoadPreset(const std::string& componentPath, const std::string& presetPath, int renderBlocks) {
    AuPresetResult r;
    const auto url =
        CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(componentPath.data()),
                                                static_cast<CFIndex>(componentPath.size()), true);
    const auto bundle = CFBundleCreate(nullptr, url);
    CFRelease(url);
    // The bundle stays loaded: its JUCE statics live until the process ends, as in a host.
    if (bundle == nullptr || !CFBundleLoadExecutable(bundle)) {
        r.error = "the component did not load";
        return r;
    }
    // The AU's identity and factory, from its Info.plist, as the system reads them.
    const auto info = CFBundleGetInfoDictionary(bundle);
    const auto list = info != nullptr ? get<CFArrayRef>(info, "AudioComponents") : nullptr;
    if (list == nullptr || CFArrayGetCount(list) != 1) {
        r.error = "no AudioComponents entry";
        return r;
    }
    const auto entry = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(list, 0));
    AudioComponentDescription desc{};
    desc.componentType = code(get<CFStringRef>(entry, "type"));
    desc.componentSubType = code(get<CFStringRef>(entry, "subtype"));
    desc.componentManufacturer = code(get<CFStringRef>(entry, "manufacturer"));
    UInt32 version = 0;
    if (const auto v = get<CFNumberRef>(entry, "version")) CFNumberGetValue(v, kCFNumberSInt32Type, &version);
    const auto factory = reinterpret_cast<AudioComponentFactoryFunction>(
        CFBundleGetFunctionPointerForName(bundle, get<CFStringRef>(entry, "factoryFunction")));
    if (factory == nullptr) {
        r.error = "no factory function";
        return r;
    }
    const auto component = AudioComponentRegister(&desc, CFSTR("TS Reborn: TS Reborn (app check)"), version, factory);
    AudioComponentInstance unit = nullptr;
    const auto made = component != nullptr ? AudioComponentInstanceNew(component, &unit) : OSStatus(-1);
    if (made != noErr || unit == nullptr) {
        r.error = component == nullptr ? "not registered" : "no instance (" + std::to_string(made) + ")";
        return r;
    }

    Float64 rate = 48000;
    UInt32 frames = 512;
    AudioUnitSetProperty(unit, kAudioUnitProperty_SampleRate, kAudioUnitScope_Output, 0, &rate, sizeof rate);
    AudioUnitSetProperty(unit, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &frames,
                         sizeof frames);
    if (AudioUnitInitialize(unit) != noErr) {
        r.error = "AudioUnitInitialize failed";
        AudioComponentInstanceDispose(unit);
        return r;
    }

    // The preset as a host reads an .aupreset: the file's property list, given whole as ClassInfo.
    std::ifstream in(presetPath, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(bytes.data()),
                                   static_cast<CFIndex>(bytes.size()));
    CFPropertyListRef plist = CFPropertyListCreateWithData(nullptr, data, kCFPropertyListImmutable, nullptr, nullptr);
    CFRelease(data);
    if (plist == nullptr) {
        r.error = "the preset is not a property list";
    } else {
        const auto st =
            AudioUnitSetProperty(unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &plist, sizeof plist);
        CFRelease(plist);
        if (st != noErr) r.error = "ClassInfo refused the preset (" + std::to_string(st) + ")";
    }

    // A few blocks, as a host plays after a preset is chosen.
    UInt32 channels = 2;
    {
        AudioStreamBasicDescription fmt{};
        UInt32 size = sizeof fmt;
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &fmt, &size) ==
            noErr)
            channels = fmt.mChannelsPerFrame;
    }
    std::vector<float> samples(static_cast<size_t>(frames) * channels);
    std::vector<char> listBytes(offsetof(AudioBufferList, mBuffers) + sizeof(AudioBuffer) * channels);
    auto* buffers = reinterpret_cast<AudioBufferList*>(listBytes.data());
    AudioTimeStamp ts{};
    ts.mFlags = kAudioTimeStampSampleTimeValid;
    for (int b = 0; r.error.empty() && b < renderBlocks; ++b) {
        buffers->mNumberBuffers = channels;
        for (UInt32 c = 0; c < channels; ++c) {
            buffers->mBuffers[c].mNumberChannels = 1;
            buffers->mBuffers[c].mDataByteSize = frames * sizeof(float);
            buffers->mBuffers[c].mData = samples.data() + static_cast<size_t>(c) * frames;
        }
        AudioUnitRenderActionFlags flags = 0;
        if (AudioUnitRender(unit, &flags, &ts, 0, frames, buffers) != noErr) r.error = "AudioUnitRender failed";
        ts.mSampleTime += frames;
    }

    if (r.error.empty()) {
        AUPreset present{};
        UInt32 size = sizeof present;
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_PresentPreset, kAudioUnitScope_Global, 0, &present, &size) ==
                noErr &&
            present.presetName != nullptr) {
            r.presetName = text(present.presetName);
            CFRelease(present.presetName);
        }
        CFPropertyListRef saved = nullptr;
        size = sizeof saved;
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &saved, &size) ==
                noErr &&
            saved != nullptr) {
            if (CFGetTypeID(saved) == CFDictionaryGetTypeID())
                if (const auto state = get<CFDataRef>(static_cast<CFDictionaryRef>(saved), "jucePluginState")) {
                    const auto* p = reinterpret_cast<const char*>(CFDataGetBytePtr(state));
                    r.pluginState.assign(p, p + CFDataGetLength(state));
                }
            CFRelease(saved);
        }
        if (r.pluginState.empty()) r.error = "no jucePluginState saved";
    }
    AudioUnitUninitialize(unit);
    AudioComponentInstanceDispose(unit);
    return r;
}
