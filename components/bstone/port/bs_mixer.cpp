// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// bstone's AudioMixer on the badge's audio task. bstone's own mixer turns
// each sound into floats at 44100 Hz and keeps them, tens of megabytes. Here
// the digitised sounds play from the game's data in place, and the AdLib and
// PC speaker sounds are decoded as they play.
//
// The game's task owns a voice while it is free. It fills it in and sets it
// to playing, and from then on the audio task owns it until it sets it free.
// Only `stop`, `paused` and the volumes are written from the other side.

#include <algorithm>
#include <atomic>
#include <memory>

#include "bs_port.h"
#include "bstone_audio_decoder.h"
#include "bstone_audio_mixer.h"
#include "bstone_audio_mixer_utils.h"

// For the test scripts: how long the game waits for the start of a sound.
unsigned     bs_sound_starts, bs_sounds_lost;
std::int64_t bs_sound_start_longest;

namespace bstone {
namespace {

constexpr int voice_count   = 24;
constexpr int block         = 128;
constexpr int pcm_step      = audio_decoder_w3d_pcm_frequency * 65536 / BS_RATE;
constexpr int unit          = 4096;
constexpr int limit         = 32000;
// As in bstone_system_audio_mixer.cpp: the chip's sounds are soft.
constexpr int music_scale   = 6;
constexpr int adlib_scale   = 7;

enum State : int { free_voice, playing };

struct Voice {
    AudioMixerVoiceHandle handle{};
    SoundType             type{};
    bool                  looping{}, positional{}, own_gains{};
    const std::uint8_t*   data{};
    std::uint32_t         size{}, position{};  // of the digitised sound; the position in 1/65536
    AudioDecoder*         decoder{};
    float                 gain{1};
    AudioMixerVoiceR3Position place{AudioMixerR3Vector{}};
    std::atomic<int>      state{free_voice};
    std::atomic<bool>     stop{}, paused{};
    std::atomic<int>      left{unit / 2}, right{unit / 2};
};

struct Decoder {
    std::unique_ptr<AudioDecoder> decoder;
    std::atomic<bool>             used{false};
};

class Mixer;
std::atomic<Mixer*> current{nullptr};
std::atomic<bool>   filling{false};

int to_unit(float gain) { return static_cast<int>(std::max(0.0F, std::min(gain, 1.0F)) * unit); }

class Mixer final : public AudioMixer {
public:
    explicit Mixer(const AudioMixerInitParam& param) : opl3_type_{param.opl3_type} {
        music_.decoder = make_audio_decoder(AudioDecoderType::adlib_music, opl3_type_);
        for (auto& d : adlib_) {
            d.decoder = make_audio_decoder(AudioDecoderType::adlib_sfx, opl3_type_);
        }
        for (auto& d : speaker_) {
            d.decoder = make_audio_decoder(AudioDecoderType::pc_speaker, opl3_type_);
        }
        current = this;
    }

    ~Mixer() override {
        current = nullptr;
        while (filling) {
            bs_sleep_us(1000);
        }
    }

    // ---- On the audio task ----

    void mix(std::int16_t* out, int frames) {
        while (frames > 0) {
            const int count = std::min(frames, block);
            std::fill_n(sum_, count * 2, 0);
            for (Voice& voice : voices_) {
                if (voice.state.load(std::memory_order_acquire) == playing) {
                    mix_voice(voice, count);
                }
            }
            put(out, count);
            out += count * 2;
            frames -= count;
        }
    }

private:
    Opl3Type                      opl3_type_;
    Voice                         voices_[voice_count];
    Decoder                       music_, adlib_[4], speaker_[2];
    AudioMixerVoiceHandle         last_handle_{};
    AudioMixerListenerR3Position    listener_{AudioMixerR3Vector{}};
    AudioMixerListenerR3Orientation direction_{audio_mixer_make_default_listener_r3_orientation()};
    std::atomic<bool>             mute_{false};
    std::atomic<int>              gain_{unit};
    std::int32_t                  sum_[block * 2]{};
    std::int16_t                  decoded_[block]{};
    int                           loudness_ = unit;  // lower after a peak, back in about half a second

    void release(Voice& voice) {
        for (Decoder* d : {&music_, &adlib_[0], &adlib_[1], &adlib_[2], &adlib_[3], &speaker_[0], &speaker_[1]}) {
            if (voice.decoder == d->decoder.get()) {
                d->used.store(false, std::memory_order_release);
            }
        }
        voice.state.store(free_voice, std::memory_order_release);
    }

    void mix_voice(Voice& voice, int count) {
        if (voice.stop.load(std::memory_order_relaxed)) {
            release(voice);
            return;
        }
        if (voice.paused.load(std::memory_order_relaxed)) {
            return;
        }
        int left  = voice.left.load(std::memory_order_relaxed);
        int right = voice.right.load(std::memory_order_relaxed);
        if (voice.type == SoundType::pcm) {
            std::uint32_t position = voice.position;
            for (int i = 0; i < count; i++) {
                const std::uint32_t at = position >> 16;
                if (at + 1 >= voice.size) {
                    release(voice);
                    return;
                }
                const int a = voice.data[at] - 128, b = voice.data[at + 1] - 128;
                const int s = a * 256 + ((b - a) * static_cast<int>(position & 0xffff) >> 8);
                sum_[2 * i] += s * left / unit;
                sum_[2 * i + 1] += s * right / unit;
                position += pcm_step;
            }
            voice.position = position;
            return;
        }
        const int scale = voice.type == SoundType::adlib_music ? music_scale
                          : voice.type == SoundType::adlib_sfx ? adlib_scale
                                                               : 1;
        left *= scale;
        right *= scale;
        for (int have = 0; have < count;) {
            const int got = voice.decoder->decode(count - have, decoded_);
            for (int i = 0; i < got; i++) {
                sum_[2 * (have + i)] += decoded_[i] * left / unit;
                sum_[2 * (have + i) + 1] += decoded_[i] * right / unit;
            }
            have += got;
            if (got == 0 && !(voice.looping && voice.decoder->rewind() && !empty(voice))) {
                release(voice);
                return;
            }
        }
    }

    static bool empty(const Voice& voice) { return voice.decoder->get_dst_length_in_samples() < block; }

    // bstone divides each block by its peak. The same without the steps
    // between blocks: down at once, up slowly.
    void put(std::int16_t* out, int count) {
        const int gain = mute_ ? 0 : gain_.load(std::memory_order_relaxed);
        std::int32_t peak = 0;
        for (int i = 0; i < count * 2; i++) {
            peak = std::max(peak, sum_[i] < 0 ? -sum_[i] : sum_[i]);
        }
        const int wanted = peak > limit ? static_cast<int>(static_cast<std::int64_t>(limit) * unit / peak) : unit;
        const int from   = loudness_;
        loudness_        = wanted < loudness_ ? wanted : std::min(wanted, loudness_ + 1 + unit / 170);
        const int steps  = wanted < from ? 16 : count;  // a short slope down
        for (int i = 0; i < count; i++) {
            const int          now  = i < steps ? from + (loudness_ - from) * i / steps : loudness_;
            const std::int64_t both = static_cast<std::int64_t>(now) * gain;
            for (int side = 0; side < 2; side++) {
                const auto s      = static_cast<int>(sum_[2 * i + side] * both / (unit * unit));
                out[2 * i + side] = static_cast<std::int16_t>(std::max(-32768, std::min(s, 32767)));
            }
        }
    }

    // ---- On the game's task ----

    Voice* find(AudioMixerVoiceHandle handle) {
        if (handle.is_valid()) {
            for (Voice& voice : voices_) {
                if (voice.handle == handle && voice.state.load(std::memory_order_acquire) == playing && !voice.stop) {
                    return &voice;
                }
            }
        }
        return nullptr;
    }

    void aim(Voice& voice) {
        if (voice.own_gains) {
            return;
        }
        double left = 0.5, right = 0.5;
        if (voice.positional) {
            AudioMixerUtils::spatialize_voice_2_0(listener_, direction_, voice.place, left, right);
        }
        voice.left  = to_unit(static_cast<float>(left) * voice.gain);
        voice.right = to_unit(static_cast<float>(right) * voice.gain);
    }

    Opl3Type get_opl3_type() const override { return opl3_type_; }
    int      get_rate() const override { return BS_RATE; }
    int      get_channel_count() const override { return 2; }
    int      get_mix_size_ms() const override { return 3; }
    // Around the game's update of all places, in each frame: nothing to wait for.
    void     suspend_state() override {}
    void     resume_state() override {}
    void     set_mute(bool is) override { mute_ = is; }
    void     set_gain(double gain) override { gain_ = to_unit(static_cast<float>(gain)); }
    void     set_listener_r3_position(const AudioMixerListenerR3Position& place) override { listener_ = place; }
    void     set_listener_r3_orientation(const AudioMixerListenerR3Orientation& to) override { direction_ = to; }

    template <int count>
    static Decoder* take(Decoder (&list)[count]) {
        for (Decoder& d : list) {
            if (!d.used.load(std::memory_order_acquire)) {
                return &d;
            }
        }
        return nullptr;
    }

    AudioMixerVoiceHandle play_sound(const AudioMixerPlaySoundParam& param) override {
        const std::int64_t          start  = bs_now_us();
        const AudioMixerVoiceHandle handle = start_sound(param);
        bs_sound_start_longest             = std::max(bs_sound_start_longest, bs_now_us() - start);
        bs_sound_starts++;
        bs_sounds_lost += !handle.is_valid();
        return handle;
    }

    AudioMixerVoiceHandle start_sound(const AudioMixerPlaySoundParam& param) {
        Voice* voice = nullptr;
        for (Voice& v : voices_) {
            if (v.state.load(std::memory_order_acquire) == free_voice) {
                voice = &v;
                break;
            }
        }
        if (voice == nullptr || param.data == nullptr || param.data_size < 2) {
            return {};
        }
        Decoder* decoder = nullptr;
        switch (param.sound_type) {
            case SoundType::pcm: break;
            case SoundType::adlib_music:
                // The song before it may still have the only decoder.
                for (int i = 0; i < 100 && music_.used.load(std::memory_order_acquire); i++) {
                    bs_sleep_us(1000);
                }
                decoder = music_.used ? nullptr : &music_;
                break;
            case SoundType::adlib_sfx: decoder = take(adlib_); break;
            case SoundType::pc_speaker_sfx: decoder = take(speaker_); break;
            default: return {};
        }
        voice->decoder = nullptr;
        if (param.sound_type != SoundType::pcm) {
            if (decoder == nullptr || !decoder->decoder->initialize({param.data, param.data_size, BS_RATE})) {
                return {};
            }
            decoder->used  = true;
            voice->decoder = decoder->decoder.get();
        }
        voice->handle     = ++last_handle_;
        voice->type       = param.sound_type;
        voice->looping    = param.is_looping;
        voice->positional = param.is_r3;
        voice->own_gains  = false;
        voice->data       = static_cast<const std::uint8_t*>(param.data);
        voice->size       = static_cast<std::uint32_t>(std::min(param.data_size, 0xffff));
        voice->position   = 0;
        voice->gain       = 1;
        voice->place      = AudioMixerVoiceR3Position{AudioMixerR3Vector{}};
        voice->stop       = false;
        voice->paused     = false;
        voice->left = voice->right = unit / 2;
        voice->state.store(playing, std::memory_order_release);
        return voice->handle;
    }

    bool is_voice_playing(AudioMixerVoiceHandle handle) const override {
        return const_cast<Mixer*>(this)->find(handle) != nullptr;
    }
    void pause_voice(AudioMixerVoiceHandle handle) override {
        if (Voice* voice = find(handle)) {
            voice->paused = true;
        }
    }
    void resume_voice(AudioMixerVoiceHandle handle) override {
        if (Voice* voice = find(handle)) {
            voice->paused = false;
        }
    }
    void stop_voice(AudioMixerVoiceHandle handle) override {
        if (Voice* voice = find(handle)) {
            voice->stop = true;
        }
    }
    void set_voice_gain(AudioMixerVoiceHandle handle, double gain) override {
        if (Voice* voice = find(handle)) {
            voice->gain = static_cast<float>(gain);
            aim(*voice);
        }
    }
    void set_voice_r3_position(AudioMixerVoiceHandle handle, const AudioMixerVoiceR3Position& place) override {
        if (Voice* voice = find(handle)) {
            voice->place = place;
            aim(*voice);
        }
    }
    bool can_set_voice_output_gains() const override { return true; }
    void enable_set_voice_output_gains(AudioMixerVoiceHandle handle, bool is) override {
        if (Voice* voice = find(handle)) {
            voice->own_gains = is;
            aim(*voice);
        }
    }
    void set_voice_output_gains(AudioMixerVoiceHandle handle, AudioMixerOutputGains& gains) override {
        if (Voice* voice = find(handle)) {
            voice->left  = to_unit(static_cast<float>(gains[0]));
            voice->right = to_unit(static_cast<float>(gains[1]));
        }
    }
};

}  // namespace

AudioMixerUPtr make_port_mixer(const AudioMixerInitParam& param) { return std::make_unique<Mixer>(param); }

}  // namespace bstone

void bs_sound_fill(std::int16_t* stereo, int frames) {
    bstone::filling = true;
    if (bstone::Mixer* mixer = bstone::current) {
        mixer->mix(stereo, frames);
    } else {
        std::fill_n(stereo, frames * 2, std::int16_t{});
    }
    bstone::filling = false;
}
