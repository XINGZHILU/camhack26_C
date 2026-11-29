// SDL audio output running the Mixer on SDL's audio thread.
#pragma once

#include <SDL.h>

#include <memory>

#include "audio/synth.hpp"

namespace ls::audio {

class Device {
public:
    Device();  // opens the default output; ok() is false without one and the game stays silent
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    bool ok() const { return dev_ != 0; }
    template <class F>
    void with(F&& f) {  // f(mixer) with the audio thread locked out
        if (!dev_) return;
        SDL_LockAudioDevice(dev_);
        f(*mixer_);
        SDL_UnlockAudioDevice(dev_);
    }

private:
    SDL_AudioDeviceID dev_ = 0;
    std::unique_ptr<Mixer> mixer_;
    static void callback(void* user, Uint8* stream, int len);
};

}  // namespace ls::audio
