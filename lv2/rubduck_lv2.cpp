// RubDuck LV2 instrument — portable rd::Engine / rd::EngineV1 for Jalv / Zynthian.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "lv2/atom/atom.h"
#include "lv2/atom/util.h"
#include "lv2/core/lv2.h"
#include "lv2/midi/midi.h"
#include "lv2/urid/urid.h"

#include "rd/Engine.h"
#include "rd/EngineV1.h"
#include "rd/Mixing.h"

#define RUBDUCK_URI "https://github.com/00GhostRadio/rubberduck-revival-lv2#rubduck"

enum Port {
    pOutL = 0,
    pOutR,
    pMidiIn,
    pVolume,
    pCutoff,
    pResonance,
    pAccent,
    pTune,
    pDecay,
    pAttack,
    pEngine,
    pSource,
    pPattern,
    pPlay,
    pBpm,
    pModulation,
    pDistGain
};

enum class Source : int { Patterns = 0, MidiNotes = 1 };

struct RubDuck {
    const LV2_Atom_Sequence* midi_in = nullptr;
    float *out_l = nullptr, *out_r = nullptr;
    const float *volume = nullptr, *cutoff = nullptr, *resonance = nullptr, *accent = nullptr;
    const float *tune = nullptr, *decay = nullptr, *attack = nullptr, *engine_sel = nullptr;
    const float *source = nullptr, *pattern = nullptr, *play = nullptr, *bpm = nullptr;
    const float *modulation = nullptr, *dist_gain = nullptr;

    LV2_URID_Map* map = nullptr;
    LV2_URID midi_event = 0;

    double host_rate = 44100.0;
    double resample_phase = 0.0;

    rd::Engine engine_v2;
    rd::EngineV1 engine_v1;
    bool v1_active = true;

    std::vector<float> fifo;
    size_t fifo_read = 0;
    std::vector<int16_t> block_buf;
    std::vector<int> held;

    int last_pattern = -1;
    bool was_playing = false;

    static constexpr int kMidiToPatternNote = 24;
    static constexpr int kAccentVelocity = 100;
    static constexpr int kPatternSelectLow = 36;
};

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static void apply_params(RubDuck* self)
{
    const int vol = clampi((int)std::lround(*self->volume), 0, 255);
    const int cut = clampi((int)std::lround(*self->cutoff), 0, 255);
    const int res = clampi((int)std::lround(*self->resonance), 0, 255);
    const int acc = clampi((int)std::lround(*self->accent), 0, 255);
    const int tun = clampi((int)std::lround(*self->tune), -128, 127);
    const int dec = clampi((int)std::lround(*self->decay), 0, 255);
    const int atk = clampi((int)std::lround(*self->attack), 0, 255);
    const int mod = clampi((int)std::lround(*self->modulation), 0, 255);
    const int dist = clampi((int)std::lround(*self->dist_gain), 0, 255);
    const float bpm = *self->bpm;

    self->v1_active = ((int)std::lround(*self->engine_sel) == 0);

    if (self->v1_active) {
        auto& P = self->engine_v1.params;
        P.volume = vol;
        P.cutoff = cut;
        P.resonance = res;
        P.accent = acc;
        P.tune = tun;
        P.decay = dec;
        P.attack = atk;
        P.modulation = mod;
        P.distortionAmount = dist;
        self->engine_v1.setTempo(bpm);
    } else {
        auto& P = self->engine_v2.params;
        P.volume = vol;
        P.cutoff = cut;
        P.resonance = res;
        P.accent = acc;
        P.tune = tun;
        P.decay = dec;
        P.attack = atk;
        P.modulation = mod;
        P.distortionGain = dist;
        self->engine_v2.setTempo(bpm);
    }

    const int pat = clampi((int)std::lround(*self->pattern), 0, rd::kNumPatterns - 1);
    if (pat != self->last_pattern) {
        self->last_pattern = pat;
        self->engine_v1.selectPattern(pat);
        self->engine_v2.selectPattern(pat);
    }
}

static void note_on(RubDuck* self, int note, int vel, bool legato)
{
    const bool accent = vel >= RubDuck::kAccentVelocity;
    if (self->v1_active)
        self->engine_v1.noteOn(note + RubDuck::kMidiToPatternNote, accent, legato);
    else
        self->engine_v2.noteOn(note + RubDuck::kMidiToPatternNote, accent, legato);
}

static void handle_midi(RubDuck* self, const uint8_t* msg, uint32_t size)
{
    if (size < 1)
        return;
    const uint8_t status = msg[0] & 0xf0;
    const Source src = static_cast<Source>((int)std::lround(*self->source));

    if (status == 0xc0 && size >= 2) {
        const int pc = msg[1] & 0x7f;
        if (pc < rd::kNumPatterns) {
            self->last_pattern = pc;
            self->engine_v1.selectPattern(pc);
            self->engine_v2.selectPattern(pc);
        }
        return;
    }

    if (src == Source::Patterns) {
        if (status == 0x90 && size >= 3 && msg[2] > 0) {
            const int index = (int)msg[1] - RubDuck::kPatternSelectLow;
            if (index >= 0 && index < rd::kNumPatterns) {
                self->last_pattern = index;
                self->engine_v1.selectPattern(index);
                self->engine_v2.selectPattern(index);
            }
        }
        return;
    }

    if (status == 0x90 && size >= 3 && msg[2] > 0) {
        const int note = msg[1] & 0x7f;
        const bool legato = !self->held.empty();
        self->held.erase(std::remove(self->held.begin(), self->held.end(), note), self->held.end());
        self->held.push_back(note);
        note_on(self, note, msg[2], legato);
    } else if ((status == 0x80 && size >= 2) || (status == 0x90 && size >= 3 && msg[2] == 0)) {
        const int note = msg[1] & 0x7f;
        const bool was_last = !self->held.empty() && self->held.back() == note;
        self->held.erase(std::remove(self->held.begin(), self->held.end(), note), self->held.end());
        if (self->held.empty()) {
            self->engine_v1.noteOff();
            self->engine_v2.noteOff();
        } else if (was_last) {
            note_on(self, self->held.back(), 64, true);
        }
    } else if (status == 0xb0 && size >= 3 && (msg[1] == 123 || msg[1] == 120)) {
        self->held.clear();
        self->engine_v1.noteOff();
        self->engine_v2.noteOff();
    }
}

static void render_one_block(RubDuck* self, bool pattern_playing)
{
    apply_params(self);
    self->engine_v1.setRunning(pattern_playing);
    self->engine_v2.setRunning(pattern_playing);

    if (self->v1_active) {
        const unsigned n = rd::kBlockSizeV1;
        if (self->block_buf.size() < n)
            self->block_buf.resize(n);
        self->engine_v1.render(self->block_buf.data(), 1);
        rd::EngineV1::applyVolume(self->block_buf.data(), n, self->engine_v1.params.volume);
        for (unsigned i = 0; i < n; ++i)
            self->fifo.push_back(self->block_buf[i] * (1.0f / 32768.0f));
    } else {
        const unsigned n = rd::kBlockSize;
        if (self->block_buf.size() < n)
            self->block_buf.resize(n);
        self->engine_v2.render(self->block_buf.data(), 1);
        uint32_t gain = static_cast<uint32_t>(self->engine_v2.params.volume) << 7;
        if (gain <= 0x7f)
            std::fill(self->block_buf.begin(), self->block_buf.begin() + (std::ptrdiff_t)n, int16_t{0});
        else
            rd::mix::applyGain(self->block_buf.data(), n, gain);
        for (unsigned i = 0; i < n; ++i)
            self->fifo.push_back(self->block_buf[i] * (1.0f / 32768.0f));
    }
}

static LV2_Handle instantiate(const LV2_Descriptor*, double rate, const char*,
                              const LV2_Feature* const* features)
{
    auto* self = new RubDuck();
    self->host_rate = rate > 0.0 ? rate : 44100.0;
    for (int i = 0; features[i]; ++i) {
        if (!std::strcmp(features[i]->URI, LV2_URID__map))
            self->map = (LV2_URID_Map*)features[i]->data;
    }
    if (!self->map) {
        delete self;
        return nullptr;
    }
    self->midi_event = self->map->map(self->map->handle, LV2_MIDI__MidiEvent);
    self->engine_v1.rewind();
    self->engine_v2.rewind();
    return self;
}

static void connect_port(LV2_Handle instance, uint32_t port, void* data)
{
    auto* self = (RubDuck*)instance;
    switch (port) {
    case pOutL: self->out_l = (float*)data; break;
    case pOutR: self->out_r = (float*)data; break;
    case pMidiIn: self->midi_in = (const LV2_Atom_Sequence*)data; break;
    case pVolume: self->volume = (const float*)data; break;
    case pCutoff: self->cutoff = (const float*)data; break;
    case pResonance: self->resonance = (const float*)data; break;
    case pAccent: self->accent = (const float*)data; break;
    case pTune: self->tune = (const float*)data; break;
    case pDecay: self->decay = (const float*)data; break;
    case pAttack: self->attack = (const float*)data; break;
    case pEngine: self->engine_sel = (const float*)data; break;
    case pSource: self->source = (const float*)data; break;
    case pPattern: self->pattern = (const float*)data; break;
    case pPlay: self->play = (const float*)data; break;
    case pBpm: self->bpm = (const float*)data; break;
    case pModulation: self->modulation = (const float*)data; break;
    case pDistGain: self->dist_gain = (const float*)data; break;
    default: break;
    }
}

static void activate(LV2_Handle instance)
{
    auto* self = (RubDuck*)instance;
    self->fifo.clear();
    self->fifo_read = 0;
    self->resample_phase = 0.0;
    self->held.clear();
    self->was_playing = false;
    self->engine_v1.rewind();
    self->engine_v2.rewind();
}

static void run(LV2_Handle instance, uint32_t n_samples)
{
    auto* self = (RubDuck*)instance;
    if (!self->out_l || !self->out_r || !self->volume || !self->cutoff || !self->source || !self->play)
        return;

    const Source src = static_cast<Source>((int)std::lround(*self->source));
    const bool play = (*self->play) >= 0.5f;
    const bool pattern_playing = (src == Source::Patterns) && play;

    if (pattern_playing && !self->was_playing) {
        self->engine_v1.rewind();
        self->engine_v2.rewind();
    }
    self->was_playing = pattern_playing;

    if (self->midi_in) {
        LV2_ATOM_SEQUENCE_FOREACH(self->midi_in, ev) {
            if (ev->body.type == self->midi_event)
                handle_midi(self, (const uint8_t*)(ev + 1), ev->body.size);
        }
    }

    const double ratio = (double)rd::kSampleRate / self->host_rate;
    const size_t need = (size_t)std::ceil(n_samples * ratio) + 8;
    while (self->fifo.size() - self->fifo_read < need)
        render_one_block(self, pattern_playing);

    for (uint32_t i = 0; i < n_samples; ++i) {
        const double x = (double)self->fifo_read + self->resample_phase;
        const size_t i0 = (size_t)x;
        const size_t i1 = i0 + 1;
        const float frac = (float)(x - (double)i0);
        const float s0 = self->fifo[i0];
        const float s1 = (i1 < self->fifo.size()) ? self->fifo[i1] : s0;
        const float s = s0 + (s1 - s0) * frac;
        self->out_l[i] = s;
        self->out_r[i] = s;
        self->resample_phase += ratio;
        while (self->resample_phase >= 1.0) {
            self->resample_phase -= 1.0;
            ++self->fifo_read;
        }
    }

    if (self->fifo_read > 256) {
        self->fifo.erase(self->fifo.begin(), self->fifo.begin() + (std::ptrdiff_t)self->fifo_read);
        self->fifo_read = 0;
    }
}

static void cleanup(LV2_Handle instance)
{
    delete (RubDuck*)instance;
}

static const LV2_Descriptor descriptor = {RUBDUCK_URI, instantiate, connect_port, activate,
                                          run,         nullptr,     cleanup,      nullptr};

LV2_SYMBOL_EXPORT
const LV2_Descriptor* lv2_descriptor(uint32_t index)
{
    return index == 0 ? &descriptor : nullptr;
}
