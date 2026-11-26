#pragma once

// The single source of truth for every plugin parameter.
//
// A portable table (no JUCE types) drives:
//   * the JUCE AudioProcessorValueTreeState layout,
//   * the UI knob layout, ranges and value formatting,
//   * preset serialisation,
//   * host automation, MIDI learn and DAW program lists.
//
// Adding a parameter means adding one row to MKDUB_PARAM_LIST; the enum, the
// table, the value formatter and the JUCE layout all follow automatically.

#include "MkCommon.h"

#include <array>
#include <string>

namespace mkdub
{

enum class ParamGroup
{
    oscillator,
    filterEnvelope,
    voiceChord,
    echo,
    reverb,
    modFx,
    colour,
    master,
    modulation,
    matrix
};

struct ParamInfo
{
    const char* id;
    const char* name;
    float minValue;
    float maxValue;
    float defaultValue;
    float skew;    // JUCE NormalisableRange skew (1 = linear)
    int steps;     // number of discrete intervals, 0 = continuous
    const char* suffix;
    ParamGroup group;
    bool stepped() const noexcept { return steps > 0; }
    float interval() const noexcept { return steps > 0 ? (maxValue - minValue) / (float) steps : 0.0f; }
};

// clang-format off
#define MKDUB_PARAM_LIST(X)                                                                              \
    /*  enum name            id                label                 min      max      def    skew  steps  suffix  group */ \
    X(osc1Wave,             "osc1_wave",      "Wave 1",              0.0f,    1.0f,    0.34f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(osc1Level,            "osc1_level",     "Level 1",             0.0f,    1.0f,    0.80f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(osc1Pw,               "osc1_pw",        "Width 1",             0.05f,   0.95f,   0.50f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(osc1Oct,              "osc1_oct",       "Octave 1",           -3.0f,    3.0f,    0.0f,   1.0f, 6,     "oct",  ParamGroup::oscillator) \
    X(osc1Semi,             "osc1_semi",      "Semi 1",            -12.0f,   12.0f,    0.0f,   1.0f, 24,    "st",   ParamGroup::oscillator) \
    X(osc1Fine,             "osc1_fine",      "Fine 1",            -50.0f,   50.0f,    0.0f,   1.0f, 0,     "ct",   ParamGroup::oscillator) \
    X(osc2Wave,             "osc2_wave",      "Wave 2",              0.0f,    1.0f,    0.55f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(osc2Level,            "osc2_level",     "Level 2",             0.0f,    1.0f,    0.32f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(osc2Oct,              "osc2_oct",       "Octave 2",           -3.0f,    3.0f,   -1.0f,   1.0f, 6,     "oct",  ParamGroup::oscillator) \
    X(osc2Semi,             "osc2_semi",      "Semi 2",            -12.0f,   12.0f,    0.0f,   1.0f, 24,    "st",   ParamGroup::oscillator) \
    X(osc2Fine,             "osc2_fine",      "Fine 2",            -50.0f,   50.0f,    7.0f,   1.0f, 0,     "ct",   ParamGroup::oscillator) \
    X(fmAmount,             "fm_amount",      "FM Index",           0.0f,   10.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::oscillator) \
    X(fmRatio,              "fm_ratio",       "FM Ratio",           0.25f,   16.0f,    1.0f,   3.0f, 0,     "x",    ParamGroup::oscillator) \
    X(subLevel,             "sub_level",      "Sub",                0.0f,    1.0f,    0.35f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(subOct,               "sub_oct",        "Sub Oct",           -2.0f,   -1.0f,   -1.0f,   1.0f, 1,     "oct",  ParamGroup::oscillator) \
    X(noiseLevel,           "noise_level",    "Noise",              0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::oscillator) \
    X(noiseColor,           "noise_color",    "Noise Tilt",          0.0f,    1.0f,    0.45f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(ringMod,              "ring_mod",       "Ring Mod",           0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::oscillator) \
    X(unisonVoices,         "unison_voices",  "Unison",             1.0f,    8.0f,    1.0f,   1.0f, 7,     "",     ParamGroup::oscillator) \
    X(unisonDetune,         "unison_detune",  "Detune",             0.0f,   80.0f,   14.0f,   1.0f, 0,     "ct",   ParamGroup::oscillator) \
    X(unisonSpread,         "unison_spread",  "Spread",             0.0f,    1.0f,    0.55f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    X(drift,                "drift",          "Drift",              0.0f,    1.0f,    0.16f,  1.0f, 0,     "",     ParamGroup::oscillator) \
    \
    X(cutoff,               "cutoff",         "Cutoff",            20.0f, 20000.0f, 620.0f,  4.3f, 0,     "Hz",   ParamGroup::filterEnvelope) \
    X(resonance,            "resonance",      "Resonance",          0.0f,    1.0f,    0.24f,  1.0f, 0,     "",     ParamGroup::filterEnvelope) \
    X(filterDrive,          "filter_drive",   "Drive",              0.0f,   24.0f,    4.0f,   1.0f, 0,     "dB",   ParamGroup::filterEnvelope) \
    X(filterType,           "filter_type",    "Type",               0.0f,    5.0f,    0.0f,   1.0f, 5,     "",     ParamGroup::filterEnvelope) \
    X(keyTrack,             "key_track",      "Key Track",          0.0f,    1.0f,    0.40f,  1.0f, 0,     "",     ParamGroup::filterEnvelope) \
    X(envAmount,            "env_amount",     "Env Amount",        -1.0f,    1.0f,    0.38f,  1.0f, 0,     "",     ParamGroup::filterEnvelope) \
    X(filterEnvA,           "fenv_attack",    "F Attack",           0.001f,  8.0f,    0.005f, 3.2f, 0,     "s",    ParamGroup::filterEnvelope) \
    X(filterEnvD,           "fenv_decay",     "F Decay",            0.005f, 12.0f,    0.55f,  2.6f, 0,     "s",    ParamGroup::filterEnvelope) \
    X(filterEnvS,           "fenv_sustain",   "F Sustain",          0.0f,    1.0f,    0.30f,  1.0f, 0,     "",     ParamGroup::filterEnvelope) \
    X(filterEnvR,           "fenv_release",   "F Release",          0.005f, 12.0f,    0.60f,  2.6f, 0,     "s",    ParamGroup::filterEnvelope) \
    X(ampEnvA,              "aenv_attack",    "Attack",             0.001f,  8.0f,    0.008f, 3.2f, 0,     "s",    ParamGroup::filterEnvelope) \
    X(ampEnvD,              "aenv_decay",     "Decay",              0.005f, 12.0f,    0.70f,  2.6f, 0,     "s",    ParamGroup::filterEnvelope) \
    X(ampEnvS,              "aenv_sustain",   "Sustain",            0.0f,    1.0f,    0.78f,  1.0f, 0,     "",     ParamGroup::filterEnvelope) \
    X(ampEnvR,              "aenv_release",   "Release",            0.005f, 15.0f,    0.95f,  2.6f, 0,     "s",    ParamGroup::filterEnvelope) \
    \
    X(polyMode,             "poly_mode",      "Mode",               0.0f,    2.0f,    0.0f,   1.0f, 2,     "",     ParamGroup::voiceChord) \
    X(polyphony,            "polyphony",      "Polyphony",          1.0f,   12.0f,    8.0f,   1.0f, 11,    "",     ParamGroup::voiceChord) \
    X(glideTime,            "glide_time",     "Glide",              0.0f,    2.0f,    0.0f,   3.0f, 0,     "s",    ParamGroup::voiceChord) \
    X(pitchBendRange,       "bend_range",     "Bend Rng",           0.0f,   24.0f,    2.0f,   1.0f, 24,    "st",   ParamGroup::voiceChord) \
    X(velSens,              "vel_sens",       "Vel Sens",           0.0f,    1.0f,    0.55f,  1.0f, 0,     "",     ParamGroup::voiceChord) \
    X(transpose,            "transpose",      "Transpose",        -24.0f,   24.0f,    0.0f,   1.0f, 48,    "st",   ParamGroup::voiceChord) \
    X(chordOn,              "chord_on",       "Chord",              0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::voiceChord) \
    X(chordType,            "chord_type",     "Chord Type",         0.0f,    7.0f,    0.0f,   1.0f, 7,     "",     ParamGroup::voiceChord) \
    X(chordOctaves,         "chord_octaves",  "Chord Oct",          0.0f,    2.0f,    1.0f,   1.0f, 2,     "",     ParamGroup::voiceChord) \
    X(chordStrum,           "chord_strum",    "Strum",              0.0f,    1.0f,    0.22f,  1.0f, 0,     "",     ParamGroup::voiceChord) \
    X(chordInversion,       "chord_inv",      "Inversion",          0.0f,    3.0f,    0.0f,   1.0f, 3,     "",     ParamGroup::voiceChord) \
    X(chordSpread,          "chord_spread",   "Chord Pan",         -1.0f,    1.0f,    0.35f,  1.0f, 0,     "",     ParamGroup::voiceChord) \
    \
    X(echoTime,             "echo_time",      "Echo Time",         10.0f, 2000.0f,  380.0f,  1.85f, 0,     "ms",   ParamGroup::echo) \
    X(echoSync,             "echo_sync",      "Sync",               0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::echo) \
    X(echoDiv,              "echo_div",       "Division",           0.0f,   11.0f,    8.0f,   1.0f, 11,    "",     ParamGroup::echo) \
    X(echoFeedback,         "echo_feedback",  "Feedback",           0.0f,    1.15f,   0.62f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(echoSend,             "echo_send",      "Delay Send",         0.0f,    1.0f,    0.38f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(echoReturn,           "echo_return",    "Delay Return",       0.0f,    1.2f,    0.72f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(echoTone,             "echo_tone",      "Tone",               0.0f,    1.0f,    0.42f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(echoDrive,            "echo_drive",     "Feedback Drive",     0.0f,    1.0f,    0.28f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(echoMode,             "echo_mode",      "Machine",            0.0f,    3.0f,    0.0f,   1.0f, 3,     "",     ParamGroup::echo) \
    X(echoHeads,            "echo_heads",     "Heads",              1.0f,    7.0f,    5.0f,   1.0f, 6,     "",     ParamGroup::echo) \
    X(headSpread,           "head_spread",    "Head Spacing",       0.0f,    1.0f,    0.62f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(tapeAge,              "tape_age",       "Tape Age",           0.0f,    1.0f,    0.32f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(wowFlutter,           "wow_flutter",    "Wow Flutter",        0.0f,    1.0f,    0.22f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(echoWidth,            "echo_width",     "Echo Width",         0.0f,    1.0f,    0.70f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(dubDepth,             "dub_depth",      "Dub Depth",          0.0f,    1.0f,    0.42f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(infiniteEcho,         "infinite_echo",  "Infinite",           0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::echo) \
    X(freeze,               "freeze",         "Freeze",             0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::echo) \
    X(dubFilterMode,        "dub_flt_mode",   "Filter Mode",        0.0f,    2.0f,    0.0f,   1.0f, 2,     "",     ParamGroup::echo) \
    X(dubFilterCutoff,      "dub_flt_cutoff", "Dub Filter",      30.0f, 18000.0f, 12000.0f, 4.3f, 0,     "Hz",   ParamGroup::echo) \
    X(dubFilterReso,        "dub_flt_reso",   "Dub Reso",           0.0f,    1.0f,    0.15f,  1.0f, 0,     "",     ParamGroup::echo) \
    X(dubFilterLfo,         "dub_flt_lfo",    "Dub Sweep",          0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::echo) \
    X(dubFilterRate,        "dub_flt_rate",   "Sweep Rate",         0.02f,  12.0f,    0.16f,  3.0f, 0,     "Hz",   ParamGroup::echo) \
    \
    X(reverbMode,           "reverb_mode",    "Reverb Type",        0.0f,    2.0f,    0.0f,   1.0f, 2,     "",     ParamGroup::reverb) \
    X(reverbSend,           "reverb_send",    "Reverb Send",        0.0f,    1.0f,    0.22f,  1.0f, 0,     "",     ParamGroup::reverb) \
    X(reverbReturn,         "reverb_return",  "Reverb Return",      0.0f,    1.0f,    0.55f,  1.0f, 0,     "",     ParamGroup::reverb) \
    X(reverbSize,           "reverb_size",    "Size",               0.0f,    1.0f,    0.62f,  1.0f, 0,     "",     ParamGroup::reverb) \
    X(reverbDamp,           "reverb_damp",    "Damping",            0.0f,    1.0f,    0.48f,  1.0f, 0,     "",     ParamGroup::reverb) \
    X(reverbPreDelay,       "reverb_predelay", "Pre-Delay",         0.0f,  200.0f,   18.0f,   2.0f, 0,     "ms",   ParamGroup::reverb) \
    X(reverbShimmer,        "reverb_shimmer", "Shimmer",            0.0f,    1.0f,    0.20f,  1.0f, 0,     "",     ParamGroup::reverb) \
    X(reverbWidth,          "reverb_width",   "Width",              0.0f,    1.0f,    0.85f,  1.0f, 0,     "",     ParamGroup::reverb) \
    X(reverbMod,            "reverb_mod",     "Modulation",         0.0f,    1.0f,    0.30f,  1.0f, 0,     "",     ParamGroup::reverb) \
    \
    X(chorusRate,           "chorus_rate",    "Chorus Rate",        0.02f,   8.0f,    0.32f,  3.0f, 0,     "Hz",   ParamGroup::modFx) \
    X(chorusDepth,          "chorus_depth",   "Chorus Depth",       0.0f,    1.0f,    0.42f,  1.0f, 0,     "",     ParamGroup::modFx) \
    X(chorusMix,            "chorus_mix",     "Chorus Mix",         0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modFx) \
    X(phaserRate,           "phaser_rate",    "Phaser Rate",        0.02f,   8.0f,    0.20f,  3.0f, 0,     "Hz",   ParamGroup::modFx) \
    X(phaserDepth,          "phaser_depth",   "Phaser Depth",       0.0f,    1.0f,    0.62f,  1.0f, 0,     "",     ParamGroup::modFx) \
    X(phaserFeedback,       "phaser_fb",      "Phaser FB",          0.0f,    0.95f,   0.45f,  1.0f, 0,     "",     ParamGroup::modFx) \
    X(phaserMix,            "phaser_mix",     "Phaser Mix",         0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modFx) \
    X(flangerRate,          "flanger_rate",   "Flanger Rate",       0.02f,   8.0f,    0.16f,  3.0f, 0,     "Hz",   ParamGroup::modFx) \
    X(flangerDepth,         "flanger_depth",  "Flanger Depth",      0.0f,    1.0f,    0.50f,  1.0f, 0,     "",     ParamGroup::modFx) \
    X(flangerFeedback,      "flanger_fb",     "Flanger FB",         0.0f,    0.95f,   0.38f,  1.0f, 0,     "",     ParamGroup::modFx) \
    X(flangerMix,           "flanger_mix",    "Flanger Mix",        0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modFx) \
    X(vibratoRate,          "vibrato_rate",   "Vibrato Rate",       0.05f,   12.0f,    5.2f,   2.0f, 0,     "Hz",   ParamGroup::modFx) \
    X(vibratoDepth,         "vibrato_depth",  "Vibrato Depth",      0.0f,    1.0f,    0.35f,  1.0f, 0,     "",     ParamGroup::modFx) \
    X(vibratoMix,           "vibrato_mix",    "Vibrato Mix",        0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modFx) \
    \
    X(satDrive,             "sat_drive",      "Drive",              0.0f,   36.0f,    3.0f,   1.0f, 0,     "dB",   ParamGroup::colour) \
    X(satType,              "sat_type",       "Circuit",            0.0f,    3.0f,    0.0f,   1.0f, 3,     "",     ParamGroup::colour) \
    X(satMix,               "sat_mix",        "Saturate",           0.0f,    1.0f,    0.22f,  1.0f, 0,     "",     ParamGroup::colour) \
    X(crushBits,            "crush_bits",     "Bits",               4.0f,   16.0f,   16.0f,   1.0f, 12,    "bit",  ParamGroup::colour) \
    X(crushRate,            "crush_rate",     "Crush Rate",      500.0f, 48000.0f, 48000.0f, 3.0f, 0,     "Hz",   ParamGroup::colour) \
    X(crushMix,             "crush_mix",      "Bit Crush",          0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::colour) \
    X(shiftHz,              "shift_hz",       "Frequency Shift", -1000.0f, 1000.0f,   0.0f,   1.0f, 0,     "Hz",   ParamGroup::colour) \
    X(shiftMix,             "shift_mix",      "Shifter Mix",        0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::colour) \
    X(stereoWidth,          "stereo_width",   "Stereo Width",       0.0f,    2.0f,    1.0f,   1.0f, 0,     "",     ParamGroup::colour) \
    X(bassMono,             "bass_mono",      "Bass Mono",          0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::colour) \
    \
    X(masterGain,           "master_gain",    "Master",           -24.0f,   12.0f,    0.0f,   1.0f, 0,     "dB",   ParamGroup::master) \
    X(killSwitch,           "kill_switch",    "Kill",               0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::master) \
    X(limiterOn,            "limiter_on",     "Limiter",            0.0f,    1.0f,    1.0f,   1.0f, 1,     "",     ParamGroup::master) \
    X(oversample,           "oversample",     "Oversample",         0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::master) \
    X(masterTune,           "master_tune",    "Tuning",           430.0f,  450.0f,  440.0f,   1.0f, 0,     "Hz",   ParamGroup::master) \
    \
    X(lfo1Shape,            "lfo1_shape",     "LFO1 Shape",         0.0f,    5.0f,    0.0f,   1.0f, 5,     "",     ParamGroup::modulation) \
    X(lfo1Rate,             "lfo1_rate",      "LFO1 Rate",          0.01f,  30.0f,    0.45f,  3.5f, 0,     "Hz",   ParamGroup::modulation) \
    X(lfo1Sync,             "lfo1_sync",      "LFO1 Sync",          0.0f,    1.0f,    1.0f,   1.0f, 1,     "",     ParamGroup::modulation) \
    X(lfo1Div,              "lfo1_div",       "LFO1 Div",           0.0f,   11.0f,    8.0f,   1.0f, 11,    "",     ParamGroup::modulation) \
    X(lfo2Shape,            "lfo2_shape",     "LFO2 Shape",         0.0f,    5.0f,    1.0f,   1.0f, 5,     "",     ParamGroup::modulation) \
    X(lfo2Rate,             "lfo2_rate",      "LFO2 Rate",          0.01f,  30.0f,    0.18f,  3.5f, 0,     "Hz",   ParamGroup::modulation) \
    X(lfo2Sync,             "lfo2_sync",      "LFO2 Sync",          0.0f,    1.0f,    1.0f,   1.0f, 1,     "",     ParamGroup::modulation) \
    X(lfo2Div,              "lfo2_div",       "LFO2 Div",           0.0f,   11.0f,    6.0f,   1.0f, 11,    "",     ParamGroup::modulation) \
    X(lfo3Shape,            "lfo3_shape",     "LFO3 Shape",         0.0f,    5.0f,    4.0f,   1.0f, 5,     "",     ParamGroup::modulation) \
    X(lfo3Rate,             "lfo3_rate",      "LFO3 Rate",          0.01f,  30.0f,    2.4f,   3.5f, 0,     "Hz",   ParamGroup::modulation) \
    X(lfo3Sync,             "lfo3_sync",      "LFO3 Sync",          0.0f,    1.0f,    0.0f,   1.0f, 1,     "",     ParamGroup::modulation) \
    X(lfo3Div,              "lfo3_div",       "LFO3 Div",           0.0f,   11.0f,    8.0f,   1.0f, 11,    "",     ParamGroup::modulation) \
    X(randomAmount,         "random_amount",  "Random",             0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modulation) \
    X(randomRate,           "random_rate",    "Random Rate",        0.05f,  20.0f,    2.0f,   3.0f, 0,     "Hz",   ParamGroup::modulation) \
    X(envFollowAmount,      "env_follow",     "Env Follow",         0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modulation) \
    X(modDepthFilter,       "mod_depth_filter", "LFO>Filter",       0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modulation) \
    X(modDepthPitch,        "mod_depth_pitch", "LFO>Pitch",         0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modulation) \
    X(modDepthDelay,        "mod_depth_delay", "LFO>Delay",         0.0f,    1.0f,    0.22f,  1.0f, 0,     "",     ParamGroup::modulation) \
    X(modDepthAmp,          "mod_depth_amp",  "LFO>Tremolo",        0.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::modulation) \
    \
    X(matrixSrc1,           "matrix_src1",    "Slot 1 Source",      0.0f,   10.0f,    0.0f,   1.0f, 10,    "",     ParamGroup::matrix) \
    X(matrixDst1,           "matrix_dst1",    "Slot 1 Target",      0.0f,   17.0f,    0.0f,   1.0f, 17,    "",     ParamGroup::matrix) \
    X(matrixAmt1,           "matrix_amt1",    "Slot 1 Amount",     -1.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::matrix) \
    X(matrixSrc2,           "matrix_src2",    "Slot 2 Source",      0.0f,   10.0f,    0.0f,   1.0f, 10,    "",     ParamGroup::matrix) \
    X(matrixDst2,           "matrix_dst2",    "Slot 2 Target",      0.0f,   17.0f,    0.0f,   1.0f, 17,    "",     ParamGroup::matrix) \
    X(matrixAmt2,           "matrix_amt2",    "Slot 2 Amount",     -1.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::matrix) \
    X(matrixSrc3,           "matrix_src3",    "Slot 3 Source",      0.0f,   10.0f,    0.0f,   1.0f, 10,    "",     ParamGroup::matrix) \
    X(matrixDst3,           "matrix_dst3",    "Slot 3 Target",      0.0f,   17.0f,    0.0f,   1.0f, 17,    "",     ParamGroup::matrix) \
    X(matrixAmt3,           "matrix_amt3",    "Slot 3 Amount",     -1.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::matrix) \
    X(matrixSrc4,           "matrix_src4",    "Slot 4 Source",      0.0f,   10.0f,    0.0f,   1.0f, 10,    "",     ParamGroup::matrix) \
    X(matrixDst4,           "matrix_dst4",    "Slot 4 Target",      0.0f,   17.0f,    0.0f,   1.0f, 17,    "",     ParamGroup::matrix) \
    X(matrixAmt4,           "matrix_amt4",    "Slot 4 Amount",     -1.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::matrix) \
    X(matrixSrc5,           "matrix_src5",    "Slot 5 Source",      0.0f,   10.0f,    0.0f,   1.0f, 10,    "",     ParamGroup::matrix) \
    X(matrixDst5,           "matrix_dst5",    "Slot 5 Target",      0.0f,   17.0f,    0.0f,   1.0f, 17,    "",     ParamGroup::matrix) \
    X(matrixAmt5,           "matrix_amt5",    "Slot 5 Amount",     -1.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::matrix) \
    X(matrixSrc6,           "matrix_src6",    "Slot 6 Source",      0.0f,   10.0f,    0.0f,   1.0f, 10,    "",     ParamGroup::matrix) \
    X(matrixDst6,           "matrix_dst6",    "Slot 6 Target",      0.0f,   17.0f,    0.0f,   1.0f, 17,    "",     ParamGroup::matrix) \
    X(matrixAmt6,           "matrix_amt6",    "Slot 6 Amount",     -1.0f,    1.0f,    0.0f,   1.0f, 0,     "",     ParamGroup::matrix)
// clang-format on

enum class Param : int
{
#define MKDUB_ENUM_ENTRY(name, ...) name,
    MKDUB_PARAM_LIST (MKDUB_ENUM_ENTRY)
#undef MKDUB_ENUM_ENTRY
        count
};

constexpr int kNumParams = (int) Param::count;
constexpr int kNumMatrixSlots = 6;

const ParamInfo& paramInfo (Param p) noexcept;
const ParamInfo& paramInfo (int index) noexcept;
int paramIndexOfId (const char* id) noexcept;

constexpr int indexOf (Param p) noexcept { return (int) p; }

// Normalised (0..1) <-> real value, matching juce::NormalisableRange's skew law
// so the core and the host automation agree exactly.
float normalisedToValue (const ParamInfo& info, float norm) noexcept;
float valueToNormalised (const ParamInfo& info, float value) noexcept;

// Human readable value, e.g. "380 ms", "1/4", "Spring".
std::string formatParamValue (Param p, float value);

// Discrete option tables (also used to build UI menus and value strings).
extern const char* const kFilterTypeNames[6];
extern const char* const kPolyModeNames[3];
extern const char* const kChordTypeNames[8];
extern const char* const kEchoModeNames[4];
extern const char* const kReverbModeNames[3];
extern const char* const kSatTypeNames[4];
extern const char* const kLfoShapeNames[6];
extern const char* const kDubFilterModeNames[3];
extern const char* const kModSourceNames[11];
extern const char* const kModDestNames[18];

extern const char* const kDivisionNames[12];
extern const double kDivisionBeats[12]; // quarter-note multiples

// Options for any discretely stepped parameter (for combo boxes / menus).
int numOptions (Param p) noexcept;
const char* optionName (Param p, int index) noexcept;
int currentOption (Param p, float value) noexcept;

} // namespace mkdub
