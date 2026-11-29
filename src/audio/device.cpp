#include "audio/device.hpp"

#include <iostream>

namespace ls::audio {

Device::Device() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        std::cerr << "No audio: " << SDL_GetError() << "\n";
        return;
    }
    SDL_AudioSpec want{}, have{};
    want.freq = 48000;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = callback;
    want.userdata = this;
    dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (!dev_) {
        std::cerr << "No audio: " << SDL_GetError() << "\n";
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return;
    }
    mixer_ = std::make_unique<Mixer>(have.freq);
    SDL_PauseAudioDevice(dev_, 0);  // devices open paused: the callback starts only now
}

Device::~Device() {
    if (!dev_) return;
    SDL_CloseAudioDevice(dev_);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void Device::callback(void* user, Uint8* stream, int len) {
    static_cast<Device*>(user)->mixer_->render(reinterpret_cast<float*>(stream), len / int(2 * sizeof(float)));
}

}  // namespace ls::audio
