#include "FactoryPresets.h"

// =======================================================================================
//  The factory library.
//
//  Every value is in real units, exactly as the control shows it (per cent as 0 .. 100,
//  seconds, Hz, semitones, dB; keys are 0 or 1, selectors take the index of the choice),
//  and a preset lists only what differs from the defaults in Params.cpp.
//
//  rev_algo    0 Large Hall  1 Cathedral  2 Infinite Space  3 Cloud  4 Bloom
//              5 Shimmer Chamber  6 Dark Ambient  7 Vintage Plate  8 Frozen Atmosphere
//  gr_mode     0 Smooth  1 Scattered  2 Frozen  3 Reverse  4 Rhythmic  5 Random  6 Atmospheric
//  routing     0 Parallel  1 Cascade  2 Post-Reverb
//  order       Cascade only: 0 is Cloud > Granular > Reverse > Spectral, then the permutations in order
//  lfoN_shape  0 Sine  1 Triangle  2 Square  3 Saw  4 Random  5 Stepped  6 Custom
//  lfoN_div    0 8 Bars  1 4 Bars  2 2 Bars  3 1 Bar  4 1/2  5 1/4  6 1/8  7 1/16  8 1/4T  9 1/8T  10 1/4.  11 1/8.
//  rv_div      0 1/16  1 1/8  2 1/8.  3 1/4  4 1/4.  5 1/2  6 1/1  7 2/1
//  ev_bars     0 1 Bar  1 2 Bars  2 4 Bars  3 8 Bars  4 16 Bars  5 32 Bars  6 64 Bars
//
//  MORPH presets: the values are corner A (top left of the pad, which is where they start);
//  .b / .c / .d give the other three corners as changes against A, and list only parameters
//  that take part in MORPH. A generator that only a corner brings in is switched on in the
//  preset and kept at level 0 in corner A.
// =======================================================================================

namespace vox
{

namespace
{
    /** Builds one preset, a call at a time. */
    struct B
    {
        FactoryPreset p {};

        B (const char* name, const char* category, const char* description)
        {
            p.name = name;
            p.category = category;
            p.description = description;
        }

        B& set (const char* id, float v)    { p.values.push_back ({ id, v }); return *this; }
        B& evolve (const char* shape)       { p.evolveShape = shape; return *this; }
        B& b (const char* id, float v)      { p.morphB.push_back ({ id, v }); return *this; }
        B& c (const char* id, float v)      { p.morphC.push_back ({ id, v }); return *this; }
        B& d (const char* id, float v)      { p.morphD.push_back ({ id, v }); return *this; }

        /** One layer of the Octave Cloud (1 .. 8): pitch in semitones, level and pan in per cent. */
        B& layer (int n, float pitch, float level, float pan)
        {
            static const char* const ids[8][3] =
            {
                { "cl1_pitch", "cl1_level", "cl1_pan" },
                { "cl2_pitch", "cl2_level", "cl2_pan" },
                { "cl3_pitch", "cl3_level", "cl3_pan" },
                { "cl4_pitch", "cl4_level", "cl4_pan" },
                { "cl5_pitch", "cl5_level", "cl5_pan" },
                { "cl6_pitch", "cl6_level", "cl6_pan" },
                { "cl7_pitch", "cl7_level", "cl7_pan" },
                { "cl8_pitch", "cl8_level", "cl8_pan" }
            };

            const auto& row = ids[(n - 1) & 7];
            return set (row[0], pitch).set (row[1], level).set (row[2], pan);
        }
    };

    // ===================================================================================
    //  ETHEREAL VOCALS
    // ===================================================================================
    void ethereal (std::vector<FactoryPreset>& v)
    {
        // (the first preset of the library: what a new instance loads)
        v.push_back (B ("Angel Voice", "Ethereal Vocals", "Octave shimmer over a lush hall: the classic halo, safe on any voice")
            .set ("shimmer", 58.0f).set ("space", 64.0f).set ("decay", 6.2f).set ("diffusion", 84.0f).set ("width", 135.0f).set ("modulation", 36.0f)
            .set ("rev_predelay", 32.0f).set ("rev_density", 80.0f).set ("rev_damping", 9500.0f).set ("rev_high_decay", 0.68f).set ("rev_early", 24.0f)
            .set ("sh_tone", 9000.0f).set ("sh_low_cut", 220.0f).set ("sh_grain", 110.0f)
            .set ("st_low_width", 60.0f).set ("tn_hp", 130.0f).set ("eq4_gain", 1.5f)
            .set ("duck", 15.0f).set ("duck_release", 320.0f)
            .p);

        v.push_back (B ("Heavenly Choir", "Ethereal Vocals", "Eight voices around yours in a cathedral. MORPH: choir, angels, monks, fifths")
            .set ("mix", 40.0f).set ("shimmer", 35.0f).set ("space", 70.0f).set ("decay", 7.5f).set ("width", 150.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 40.0f).set ("rev_damping", 7000.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 75.0f).set ("cl_send", 70.0f).set ("cl_lower", 60.0f).set ("cl_fifth", 35.0f)
            .set ("cl_density", 8.0f).set ("cl_spread", 100.0f).set ("cl_random", 40.0f).set ("cl_mod", 30.0f).set ("cl_mod_rate", 0.35f)
            .layer (1, 0.0f, 100.0f, -55.0f).set ("cl1_fine", 9.0f).set ("cl1_delay", 22.0f).set ("cl1_formant", 2.5f)
            .layer (2, 0.0f, 100.0f, 55.0f).set ("cl2_fine", -8.0f).set ("cl2_delay", 37.0f).set ("cl2_formant", -2.5f)
            .layer (3, 12.0f, 70.0f, -25.0f).set ("cl3_fine", 6.0f).set ("cl3_delay", 52.0f).set ("cl3_formant", -2.0f)
            .layer (4, -12.0f, 60.0f, 25.0f).set ("cl4_fine", -6.0f).set ("cl4_delay", 30.0f).set ("cl4_formant", 3.0f).set ("cl4_cutoff", 6000.0f)
            .layer (5, 7.0f, 45.0f, -85.0f).set ("cl5_delay", 70.0f).set ("cl5_formant", -1.0f)
            .layer (6, 12.0f, 55.0f, 85.0f).set ("cl6_fine", -11.0f).set ("cl6_delay", 88.0f).set ("cl6_formant", 1.5f)
            .layer (7, -5.0f, 40.0f, 10.0f).set ("cl7_fine", 5.0f).set ("cl7_delay", 60.0f)
            .layer (8, 0.0f, 70.0f, -5.0f).set ("cl8_delay", 104.0f).set ("cl8_formant", 5.0f).set ("cl8_cutoff", 9000.0f)
            .set ("tn_hp", 140.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: angels - the upper octaves, bright
            .b ("cl_upper", 190.0f).b ("cl_lower", 0.0f).b ("cl_fifth", 0.0f).b ("cl1_level", 40.0f).b ("cl2_level", 40.0f).b ("cl8_level", 30.0f)
            .b ("shimmer", 55.0f).b ("sh_tone", 11000.0f).b ("rev_damping", 11000.0f).b ("tn_hp", 300.0f)
            // C: monks - low voices, larger throats, dark
            .c ("cl_upper", 0.0f).c ("cl_lower", 200.0f).c ("cl_fifth", 0.0f).c ("cl1_formant", -3.0f).c ("cl2_formant", -5.0f)
            .c ("cl8_formant", -2.0f).c ("cl8_level", 40.0f)
            .c ("shimmer", 10.0f).c ("decay", 10.0f).c ("width", 110.0f).c ("rev_damping", 3800.0f).c ("tn_lp", 7000.0f)
            // D: organum - parallel fifths
            .d ("cl_fifth", 200.0f).d ("cl_upper", 30.0f).d ("cl_lower", 30.0f).d ("cl1_level", 60.0f).d ("cl2_level", 60.0f).d ("cl_random", 15.0f)
            .d ("shimmer", 25.0f).d ("space", 85.0f).d ("rev_predelay", 80.0f)
            .p);

        v.push_back (B ("Crystal Dreams", "Ethereal Vocals", "Glass octaves and twelfths cascading upwards in a bright chamber")
            .set ("mix", 34.0f).set ("shimmer", 60.0f).set ("space", 50.0f).set ("decay", 5.5f).set ("diffusion", 85.0f).set ("width", 150.0f)
            .set ("rev_algo", 5.0f).set ("rev_predelay", 15.0f).set ("rev_damping", 14000.0f).set ("rev_high_decay", 0.9f)
            .set ("sh_b_pitch", 19.0f).set ("sh_b_fb", 55.0f).set ("sh_c_pitch", 24.0f).set ("sh_c_fb", 30.0f)
            .set ("sh_tone", 12000.0f).set ("sh_low_cut", 400.0f).set ("sh_grain", 60.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 45.0f).set ("cl_send", 80.0f).set ("cl_spread", 100.0f).set ("cl_random", 10.0f)
            .layer (1, 12.0f, 100.0f, -40.0f).set ("cl1_delay", 125.0f)
            .layer (2, 19.0f, 80.0f, 40.0f).set ("cl2_delay", 250.0f)
            .layer (3, 24.0f, 65.0f, -75.0f).set ("cl3_delay", 375.0f)
            .layer (4, 24.0f, 45.0f, 75.0f).set ("cl4_fine", 8.0f).set ("cl4_delay", 500.0f)
            .set ("mod_rnd_shimmer", 18.0f).set ("rnd_rate", 0.6f)
            .set ("tn_hp", 260.0f).set ("tn_exciter", 30.0f).set ("eq4_freq", 10000.0f).set ("eq4_gain", 3.0f)
            .p);

        v.push_back (B ("Floating Vocal", "Ethereal Vocals", "A weightless cloud that drifts and turns slowly around the voice")
            .set ("mix", 38.0f).set ("dream", 18.0f).set ("shimmer", 45.0f).set ("space", 62.0f).set ("decay", 7.0f).set ("width", 150.0f)
            .set ("modulation", 55.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 7000.0f).set ("rev_mod_rate", 0.35f)
            .set ("st_rot_depth", 45.0f).set ("st_rot_rate", 0.07f).set ("st_pan_depth", 25.0f).set ("st_pan_rate", 0.11f)
            .set ("st_mod_l", 20.0f).set ("st_mod_r", 30.0f).set ("st_mod_rate", 0.3f)
            .set ("lfo1_rate", 0.06f).set ("mod_lfo1_pan", 22.0f).set ("mod_lfo1_size", 6.0f)
            .set ("lfo2_rate", 0.17f).set ("mod_lfo2_width", 25.0f)
            .set ("tn_hp", 150.0f).set ("duck", 20.0f)
            .p);

        v.push_back (B ("Pure Atmosphere", "Ethereal Vocals", "The voice dissolves into breath and air; only its colour reaches the space")
            .set ("mix", 42.0f).set ("shimmer", 38.0f).set ("space", 70.0f).set ("decay", 9.0f).set ("diffusion", 90.0f).set ("width", 160.0f)
            .set ("rev_algo", 2.0f).set ("rev_input", 25.0f).set ("rev_damping", 9000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 55.0f).set ("sp_send", 85.0f).set ("sp_sustain", 62.0f).set ("sp_smear", 45.0f)
            .set ("sp_diffusion", 80.0f).set ("sp_motion", 40.0f).set ("sp_motion_rate", 0.15f).set ("sp_bright", 15.0f)
            .set ("st_side", 1.5f).set ("tn_hp", 180.0f)
            .p);

        v.push_back (B ("Celestial Voice", "Ethereal Vocals", "Three shimmer voices in a blooming space. MORPH: octave, fifth, sparkle, chord")
            .set ("mix", 38.0f).set ("shimmer", 62.0f).set ("space", 66.0f).set ("decay", 8.0f).set ("bloom", 12.0f).set ("width", 140.0f)
            .set ("rev_algo", 4.0f).set ("rev_damping", 10000.0f)
            .set ("sh_a_fb", 75.0f).set ("sh_b_fb", 25.0f).set ("sh_c_pitch", 24.0f).set ("sh_tone", 10000.0f).set ("sh_low_cut", 250.0f)
            .set ("mod_env_shimmer", 20.0f).set ("env_release", 600.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: the fifth leads   C: two octaves up, sparkling   D: the whole chord
            .b ("sh_a_fb", 25.0f).b ("sh_b_fb", 85.0f).b ("sh_tone", 7000.0f).b ("rev_damping", 7000.0f).b ("width", 120.0f)
            .c ("sh_a_fb", 40.0f).c ("sh_b_fb", 0.0f).c ("sh_c_fb", 80.0f).c ("shimmer", 70.0f).c ("sh_tone", 12000.0f).c ("sh_low_cut", 500.0f)
            .c ("tn_exciter", 25.0f)
            .d ("sh_a_fb", 70.0f).d ("sh_b_fb", 60.0f).d ("sh_c_fb", 50.0f).d ("shimmer", 75.0f).d ("decay", 11.0f).d ("width", 170.0f)
            .p);

        v.push_back (B ("Infinite Heaven", "Ethereal Vocals", "A space without walls whose halo swells and opens over sixteen bars")
            .set ("mix", 44.0f).set ("shimmer", 50.0f).set ("space", 82.0f).set ("decay", 14.0f).set ("diffusion", 90.0f).set ("bloom", 22.0f)
            .set ("width", 165.0f).set ("modulation", 45.0f)
            .set ("rev_algo", 2.0f).set ("rev_predelay", 45.0f).set ("rev_damping", 8500.0f).set ("rev_high_decay", 0.7f).set ("rev_mod_rate", 0.3f)
            .set ("sh_c_fb", 30.0f).set ("sh_tone", 9000.0f)
            .set ("ev_on", 1.0f).evolve ("arc").set ("ev_bars", 4.0f).set ("ev_shimmer", 30.0f).set ("ev_width", 35.0f).set ("ev_bright", 25.0f)
            .set ("tn_hp", 140.0f).set ("duck", 12.0f)
            .set ("fz_mode", 1.0f).set ("fz_pitch", 12.0f)
            .p);

        v.push_back (B ("Halo Of Fifths", "Ethereal Vocals", "The halo climbs in fifths instead of octaves: open, hymn-like, solemn")
            .set ("mix", 36.0f).set ("shimmer", 55.0f).set ("pitch", 7.0f).set ("space", 68.0f).set ("decay", 6.5f).set ("width", 130.0f)
            .set ("rev_algo", 5.0f).set ("rev_predelay", 28.0f).set ("rev_damping", 7500.0f).set ("rev_early", 45.0f)
            .set ("sh_a_fb", 80.0f).set ("sh_b_pitch", 19.0f).set ("sh_b_fb", 20.0f).set ("sh_c_pitch", -5.0f).set ("sh_c_fb", 25.0f)
            .set ("sh_tone", 7500.0f).set ("sh_low_cut", 300.0f).set ("sh_grain", 120.0f)
            .set ("tn_hp", 160.0f).set ("eq2_gain", -2.0f).set ("duck", 20.0f)
            .p);

        v.push_back (B ("Stained Glass", "Ethereal Vocals", "Harmonics of the voice ring like coloured glass high up in a cathedral")
            .set ("mix", 40.0f).set ("shimmer", 36.0f).set ("space", 75.0f).set ("decay", 9.0f).set ("width", 150.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 60.0f).set ("rev_damping", 9000.0f)
            .set ("sh_b_pitch", 19.0f).set ("sh_b_fb", 30.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 50.0f).set ("sp_send", 70.0f).set ("sp_sustain", 55.0f).set ("sp_smear", 20.0f)
            .set ("sp_stretch", 14.0f).set ("sp_harm", 65.0f).set ("sp_diffusion", 10.0f).set ("sp_motion", 35.0f).set ("sp_bright", 25.0f)
            .set ("st_asym", 25.0f).set ("tn_hp", 220.0f).set ("eq3_freq", 3000.0f).set ("eq3_gain", -2.5f)
            .p);

        v.push_back (B ("Seraphim", "Ethereal Vocals", "Only your octaves reach the reverb: a choir of light with no body below it")
            .set ("mix", 40.0f).set ("shimmer", 35.0f).set ("space", 70.0f).set ("decay", 10.0f).set ("width", 170.0f).set ("modulation", 50.0f)
            .set ("rev_algo", 8.0f).set ("rev_input", 0.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 35.0f).set ("cl_send", 100.0f).set ("cl_random", 30.0f).set ("cl_mod", 35.0f)
            .layer (1, 12.0f, 100.0f, -45.0f)
            .layer (2, 12.0f, 90.0f, 45.0f).set ("cl2_fine", -9.0f)
            .layer (3, 24.0f, 55.0f, -80.0f).set ("cl3_delay", 40.0f)
            .layer (4, 24.0f, 45.0f, 80.0f).set ("cl4_fine", 11.0f).set ("cl4_delay", 65.0f)
            .set ("tn_hp", 200.0f)
            .p);

        v.push_back (B ("Before The Dawn", "Ethereal Vocals", "Every phrase is announced by its own reversed, shimmering swell")
            .set ("mix", 42.0f).set ("shimmer", 42.0f).set ("space", 68.0f).set ("decay", 8.0f).set ("bloom", 15.0f).set ("width", 150.0f)
            .set ("rev_algo", 4.0f).set ("rev_input", 45.0f).set ("rev_predelay", 0.0f).set ("rev_damping", 8500.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 55.0f).set ("rv_send", 85.0f).set ("rv_length", 1400.0f).set ("rv_density", 3.0f)
            .set ("rv_attack", 92.0f).set ("rv_release", 5.0f).set ("rv_smear", 60.0f).set ("rv_shimmer", 55.0f)
            .set ("lfo1_rate", 0.08f).set ("mod_lfo1_width", 15.0f)
            .set ("tn_hp", 170.0f)
            .p);

        v.push_back (B ("Silver Lining", "Ethereal Vocals", "A bright plate with a fine octave edge that ducks out of the singer's way")
            .set ("mix", 30.0f).set ("shimmer", 48.0f).set ("space", 48.0f).set ("decay", 4.0f).set ("width", 140.0f)
            .set ("rev_algo", 7.0f).set ("rev_predelay", 45.0f).set ("rev_damping", 12000.0f).set ("rev_low_decay", 0.8f).set ("rev_high_decay", 0.85f)
            .set ("sh_b_pitch", 24.0f).set ("sh_b_fb", 20.0f).set ("sh_tone", 11000.0f).set ("sh_low_cut", 350.0f)
            .set ("tn_hp", 240.0f).set ("tn_exciter", 28.0f).set ("eq1_gain", -3.0f).set ("dry_air", 1.0f)
            .set ("duck", 38.0f).set ("duck_release", 380.0f)
            .p);

        v.push_back (B ("Glow Behind", "Ethereal Vocals", "Vocal-to-pad, halfway: the voice stays in front of a pad made of itself")
            .set ("mix", 45.0f).set ("wet_level", -2.0f).set ("pad", 58.0f).set ("shimmer", 44.0f).set ("space", 65.0f).set ("decay", 4.0f)
            .set ("width", 160.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 7000.0f)
            .set ("cl_lower", 70.0f).set ("cl_fifth", 40.0f)
            .set ("gr_mode", 6.0f).set ("gr_size", 300.0f).set ("gr_density", 14.0f).set ("gr_random", 20.0f).set ("gr_spread", 100.0f)
            .set ("sp_sustain", 55.0f).set ("sp_smear", 35.0f).set ("sp_harm", 15.0f)
            .set ("tn_hp", 120.0f).set ("tn_lp", 12000.0f)
            .p);

        v.push_back (B ("Dream State", "Ethereal Vocals", "The DREAM macro on its own: every engine joins in softly behind the voice")
            .set ("mix", 36.0f).set ("wet_level", -1.5f).set ("dream", 62.0f).set ("shimmer", 35.0f).set ("decay", 4.0f)
            .set ("rev_damping", 9000.0f)
            .set ("cl_lower", 50.0f).set ("cl_fifth", 40.0f)
            .set ("gr_size", 200.0f).set ("gr_position", 5.0f).set ("gr_pitch", 12.0f)
            .set ("rv_length", 1100.0f).set ("rv_shimmer", 30.0f)
            .set ("sp_sustain", 50.0f).set ("sp_harm", 20.0f)
            .set ("tn_hp", 130.0f)
            .p);

        v.push_back (B ("Lullaby Tape", "Ethereal Vocals", "A soft, dark halo on worn tape: slow wow, warmth and a little hiss")
            .set ("mix", 33.0f).set ("shimmer", 38.0f).set ("space", 50.0f).set ("decay", 5.0f).set ("width", 105.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 3800.0f).set ("rev_high_decay", 0.45f).set ("sh_tone", 4200.0f)
            .set ("lfo1_rate", 0.45f).set ("mod_lfo1_pitch", 1.5f).set ("mod_lfo1_size", 4.0f)
            .set ("st_mod_l", 15.0f).set ("st_mod_r", 20.0f)
            .set ("tn_lp", 7500.0f).set ("tn_drive", 12.0f).set ("tn_sat_type", 1.0f).set ("tn_tape", 55.0f).set ("tn_noise", 8.0f)
            .set ("eq1_gain", 2.0f).set ("dry_drive", 12.0f).set ("duck", 15.0f)
            .p);

        v.push_back (B ("Powdered Light", "Ethereal Vocals", "Smooth grains an octave up, drifting through a soft cloud of reverb")
            .set ("mix", 36.0f).set ("shimmer", 35.0f).set ("decay", 6.0f).set ("width", 155.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 9500.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 50.0f).set ("gr_send", 85.0f).set ("gr_size", 160.0f).set ("gr_density", 45.0f)
            .set ("gr_position", 4.0f).set ("gr_random", 35.0f).set ("gr_pitch", 12.0f).set ("gr_overlap", 90.0f).set ("gr_direction", 20.0f)
            .set ("gr_spread", 100.0f)
            .set ("mod_rnd_grpos", 12.0f).set ("rnd_rate", 0.4f)
            .set ("tn_hp", 300.0f).set ("tn_exciter", 15.0f)
            .p);

        v.push_back (B ("Feather Fall", "Ethereal Vocals", "A halo that sinks an octave with every pass, darkening as it falls")
            .set ("mix", 38.0f).set ("shimmer", 45.0f).set ("pitch", -12.0f).set ("space", 72.0f).set ("decay", 9.0f).set ("width", 140.0f)
            .set ("rev_algo", 1.0f).set ("rev_damping", 6500.0f).set ("rev_low_decay", 1.2f)
            .set ("sh_b_pitch", 12.0f).set ("sh_b_fb", 30.0f).set ("sh_tone", 6000.0f).set ("sh_low_cut", 90.0f)
            .set ("ev_on", 1.0f).evolve ("fall").set ("ev_sync", 0.0f).set ("ev_time", 24.0f).set ("ev_mode", 2.0f)
            .set ("ev_bright", 45.0f).set ("ev_shimmer", 25.0f)
            .set ("tn_hp", 110.0f).set ("tn_lp", 6000.0f)
            .p);

        v.push_back (B ("Four Skies", "Ethereal Vocals", "MORPH between four skies: octave halo, bright fifths, deep glow, pure air")
            .set ("mix", 38.0f).set ("shimmer", 55.0f).set ("space", 64.0f).set ("decay", 7.0f).set ("width", 140.0f)
            .set ("rev_predelay", 30.0f).set ("rev_damping", 9000.0f).set ("sh_c_pitch", 24.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 0.0f).set ("cl_send", 0.0f).set ("cl_density", 2.0f)
            .layer (1, -12.0f, 100.0f, -30.0f).set ("cl1_cutoff", 5000.0f)
            .layer (2, -12.0f, 85.0f, 30.0f).set ("cl2_fine", 8.0f).set ("cl2_cutoff", 5000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 0.0f).set ("sp_send", 0.0f).set ("sp_sustain", 70.0f).set ("sp_smear", 40.0f).set ("sp_diffusion", 90.0f)
            .set ("tn_hp", 150.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: fifth and double octave join the halo   C: sub-octave voices, dark   D: the voice as air
            .b ("shimmer", 70.0f).b ("sh_b_fb", 70.0f).b ("sh_c_fb", 45.0f).b ("sh_tone", 12000.0f).b ("rev_damping", 13000.0f).b ("tn_exciter", 30.0f)
            .c ("shimmer", 15.0f).c ("decay", 12.0f).c ("width", 90.0f).c ("rev_algo", 6.0f).c ("rev_damping", 3500.0f)
            .c ("cl_level", 70.0f).c ("cl_send", 80.0f).c ("tn_lp", 6000.0f)
            .d ("shimmer", 35.0f).d ("decay", 10.0f).d ("width", 180.0f).d ("rev_algo", 3.0f).d ("rev_input", 20.0f)
            .d ("sp_level", 75.0f).d ("sp_send", 70.0f)
            .p);

        v.push_back (B ("Evensong", "Ethereal Vocals", "A small choir in fifths and octaves; the halo grows as you sing out")
            .set ("mix", 37.0f).set ("shimmer", 36.0f).set ("space", 64.0f).set ("decay", 6.8f).set ("width", 140.0f)
            .set ("rev_predelay", 35.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 55.0f).set ("cl_send", 65.0f).set ("cl_density", 5.0f).set ("cl_random", 30.0f).set ("cl_mod", 25.0f)
            .layer (1, 7.0f, 90.0f, -50.0f).set ("cl1_formant", -1.5f)
            .layer (2, -5.0f, 80.0f, 50.0f).set ("cl2_formant", 1.5f)
            .layer (3, 12.0f, 70.0f, -80.0f).set ("cl3_delay", 45.0f)
            .layer (4, 0.0f, 60.0f, 80.0f).set ("cl4_fine", 12.0f).set ("cl4_formant", 3.0f).set ("cl4_delay", 60.0f)
            .layer (5, -12.0f, 50.0f, 0.0f).set ("cl5_formant", 2.0f).set ("cl5_cutoff", 4500.0f)
            .set ("mod_env_shimmer", 30.0f).set ("mod_env_decay", 25.0f).set ("env_attack", 40.0f).set ("env_release", 900.0f).set ("env_sens", 60.0f)
            .set ("tn_hp", 150.0f)
            .p);

        v.push_back (B ("Opaline", "Ethereal Vocals", "The reverb tail itself is held and lifted an octave into a glassy sheen")
            .set ("mix", 38.0f).set ("routing", 2.0f).set ("shimmer", 42.0f).set ("decay", 5.0f).set ("width", 150.0f)
            .set ("rev_algo", 5.0f).set ("rev_level", 60.0f).set ("rev_damping", 12000.0f)
            .set ("sp_on", 1.0f).set ("sp_sustain", 68.0f).set ("sp_smear", 70.0f).set ("sp_shift", 12.0f).set ("sp_harm", 20.0f)
            .set ("sp_diffusion", 35.0f).set ("sp_motion", 30.0f)
            .set ("tn_hp", 200.0f).set ("eq4_gain", 2.0f)
            .p);

        v.push_back (B ("Gossamer", "Ethereal Vocals", "Octaves and fifths shattered into fine dust that settles on a plate")
            .set ("mix", 34.0f).set ("routing", 1.0f).set ("shimmer", 35.0f).set ("decay", 4.8f).set ("width", 160.0f)
            .set ("rev_algo", 7.0f).set ("rev_input", 60.0f).set ("rev_damping", 12500.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 55.0f).set ("cl_send", 40.0f).set ("cl_lower", 0.0f).set ("cl_fifth", 60.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 55.0f).set ("gr_send", 70.0f).set ("gr_mode", 1.0f).set ("gr_size", 45.0f).set ("gr_density", 55.0f)
            .set ("gr_position", 3.0f).set ("gr_random", 70.0f).set ("gr_overlap", 80.0f).set ("gr_spread", 100.0f)
            .set ("st_pan_depth", 18.0f).set ("st_pan_rate", 0.2f)
            .set ("tn_hp", 350.0f).set ("duck", 22.0f)
            .p);
    }

    // ===================================================================================
    //  CINEMATIC
    // ===================================================================================
    void cinematic (std::vector<FactoryPreset>& v)
    {
        v.push_back (B ("Epic Atmosphere", "Cinematic", "A vast cathedral with octaves above and a second, deeper voice below")
            .set ("mix", 46.0f).set ("wet_level", -1.5f).set ("shimmer", 55.0f).set ("space", 88.0f).set ("decay", 12.0f).set ("diffusion", 88.0f)
            .set ("bloom", 10.0f).set ("width", 165.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 55.0f).set ("rev_density", 85.0f).set ("rev_damping", 7000.0f)
            .set ("rev_low_xover", 320.0f).set ("rev_low_decay", 1.3f)
            .set ("sh_c_fb", 40.0f).set ("sh_tone", 8500.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 45.0f).set ("cl_send", 75.0f).set ("cl_density", 3.0f)
            .layer (1, -12.0f, 100.0f, -25.0f).set ("cl1_cutoff", 5000.0f)
            .layer (2, -12.0f, 85.0f, 25.0f).set ("cl2_fine", 9.0f).set ("cl2_cutoff", 5000.0f)
            .layer (3, 12.0f, 50.0f, -70.0f)
            .set ("st_side", 1.5f).set ("st_low_width", 50.0f).set ("tn_hp", 70.0f).set ("tn_drive", 10.0f).set ("eq1_gain", 2.5f)
            .p);

        v.push_back (B ("Dream Trailer", "Cinematic", "Bar-long reversed swells in a dream haze that opens up over sixteen bars")
            .set ("mix", 40.0f).set ("wet_level", -1.5f).set ("dream", 35.0f).set ("shimmer", 45.0f).set ("space", 75.0f).set ("decay", 8.0f)
            .set ("width", 140.0f)
            .set ("rev_algo", 2.0f).set ("rev_damping", 6000.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 50.0f).set ("rv_send", 70.0f).set ("rv_sync", 1.0f).set ("rv_div", 6.0f)
            .set ("rv_attack", 95.0f).set ("rv_shimmer", 40.0f)
            .set ("ev_on", 1.0f).evolve ("rise").set ("ev_bars", 4.0f).set ("ev_reverb", 50.0f).set ("ev_bright", 55.0f)
            .set ("ev_width", 30.0f).set ("ev_mix", 20.0f)
            .set ("tn_lp", 6500.0f)
            .p);

        v.push_back (B ("Frozen Cathedral", "Cinematic", "Notes hang in the cold air for half a minute; FREEZE gathers them lower")
            .set ("mix", 50.0f).set ("wet_level", -2.0f).set ("shimmer", 30.0f).set ("space", 92.0f).set ("decay", 30.0f).set ("diffusion", 95.0f)
            .set ("width", 150.0f).set ("modulation", 20.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 70.0f).set ("rev_damping", 5000.0f).set ("rev_low_decay", 1.4f).set ("rev_high_decay", 0.45f)
            .set ("sp_on", 1.0f).set ("sp_level", 50.0f).set ("sp_send", 60.0f).set ("sp_sustain", 92.0f).set ("sp_smear", 65.0f)
            .set ("sp_diffusion", 45.0f).set ("sp_motion", 20.0f).set ("sp_motion_rate", 0.08f)
            .set ("gr_on", 1.0f).set ("gr_level", 40.0f).set ("gr_send", 60.0f).set ("gr_mode", 2.0f).set ("gr_size", 300.0f).set ("gr_density", 12.0f)
            .set ("gr_random", 40.0f).set ("gr_speed", 25.0f)
            .set ("st_depth", 20.0f).set ("tn_lp", 9000.0f)
            .set ("fz_mode", 1.0f).set ("fz_pitch", -12.0f).set ("fz_release", 8.0f).set ("fz_motion", 50.0f)
            .p);

        v.push_back (B ("Emotional Rise", "Cinematic", "Starts close and honest, then swells into bloom and width over sixteen bars")
            .set ("mix", 36.0f).set ("shimmer", 35.0f).set ("space", 60.0f).set ("decay", 6.0f).set ("width", 115.0f)
            .set ("rev_predelay", 40.0f).set ("sh_b_fb", 30.0f)
            .set ("ev_on", 1.0f).evolve ("swell").set ("ev_bars", 4.0f).set ("ev_reverb", 55.0f).set ("ev_shimmer", 40.0f).set ("ev_bloom", 35.0f)
            .set ("ev_width", 40.0f).set ("ev_mix", 18.0f)
            .set ("mod_env_decay", 20.0f).set ("env_release", 1200.0f)
            .set ("tn_hp", 120.0f).set ("duck", 20.0f)
            .p);

        v.push_back (B ("Cinematic Bloom", "Cinematic", "The BLOOM macro in motion: the space keeps growing, then slowly lets go")
            .set ("mix", 42.0f).set ("wet_level", -1.0f).set ("shimmer", 42.0f).set ("space", 70.0f).set ("decay", 6.0f).set ("bloom", 38.0f)
            .set ("width", 150.0f)
            .set ("rev_algo", 4.0f).set ("rev_predelay", 30.0f).set ("rev_damping", 9000.0f).set ("sh_tone", 9000.0f)
            .set ("ev_on", 1.0f).evolve ("rise").set ("ev_sync", 0.0f).set ("ev_time", 45.0f).set ("ev_mode", 2.0f)
            .set ("ev_bloom", 32.0f).set ("ev_bright", 20.0f)
            .set ("tn_hp", 110.0f)
            .p);

        v.push_back (B ("Dark Universe", "Cinematic", "A halo that falls instead of rising, sub-octave voices, slow random drift")
            .set ("mix", 48.0f).set ("wet_level", -2.0f).set ("shimmer", 50.0f).set ("pitch", -12.0f).set ("space", 85.0f).set ("decay", 18.0f)
            .set ("width", 140.0f).set ("modulation", 45.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 3200.0f).set ("rev_low_decay", 1.5f).set ("rev_high_decay", 0.4f).set ("rev_mod_rate", 0.2f)
            .set ("sh_tone", 4500.0f).set ("sh_low_cut", 60.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 50.0f).set ("cl_send", 70.0f).set ("cl_density", 3.0f).set ("cl_random", 35.0f)
            .layer (1, -12.0f, 100.0f, -30.0f).set ("cl1_formant", -2.0f).set ("cl1_cutoff", 3500.0f)
            .layer (2, -24.0f, 70.0f, 30.0f).set ("cl2_formant", 4.0f).set ("cl2_cutoff", 2500.0f)
            .layer (3, -12.0f, 60.0f, 0.0f).set ("cl3_fine", 15.0f)
            .set ("mod_rnd_size", 8.0f).set ("rnd_rate", 0.12f).set ("rnd_smooth", 100.0f)
            .set ("lfo1_rate", 0.05f).set ("mod_lfo1_cutoff", 20.0f)
            .set ("st_depth", 30.0f).set ("st_low_width", 40.0f).set ("tn_hp", 40.0f).set ("tn_lp", 5500.0f).set ("eq1_gain", 3.0f)
            .p);

        v.push_back (B ("Voice Of The Deep", "Cinematic", "Your voice an octave and two below, growling with added harmonics")
            .set ("mix", 45.0f).set ("routing", 1.0f).set ("dry_level", -3.0f).set ("shimmer", 15.0f).set ("pitch", -12.0f).set ("space", 70.0f)
            .set ("decay", 7.0f).set ("width", 110.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 4500.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 85.0f).set ("cl_send", 50.0f).set ("cl_density", 3.0f).set ("cl_random", 20.0f)
            .layer (1, -12.0f, 100.0f, 0.0f).set ("cl1_formant", -3.0f)
            .layer (2, -24.0f, 80.0f, -20.0f).set ("cl2_formant", -5.0f).set ("cl2_cutoff", 3000.0f)
            .layer (3, -12.0f, 70.0f, 20.0f).set ("cl3_fine", -14.0f).set ("cl3_formant", -1.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 35.0f).set ("sp_sustain", 45.0f).set ("sp_harm", 50.0f)
            .set ("st_low_width", 30.0f).set ("tn_lp", 7000.0f).set ("tn_drive", 35.0f).set ("eq1_freq", 100.0f).set ("eq1_gain", 4.0f)
            .p);

        v.push_back (B ("Octave Riser", "Cinematic", "Four-bar riser: the halo climbs a whole octave, brightens and spreads")
            .set ("mix", 42.0f).set ("shimmer", 72.0f).set ("pitch", 0.0f).set ("space", 70.0f).set ("decay", 7.0f).set ("modulation", 20.0f)
            .set ("rev_algo", 2.0f).set ("rev_damping", 7000.0f).set ("sh_a_fb", 85.0f).set ("sh_tone", 12000.0f).set ("sh_grain", 60.0f)
            .set ("ev_on", 1.0f).evolve ("swell").set ("ev_bars", 2.0f).set ("ev_pitch", 100.0f).set ("ev_bright", 60.0f)
            .set ("ev_width", 40.0f).set ("ev_mix", 25.0f)
            .set ("tn_lp", 5000.0f).set ("tn_res", 20.0f)
            .p);

        v.push_back (B ("Time Rewind", "Cinematic", "Long reversed swells that feed on themselves: made for transitions")
            .set ("mix", 45.0f).set ("dry_level", -2.0f).set ("shimmer", 30.0f).set ("space", 65.0f).set ("decay", 6.5f).set ("width", 150.0f)
            .set ("rev_algo", 8.0f).set ("rev_input", 40.0f).set ("rev_predelay", 0.0f).set ("rev_damping", 7500.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 75.0f).set ("rv_send", 60.0f).set ("rv_length", 2500.0f).set ("rv_density", 3.0f)
            .set ("rv_attack", 96.0f).set ("rv_release", 3.0f).set ("rv_feedback", 35.0f).set ("rv_smear", 55.0f).set ("rv_shimmer", 30.0f)
            .set ("tn_hp", 120.0f)
            .p);

        v.push_back (B ("Distant Voices", "Cinematic", "Heard from far across a hall: late, dull, a little off to one side")
            .set ("mix", 50.0f).set ("dry_level", -4.0f).set ("shimmer", 25.0f).set ("space", 80.0f).set ("decay", 8.0f).set ("width", 130.0f)
            .set ("rev_predelay", 130.0f).set ("rev_damping", 4000.0f).set ("rev_early", 70.0f)
            .set ("st_depth", 78.0f).set ("st_asym", 55.0f).set ("st_diffusion", 45.0f).set ("st_pos", -12.0f)
            .set ("tn_hp", 220.0f).set ("tn_lp", 6000.0f).set ("eq2_freq", 400.0f).set ("eq2_gain", 2.0f)
            .set ("dry_hp", 160.0f).set ("dry_lp", 7000.0f)
            .p);

        v.push_back (B ("Battle Hymn", "Cinematic", "Six heavy voices around yours, low and wide, with grit: an army in a nave")
            .set ("mix", 44.0f).set ("shimmer", 20.0f).set ("space", 78.0f).set ("decay", 7.5f).set ("width", 160.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 45.0f).set ("rev_damping", 6500.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 80.0f).set ("cl_send", 70.0f).set ("cl_density", 6.0f).set ("cl_spread", 100.0f)
            .set ("cl_random", 45.0f).set ("cl_mod", 30.0f)
            .layer (1, -12.0f, 100.0f, -40.0f).set ("cl1_formant", -2.0f).set ("cl1_delay", 20.0f)
            .layer (2, 0.0f, 90.0f, 40.0f).set ("cl2_fine", -10.0f).set ("cl2_formant", -4.0f).set ("cl2_delay", 35.0f)
            .layer (3, 0.0f, 85.0f, -75.0f).set ("cl3_fine", 11.0f).set ("cl3_formant", 3.0f).set ("cl3_delay", 50.0f)
            .layer (4, 12.0f, 55.0f, 75.0f).set ("cl4_formant", -3.0f).set ("cl4_delay", 28.0f)
            .layer (5, -12.0f, 80.0f, 10.0f).set ("cl5_fine", 13.0f).set ("cl5_formant", -5.0f).set ("cl5_delay", 65.0f).set ("cl5_cutoff", 5000.0f)
            .layer (6, -5.0f, 50.0f, -10.0f).set ("cl6_delay", 44.0f)
            .set ("tn_drive", 20.0f).set ("eq1_gain", 2.0f).set ("eq3_freq", 2200.0f).set ("eq3_gain", 2.0f)
            .p);

        v.push_back (B ("Organum", "Cinematic", "The voice becomes organ stops: sub, octave and twelfth, held like pipes")
            .set ("mix", 48.0f).set ("routing", 1.0f).set ("dry_level", -3.0f).set ("shimmer", 25.0f).set ("space", 80.0f).set ("decay", 9.0f)
            .set ("width", 140.0f)
            .set ("rev_algo", 1.0f).set ("rev_input", 30.0f).set ("rev_predelay", 60.0f).set ("rev_damping", 7000.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 70.0f).set ("cl_send", 30.0f).set ("cl_density", 3.0f).set ("cl_random", 0.0f).set ("cl_mod", 5.0f)
            .layer (1, -12.0f, 100.0f, -20.0f)
            .layer (2, 12.0f, 60.0f, 20.0f)
            .layer (3, 19.0f, 40.0f, 0.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 70.0f).set ("sp_send", 70.0f).set ("sp_sustain", 82.0f).set ("sp_smear", 40.0f).set ("sp_harm", 55.0f)
            .set ("sp_diffusion", 5.0f).set ("sp_motion", 10.0f)
            .set ("tn_lp", 9000.0f)
            .p);

        v.push_back (B ("Slow Motion", "Cinematic", "The reverb tail replayed in long grains at a fraction of the speed")
            .set ("mix", 50.0f).set ("routing", 2.0f).set ("dry_level", -2.0f).set ("shimmer", 30.0f).set ("space", 70.0f).set ("decay", 10.0f)
            .set ("width", 150.0f)
            .set ("rev_algo", 3.0f).set ("rev_level", 55.0f).set ("rev_damping", 6500.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 75.0f).set ("gr_mode", 6.0f).set ("gr_size", 450.0f).set ("gr_density", 10.0f)
            .set ("gr_position", 0.0f).set ("gr_random", 15.0f).set ("gr_speed", 30.0f).set ("gr_overlap", 100.0f).set ("gr_spread", 90.0f)
            .set ("tn_lp", 10000.0f)
            .p);

        v.push_back (B ("Old Film", "Cinematic", "A narrow, worn soundtrack: band-limited, unsteady, hissing gently")
            .set ("mix", 38.0f).set ("shimmer", 0.0f).set ("space", 45.0f).set ("decay", 6.0f).set ("width", 60.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 4000.0f)
            .set ("lfo1_rate", 0.7f).set ("mod_lfo1_size", 5.0f)
            .set ("st_low_width", 0.0f)
            .set ("tn_hp", 280.0f).set ("tn_lp", 4800.0f).set ("tn_drive", 25.0f).set ("tn_sat_type", 1.0f).set ("tn_tape", 70.0f).set ("tn_noise", 35.0f)
            .set ("eq2_freq", 900.0f).set ("eq2_gain", 3.0f).set ("eq2_q", 0.8f)
            .set ("dry_hp", 220.0f).set ("dry_lp", 6000.0f).set ("dry_drive", 30.0f)
            .p);

        v.push_back (B ("Drifting Worlds", "Cinematic", "MORPH: wide hall, sub-octave drones, reversed swells, a bright bloom")
            .set ("mix", 45.0f).set ("shimmer", 45.0f).set ("space", 75.0f).set ("decay", 9.0f).set ("width", 150.0f)
            .set ("rev_predelay", 35.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 0.0f).set ("cl_send", 0.0f).set ("cl_density", 2.0f)
            .layer (1, -12.0f, 100.0f, -20.0f).set ("cl1_cutoff", 3500.0f)
            .layer (2, -24.0f, 70.0f, 20.0f).set ("cl2_formant", 3.0f).set ("cl2_cutoff", 2500.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 0.0f).set ("rv_send", 0.0f).set ("rv_length", 2000.0f).set ("rv_density", 3.0f)
            .set ("rv_attack", 94.0f).set ("rv_shimmer", 35.0f)
            .set ("tn_hp", 100.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: the voice as low drones in the dark   C: only the reversed swells   D: a bright, blooming halo
            .b ("shimmer", 10.0f).b ("decay", 16.0f).b ("width", 110.0f).b ("rev_algo", 6.0f).b ("rev_damping", 3000.0f)
            .b ("cl_level", 80.0f).b ("cl_send", 80.0f).b ("tn_lp", 5000.0f)
            .c ("shimmer", 35.0f).c ("rev_input", 20.0f).c ("rev_predelay", 0.0f).c ("rv_level", 80.0f).c ("rv_send", 80.0f)
            .d ("shimmer", 70.0f).d ("bloom", 55.0f).d ("width", 180.0f).d ("rev_algo", 4.0f).d ("rev_damping", 12000.0f)
            .d ("sh_tone", 12000.0f).d ("tn_exciter", 25.0f)
            .p);

        v.push_back (B ("Abyssal Murmur", "Cinematic", "The whole hall sinks an octave and murmurs back from far below")
            .set ("mix", 46.0f).set ("routing", 2.0f).set ("shimmer", 25.0f).set ("pitch", -12.0f).set ("space", 82.0f).set ("decay", 14.0f)
            .set ("width", 150.0f)
            .set ("rev_algo", 6.0f).set ("rev_level", 60.0f).set ("rev_damping", 3000.0f).set ("rev_low_decay", 1.5f)
            .set ("sp_on", 1.0f).set ("sp_level", 70.0f).set ("sp_sustain", 70.0f).set ("sp_smear", 50.0f).set ("sp_shift", -12.0f)
            .set ("sp_scatter", 15.0f).set ("sp_diffusion", 55.0f).set ("sp_motion", 45.0f).set ("sp_motion_rate", 0.12f).set ("sp_bright", -30.0f)
            .set ("mod_rnd_spshift", 2.0f).set ("rnd_rate", 0.2f).set ("rnd_smooth", 100.0f)
            .set ("st_depth", 25.0f).set ("tn_lp", 6500.0f)
            .p);

        v.push_back (B ("Pulse Of Giants", "Cinematic", "A blooming space that breathes in half notes: tone, width and halo pulse")
            .set ("mix", 44.0f).set ("shimmer", 42.0f).set ("space", 78.0f).set ("decay", 9.0f).set ("bloom", 28.0f).set ("width", 130.0f)
            .set ("rev_algo", 2.0f).set ("rev_damping", 6000.0f).set ("sh_c_fb", 35.0f)
            .set ("lfo1_sync", 1.0f).set ("lfo1_div", 4.0f).set ("mod_lfo1_cutoff", 45.0f).set ("mod_lfo1_width", 30.0f).set ("mod_lfo1_shimmer", 20.0f)
            .set ("lfo2_sync", 1.0f).set ("lfo2_div", 1.0f).set ("mod_lfo2_size", 6.0f)
            .set ("tn_lp", 4200.0f).set ("tn_res", 25.0f).set ("tn_drive", 15.0f)
            .p);

        v.push_back (B ("Edge Of Space", "Cinematic", "A slow halo of twelfths in a huge, drifting void that turns very slowly")
            .set ("mix", 50.0f).set ("wet_level", -1.5f).set ("shimmer", 55.0f).set ("pitch", 19.0f).set ("space", 90.0f).set ("decay", 24.0f)
            .set ("diffusion", 95.0f).set ("width", 180.0f).set ("modulation", 55.0f)
            .set ("rev_algo", 8.0f).set ("rev_predelay", 90.0f).set ("rev_damping", 7000.0f).set ("rev_high_decay", 0.55f).set ("rev_mod_rate", 0.15f)
            .set ("sh_a_fb", 60.0f).set ("sh_tone", 7000.0f).set ("sh_grain", 170.0f)
            .set ("st_rot_depth", 25.0f).set ("st_rot_rate", 0.03f)
            .set ("tn_hp", 180.0f)
            .p);

        v.push_back (B ("Hold Your Breath", "Cinematic", "Suspense: trembling partials, and grains that hang on when the voice stops")
            .set ("mix", 45.0f).set ("shimmer", 25.0f).set ("decay", 8.0f).set ("width", 150.0f)
            .set ("rev_algo", 8.0f).set ("rev_damping", 6000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 55.0f).set ("sp_send", 60.0f).set ("sp_sustain", 60.0f).set ("sp_stretch", -18.0f)
            .set ("sp_scatter", 35.0f).set ("sp_diffusion", 40.0f).set ("sp_motion", 70.0f).set ("sp_motion_rate", 1.6f)
            .set ("gr_on", 1.0f).set ("gr_level", 45.0f).set ("gr_send", 60.0f).set ("gr_mode", 2.0f).set ("gr_size", 110.0f).set ("gr_density", 25.0f)
            .set ("gr_random", 65.0f).set ("gr_speed", 15.0f).set ("gr_direction", 50.0f)
            .set ("ev_on", 1.0f).evolve ("wave").set ("ev_sync", 0.0f).set ("ev_time", 14.0f).set ("ev_grain", 50.0f).set ("ev_bright", 40.0f)
            .set ("ev_width", 30.0f)
            .set ("mod_rnd_pan", 15.0f).set ("rnd_rate", 0.8f)
            .set ("tn_hp", 200.0f).set ("tn_lp", 7000.0f)
            .p);

        v.push_back (B ("Light And Shadow", "Cinematic", "MORPH as two controls: left to right dark to bright, top to bottom near to far")
            .set ("mix", 38.0f).set ("shimmer", 30.0f).set ("space", 62.0f).set ("decay", 6.0f).set ("width", 125.0f).set ("modulation", 45.0f)
            .set ("rev_algo", 3.0f).set ("rev_predelay", 15.0f).set ("rev_damping", 4000.0f).set ("rev_high_decay", 0.4f).set ("sh_tone", 4500.0f)
            .set ("st_low_width", 50.0f).set ("tn_lp", 6000.0f).set ("eq1_gain", 2.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // A: near and dark   B: near and bright   C: far and dark   D: far and bright
            .b ("shimmer", 60.0f).b ("rev_damping", 14000.0f).b ("rev_high_decay", 0.9f).b ("sh_tone", 12000.0f)
            .b ("tn_lp", 20000.0f).b ("tn_exciter", 30.0f).b ("eq1_gain", 0.0f).b ("eq4_gain", 3.0f)
            .c ("mix", 60.0f).c ("dry_level", -5.0f).c ("space", 90.0f).c ("decay", 14.0f).c ("width", 160.0f).c ("rev_predelay", 120.0f)
            .c ("st_depth", 75.0f)
            .d ("shimmer", 60.0f).d ("rev_damping", 14000.0f).d ("rev_high_decay", 0.9f).d ("sh_tone", 12000.0f)
            .d ("tn_lp", 20000.0f).d ("tn_exciter", 30.0f).d ("eq1_gain", 0.0f).d ("eq4_gain", 3.0f)
            .d ("mix", 60.0f).d ("dry_level", -5.0f).d ("space", 90.0f).d ("decay", 14.0f).d ("width", 160.0f).d ("rev_predelay", 120.0f)
            .d ("st_depth", 45.0f)
            .p);

        v.push_back (B ("Scene Change", "Cinematic", "MORPH between four places: cathedral, small chamber, dark tunnel, the void")
            .set ("mix", 44.0f).set ("shimmer", 35.0f).set ("space", 85.0f).set ("decay", 12.0f).set ("diffusion", 88.0f).set ("width", 150.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 50.0f).set ("rev_density", 85.0f).set ("rev_damping", 7500.0f).set ("rev_low_decay", 1.3f)
            .set ("sh_c_fb", 25.0f)
            .set ("tn_hp", 110.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // A: cathedral   B: a small chamber   C: a dark, ringing tunnel   D: the void
            .b ("mix", 25.0f).b ("shimmer", 0.0f).b ("space", 25.0f).b ("decay", 1.2f).b ("width", 100.0f)
            .b ("rev_algo", 5.0f).b ("rev_predelay", 5.0f).b ("rev_early", 80.0f).b ("rev_low_decay", 0.8f)
            .c ("shimmer", 10.0f).c ("decay", 9.0f).c ("width", 80.0f).c ("rev_algo", 6.0f).c ("rev_predelay", 150.0f).c ("rev_damping", 2500.0f)
            .c ("tn_lp", 2500.0f).c ("tn_res", 45.0f)
            .d ("mix", 55.0f).d ("wet_level", -3.0f).d ("shimmer", 60.0f).d ("space", 100.0f).d ("decay", 45.0f).d ("bloom", 40.0f)
            .d ("width", 190.0f).d ("rev_algo", 2.0f)
            .p);
    }

    // ===================================================================================
    //  AMBIENT
    // ===================================================================================
    void ambient (std::vector<FactoryPreset>& v)
    {
        v.push_back (B ("Endless Cloud", "Ambient", "An endless decay: everything you sing stays, as slow grains inside a cloud")
            .set ("mix", 60.0f).set ("dry_level", -2.0f).set ("wet_level", -3.0f).set ("shimmer", 42.0f).set ("space", 80.0f).set ("decay", 60.0f)
            .set ("diffusion", 95.0f).set ("width", 170.0f).set ("modulation", 50.0f)
            .set ("rev_algo", 3.0f).set ("rev_input", 70.0f).set ("rev_damping", 5200.0f).set ("rev_high_decay", 0.5f).set ("rev_mod_rate", 0.25f)
            .set ("sh_tone", 6000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 55.0f).set ("gr_send", 60.0f).set ("gr_mode", 6.0f).set ("gr_size", 320.0f).set ("gr_density", 12.0f)
            .set ("gr_random", 20.0f).set ("gr_speed", 60.0f).set ("gr_spread", 100.0f)
            .set ("tn_hp", 110.0f).set ("tn_lp", 9000.0f).set ("fz_mode", 1.0f)
            .p);

        v.push_back (B ("Soft Horizon", "Ambient", "A wide, soft wash that rises in fourths; width and tone move like weather")
            .set ("mix", 55.0f).set ("dry_level", -2.0f).set ("wet_level", -1.5f).set ("dream", 20.0f).set ("shimmer", 35.0f).set ("pitch", 5.0f)
            .set ("space", 85.0f)
            .set ("decay", 20.0f).set ("diffusion", 92.0f).set ("width", 175.0f)
            .set ("rev_algo", 2.0f).set ("rev_predelay", 60.0f).set ("rev_damping", 5500.0f).set ("rev_high_decay", 0.5f)
            .set ("sh_tone", 5500.0f).set ("sh_grain", 150.0f)
            .set ("lfo1_rate", 0.04f).set ("mod_lfo1_width", 20.0f).set ("lfo2_rate", 0.07f).set ("mod_lfo2_cutoff", 15.0f)
            .set ("st_side", 2.0f).set ("st_low_width", 90.0f).set ("tn_lp", 7500.0f).set ("eq1_gain", 2.0f)
            .p);

        v.push_back (B ("Floating Space", "Ambient", "Weightless: a slow reversed wash that turns around you in a frozen air")
            .set ("mix", 60.0f).set ("dry_level", -3.0f).set ("shimmer", 30.0f).set ("space", 88.0f).set ("decay", 22.0f).set ("width", 170.0f)
            .set ("rev_algo", 8.0f).set ("rev_input", 50.0f).set ("rev_damping", 6000.0f)
            .set ("rv_on", 1.0f).set ("rv_send", 80.0f).set ("rv_length", 3000.0f).set ("rv_density", 4.0f)
            .set ("rv_attack", 90.0f).set ("rv_release", 10.0f).set ("rv_smear", 80.0f)
            .set ("st_rot_depth", 60.0f).set ("st_rot_rate", 0.04f)
            .set ("lfo1_rate", 0.05f).set ("mod_lfo1_pan", 30.0f).set ("lfo3_rate", 0.08f).set ("mod_lfo3_size", 5.0f)
            .set ("tn_hp", 130.0f).set ("tn_lp", 10000.0f)
            .p);

        v.push_back (B ("Deep Atmosphere", "Ambient", "Far below the voice: slow grains an octave down in a dark, endless hall")
            .set ("mix", 65.0f).set ("dry_level", -4.0f).set ("wet_level", -2.0f).set ("shimmer", 35.0f).set ("pitch", -12.0f).set ("space", 92.0f)
            .set ("decay", 28.0f).set ("bloom", 18.0f).set ("width", 150.0f).set ("modulation", 40.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 2800.0f).set ("rev_low_xover", 400.0f).set ("rev_low_decay", 1.6f)
            .set ("rev_high_decay", 0.35f).set ("rev_mod_rate", 0.15f)
            .set ("sh_tone", 4000.0f).set ("sh_low_cut", 50.0f)
            .set ("gr_on", 1.0f).set ("gr_send", 70.0f).set ("gr_mode", 6.0f).set ("gr_size", 500.0f).set ("gr_density", 8.0f)
            .set ("gr_random", 10.0f).set ("gr_pitch", -12.0f).set ("gr_speed", 40.0f)
            .set ("lfo1_rate", 0.05f).set ("mod_lfo1_moddepth", 35.0f)
            .set ("st_depth", 40.0f).set ("st_low_width", 60.0f)
            .set ("tn_hp", 35.0f).set ("tn_lp", 4800.0f).set ("eq1_freq", 90.0f).set ("eq1_gain", 3.0f)
            .p);

        v.push_back (B ("Frozen Memories", "Ambient", "MORPH right: the grains hold your last phrase in every pause. Down: deeper")
            .set ("mix", 58.0f).set ("dry_level", -2.0f).set ("wet_level", -2.0f).set ("shimmer", 30.0f).set ("space", 85.0f).set ("decay", 45.0f)
            .set ("width", 160.0f)
            .set ("rev_algo", 8.0f).set ("rev_damping", 5500.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 55.0f).set ("gr_send", 60.0f).set ("gr_mode", 6.0f).set ("gr_size", 350.0f).set ("gr_density", 10.0f)
            .set ("gr_random", 20.0f).set ("gr_speed", 50.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 40.0f).set ("sp_send", 50.0f).set ("sp_sustain", 90.0f).set ("sp_smear", 75.0f).set ("sp_diffusion", 50.0f)
            .set ("tn_lp", 9000.0f)
            .set ("fz_release", 10.0f).set ("fz_motion", 55.0f).set ("fz_level", -3.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: Frozen mode - the grains hold the last phrase whenever you stop   C: live, dark, the halo falling   D: held and deep
            // (the corners move levels and tone, never a pitch: half-way positions stay in tune)
            .b ("rev_input", 40.0f).b ("gr_mode", 2.0f).b ("gr_level", 75.0f).b ("gr_size", 600.0f).b ("gr_density", 14.0f).b ("gr_random", 60.0f)
            .b ("sp_sustain", 100.0f).b ("sp_smear", 100.0f)
            .c ("decay", 55.0f).c ("rev_damping", 2800.0f).c ("sh_a_fb", 0.0f).c ("sh_c_fb", 60.0f).c ("gr_size", 700.0f).c ("gr_speed", 25.0f)
            .c ("sp_level", 55.0f).c ("sp_bright", -50.0f).c ("tn_lp", 3200.0f)
            .d ("rev_input", 30.0f).d ("rev_damping", 3200.0f).d ("sh_a_fb", 0.0f).d ("sh_c_fb", 60.0f)
            .d ("gr_mode", 2.0f).d ("gr_level", 80.0f).d ("gr_size", 900.0f).d ("gr_random", 80.0f).d ("gr_direction", 100.0f)
            .d ("sp_level", 60.0f).d ("sp_sustain", 100.0f).d ("sp_bright", -50.0f).d ("tn_lp", 4000.0f)
            .p);

        v.push_back (B ("Dreamscape", "Ambient", "The DREAM macro turned far up: the voice drifts off inside its own echoes")
            .set ("mix", 50.0f).set ("dry_level", -1.0f).set ("wet_level", -2.5f).set ("dream", 75.0f).set ("shimmer", 30.0f).set ("space", 60.0f)
            .set ("decay", 6.0f)
            .set ("rev_algo", 8.0f).set ("rev_damping", 7500.0f)
            .set ("cl_lower", 70.0f).set ("cl_fifth", 50.0f)
            .set ("gr_mode", 6.0f).set ("gr_size", 280.0f).set ("gr_pitch", 12.0f)
            .set ("rv_length", 1600.0f).set ("rv_shimmer", 25.0f)
            .set ("sp_sustain", 60.0f).set ("sp_harm", 25.0f).set ("sp_bright", 10.0f)
            .set ("tn_lp", 13000.0f)
            .p);

        v.push_back (B ("Velvet Pad", "Ambient", "Vocal-to-pad all the way: the voice is replaced by a pad of its own colour")
            .set ("mix", 55.0f).set ("wet_level", -2.0f).set ("pad", 88.0f).set ("shimmer", 25.0f).set ("decay", 3.5f).set ("width", 160.0f)
            .set ("rev_damping", 6000.0f)
            .set ("cl_upper", 70.0f).set ("cl_fifth", 30.0f)
            .set ("gr_mode", 2.0f).set ("gr_random", 45.0f)
            .set ("sp_motion", 35.0f).set ("sp_bright", -10.0f)
            .set ("tn_lp", 9000.0f).set ("eq1_gain", 1.5f)
            .p);

        v.push_back (B ("Pad Dissolve", "Ambient", "MORPH right and the singer melts into a pad; down and everything turns dark")
            .set ("mix", 45.0f).set ("shimmer", 30.0f).set ("space", 65.0f).set ("decay", 7.0f).set ("width", 140.0f)
            .set ("rev_algo", 4.0f).set ("rev_damping", 8500.0f)
            .set ("cl_fifth", 40.0f).set ("gr_mode", 6.0f).set ("sp_harm", 15.0f)
            .set ("tn_hp", 120.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: a bright pad instead of the voice   C: the voice, far off, its halo falling   D: a dark, deep pad
            .b ("pad", 90.0f).b ("shimmer", 45.0f).b ("decay", 4.0f).b ("width", 175.0f).b ("tn_exciter", 15.0f)
            .c ("mix", 60.0f).c ("decay", 14.0f).c ("rev_damping", 3500.0f).c ("sh_a_fb", 0.0f).c ("sh_c_fb", 70.0f)
            .c ("st_depth", 55.0f).c ("tn_lp", 4500.0f)
            .d ("pad", 90.0f).d ("decay", 5.0f).d ("width", 150.0f).d ("rev_damping", 3000.0f).d ("sh_a_fb", 0.0f).d ("sh_c_fb", 70.0f)
            .d ("cl_upper", 20.0f).d ("cl_lower", 180.0f).d ("sp_bright", -40.0f).d ("tn_lp", 3500.0f)
            .p);

        v.push_back (B ("Tidal Drift", "Ambient", "Slow tides: the wash widens and brightens, then draws back again")
            .set ("mix", 55.0f).set ("shimmer", 38.0f).set ("pitch", 5.0f).set ("space", 80.0f).set ("decay", 16.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 5000.0f)
            .set ("ev_on", 1.0f).evolve ("wave").set ("ev_sync", 0.0f).set ("ev_time", 60.0f).set ("ev_width", 45.0f).set ("ev_bright", 40.0f)
            .set ("ev_shimmer", 20.0f).set ("ev_mix", 15.0f)
            .set ("lfo1_rate", 0.03f).set ("mod_lfo1_size", 8.0f)
            .set ("st_mod_l", 25.0f).set ("st_mod_r", 35.0f).set ("st_mod_rate", 0.2f)
            .set ("tn_lp", 5500.0f)
            .p);

        v.push_back (B ("Glacier", "Ambient", "The reverb is held, smeared and stretched into slow, icy overtones")
            .set ("mix", 62.0f).set ("routing", 2.0f).set ("dry_level", -3.0f).set ("shimmer", 20.0f).set ("space", 90.0f).set ("decay", 30.0f)
            .set ("width", 170.0f)
            .set ("rev_algo", 8.0f).set ("rev_level", 45.0f).set ("rev_damping", 9000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 80.0f).set ("sp_sustain", 92.0f).set ("sp_smear", 92.0f).set ("sp_stretch", 28.0f)
            .set ("sp_diffusion", 60.0f).set ("sp_motion", 30.0f).set ("sp_motion_rate", 0.05f).set ("sp_bright", 20.0f)
            .set ("mod_rnd_diff", 15.0f).set ("rnd_rate", 0.1f).set ("rnd_smooth", 100.0f)
            .set ("tn_hp", 200.0f).set ("tn_lp", 12000.0f)
            .p);

        v.push_back (B ("Worn Tape Loop", "Ambient", "The last three seconds keep returning, like a loop on tired tape")
            .set ("mix", 52.0f).set ("shimmer", 20.0f).set ("space", 60.0f).set ("decay", 9.0f).set ("width", 110.0f)
            .set ("rev_algo", 6.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 65.0f).set ("gr_send", 55.0f).set ("gr_size", 400.0f).set ("gr_density", 6.0f).set ("gr_position", 50.0f)
            .set ("gr_random", 12.0f).set ("gr_overlap", 100.0f).set ("gr_feedback", 62.0f).set ("gr_spread", 60.0f)
            .set ("lfo1_rate", 0.33f).set ("mod_lfo1_pitch", 2.5f).set ("mod_rnd_pitch", 1.0f).set ("rnd_rate", 2.0f).set ("rnd_smooth", 80.0f)
            .set ("tn_hp", 150.0f).set ("tn_lp", 6000.0f).set ("tn_drive", 15.0f).set ("tn_sat_type", 1.0f).set ("tn_tape", 72.0f).set ("tn_noise", 22.0f)
            .set ("eq2_freq", 700.0f).set ("eq2_gain", 2.0f)
            .p);

        v.push_back (B ("Morning Mist", "Ambient", "A fine drizzle of tiny octave grains over a slowly blooming space")
            .set ("mix", 50.0f).set ("shimmer", 30.0f).set ("space", 72.0f).set ("decay", 12.0f).set ("width", 165.0f)
            .set ("rev_algo", 4.0f).set ("rev_input", 60.0f).set ("rev_damping", 10000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 50.0f).set ("gr_send", 80.0f).set ("gr_mode", 1.0f).set ("gr_size", 38.0f).set ("gr_density", 70.0f)
            .set ("gr_position", 5.0f).set ("gr_random", 75.0f).set ("gr_pitch", 12.0f).set ("gr_overlap", 85.0f).set ("gr_spread", 100.0f)
            .set ("lfo2_rate", 0.09f).set ("mod_lfo2_grsize", 30.0f)
            .set ("st_pan_depth", 20.0f).set ("st_pan_rate", 0.1f)
            .set ("tn_hp", 420.0f).set ("tn_exciter", 12.0f)
            .p);

        v.push_back (B ("Stars Come Out", "Ambient", "Sparse grains at random octaves and fifths twinkle above a long, dark space")
            .set ("mix", 55.0f).set ("shimmer", 25.0f).set ("pitch", 19.0f).set ("space", 85.0f).set ("decay", 18.0f).set ("width", 180.0f)
            .set ("rev_algo", 2.0f).set ("rev_input", 55.0f).set ("rev_damping", 7000.0f).set ("sh_tone", 10000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 45.0f).set ("gr_send", 85.0f).set ("gr_mode", 5.0f).set ("gr_size", 110.0f).set ("gr_density", 5.0f)
            .set ("gr_position", 20.0f).set ("gr_random", 60.0f).set ("gr_pitch", 12.0f).set ("gr_spread", 100.0f)
            .set ("ev_on", 1.0f).evolve ("valley").set ("ev_sync", 0.0f).set ("ev_time", 70.0f).set ("ev_bright", 35.0f).set ("ev_shimmer", 25.0f)
            .set ("mod_rnd_shimmer", 15.0f).set ("rnd_rate", 0.25f)
            .set ("st_diffusion", 40.0f).set ("tn_hp", 380.0f).set ("tn_lp", 14000.0f)
            .p);

        v.push_back (B ("Ocean Floor", "Ambient", "Under water: a slow resonant swell, muffled voice, light far above")
            .set ("mix", 62.0f).set ("dry_level", -4.0f).set ("wet_level", -2.0f).set ("shimmer", 28.0f).set ("pitch", -12.0f).set ("space", 88.0f)
            .set ("decay", 20.0f).set ("width", 150.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 2200.0f).set ("rev_low_decay", 1.6f)
            .set ("sp_on", 1.0f).set ("sp_level", 45.0f).set ("sp_send", 60.0f).set ("sp_sustain", 65.0f).set ("sp_diffusion", 60.0f)
            .set ("sp_motion", 60.0f).set ("sp_motion_rate", 0.2f).set ("sp_bright", -55.0f)
            .set ("lfo1_rate", 0.06f).set ("mod_lfo1_cutoff", 28.0f).set ("lfo2_rate", 0.11f).set ("mod_lfo2_width", 20.0f)
            .set ("st_depth", 55.0f).set ("st_mod_l", 40.0f).set ("st_mod_r", 40.0f).set ("st_mod_rate", 0.15f)
            .set ("tn_lp", 1900.0f).set ("tn_res", 32.0f).set ("eq1_gain", 3.0f).set ("dry_lp", 5000.0f)
            .p);

        v.push_back (B ("Weather Systems", "Ambient", "MORPH between calm cloud, fine rain, dark fog and a bright storm")
            .set ("mix", 55.0f).set ("shimmer", 35.0f).set ("space", 78.0f).set ("decay", 14.0f).set ("width", 150.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 7000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 0.0f).set ("gr_send", 0.0f).set ("gr_mode", 1.0f).set ("gr_size", 40.0f).set ("gr_density", 40.0f)
            .set ("gr_random", 80.0f).set ("gr_pitch", 12.0f).set ("gr_spread", 100.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 0.0f).set ("sp_send", 0.0f).set ("sp_sustain", 60.0f)
            .set ("tn_hp", 110.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: rain - dense, tiny octave grains   C: fog - the voice as dark, diffuse breath   D: storm
            .b ("shimmer", 20.0f).b ("gr_level", 75.0f).b ("gr_send", 60.0f).b ("gr_size", 25.0f).b ("gr_density", 90.0f)
            .b ("tn_hp", 400.0f)
            .c ("shimmer", 5.0f).c ("width", 100.0f).c ("rev_input", 20.0f).c ("rev_damping", 2500.0f).c ("sp_level", 80.0f).c ("sp_send", 80.0f)
            .c ("sp_sustain", 85.0f).c ("sp_diffusion", 100.0f).c ("st_depth", 50.0f).c ("tn_lp", 4000.0f)
            .d ("shimmer", 80.0f).d ("bloom", 40.0f).d ("width", 190.0f).d ("modulation", 90.0f).d ("rev_mod_rate", 2.5f)
            .d ("gr_level", 60.0f).d ("gr_size", 60.0f).d ("gr_density", 150.0f).d ("sp_level", 50.0f).d ("sp_motion", 100.0f).d ("sp_motion_rate", 3.0f)
            .d ("st_rot_depth", 70.0f).d ("st_rot_rate", 0.5f).d ("tn_drive", 30.0f)
            .p);

        v.push_back (B ("Reverse Tide", "Ambient", "Six reversed streams feed a spectral hold and a long space: a slow tide")
            .set ("mix", 58.0f).set ("routing", 1.0f).set ("order", 16.0f).set ("dry_level", -2.0f).set ("wet_level", -2.0f)
            .set ("shimmer", 30.0f).set ("space", 82.0f).set ("decay", 18.0f).set ("width", 165.0f)
            .set ("rev_algo", 2.0f).set ("rev_input", 0.0f).set ("rev_damping", 6500.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 65.0f).set ("rv_send", 100.0f).set ("rv_length", 4000.0f).set ("rv_density", 6.0f)
            .set ("rv_attack", 80.0f).set ("rv_release", 20.0f).set ("rv_feedback", 60.0f).set ("rv_smear", 90.0f).set ("rv_shimmer", 20.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 50.0f).set ("sp_send", 70.0f).set ("sp_sustain", 80.0f).set ("sp_smear", 60.0f)
            .set ("lfo2_rate", 0.06f).set ("mod_lfo2_width", 18.0f)
            .set ("tn_lp", 9500.0f)
            .p);

        v.push_back (B ("Drone Garden", "Ambient", "Each note is held for twenty seconds and grows harmonics: sing chords slowly")
            .set ("mix", 60.0f).set ("dry_level", -4.0f).set ("wet_level", -2.0f).set ("shimmer", 15.0f).set ("space", 85.0f).set ("decay", 16.0f)
            .set ("width", 150.0f)
            .set ("rev_algo", 1.0f).set ("rev_input", 30.0f).set ("rev_damping", 5000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 80.0f).set ("sp_send", 60.0f).set ("sp_sustain", 100.0f).set ("sp_smear", 95.0f).set ("sp_harm", 70.0f)
            .set ("sp_diffusion", 30.0f).set ("sp_motion", 35.0f).set ("sp_motion_rate", 0.07f)
            .set ("cl_on", 1.0f).set ("cl_level", 45.0f).set ("cl_send", 50.0f).set ("cl_density", 2.0f)
            .layer (1, -12.0f, 100.0f, -30.0f).set ("cl1_cutoff", 3000.0f)
            .layer (2, -12.0f, 80.0f, 30.0f).set ("cl2_fine", 10.0f).set ("cl2_cutoff", 3000.0f)
            .set ("tn_lp", 8500.0f)
            .p);

        v.push_back (B ("Warm Blanket", "Ambient", "Six detuned copies of the voice in a long, dark plate: thick, slow, warm")
            .set ("mix", 48.0f).set ("wet_level", -1.5f).set ("pad", 18.0f).set ("shimmer", 25.0f).set ("space", 70.0f).set ("decay", 9.0f)
            .set ("width", 150.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 4800.0f)
            .set ("cl_on", 1.0f).set ("cl_send", 70.0f).set ("cl_density", 6.0f).set ("cl_random", 25.0f).set ("cl_mod", 45.0f).set ("cl_mod_rate", 0.3f)
            .layer (1, 0.0f, 100.0f, -90.0f).set ("cl1_fine", 12.0f)
            .layer (2, 0.0f, 100.0f, 90.0f).set ("cl2_fine", -12.0f)
            .layer (3, 0.0f, 70.0f, -45.0f).set ("cl3_fine", 22.0f).set ("cl3_delay", 18.0f)
            .layer (4, 0.0f, 70.0f, 45.0f).set ("cl4_fine", -22.0f).set ("cl4_delay", 26.0f)
            .layer (5, -12.0f, 45.0f, 0.0f).set ("cl5_cutoff", 3500.0f)
            .layer (6, 0.0f, 60.0f, 0.0f).set ("cl6_fine", 5.0f).set ("cl6_delay", 40.0f)
            .set ("tn_lp", 6200.0f).set ("tn_drive", 22.0f).set ("eq1_gain", 3.0f).set ("dry_drive", 15.0f)
            .p);

        v.push_back (B ("Stillness", "Ambient", "A chamber that never decays: tones gather and stand, a halo comes and goes")
            .set ("mix", 55.0f).set ("wet_level", -4.0f).set ("shimmer", 0.0f).set ("space", 95.0f).set ("decay", 60.0f).set ("diffusion", 100.0f)
            .set ("width", 150.0f).set ("modulation", 15.0f)
            .set ("rev_algo", 5.0f).set ("rev_input", 35.0f).set ("rev_damping", 6000.0f).set ("rev_mod_rate", 0.1f)
            .set ("ev_on", 1.0f).evolve ("arc").set ("ev_sync", 0.0f).set ("ev_time", 90.0f).set ("ev_shimmer", 35.0f).set ("ev_bright", 30.0f)
            .set ("tn_lp", 6000.0f)
            .set ("fz_mode", 1.0f).set ("fz_release", 12.0f)
            .p);

        v.push_back (B ("Slow Circles", "Ambient", "Reversed grains wander through the last seconds while the image circles you")
            .set ("mix", 52.0f).set ("shimmer", 30.0f).set ("space", 70.0f).set ("decay", 12.0f).set ("width", 160.0f)
            .set ("rev_algo", 4.0f).set ("rev_damping", 7000.0f)
            .set ("gr_on", 1.0f).set ("gr_send", 60.0f).set ("gr_mode", 3.0f).set ("gr_size", 320.0f).set ("gr_density", 14.0f).set ("gr_position", 30.0f)
            .set ("gr_random", 35.0f).set ("gr_speed", 0.0f).set ("gr_overlap", 95.0f)
            .set ("lfo3_rate", 0.07f).set ("mod_lfo3_grpos", 45.0f).set ("lfo1_rate", 0.05f).set ("mod_lfo1_pan", 35.0f)
            .set ("lfo2_shape", 0.0f).set ("lfo2_rate", 0.05f).set ("lfo2_phase", 90.0f).set ("mod_lfo2_width", 20.0f)
            .set ("st_rot_depth", 85.0f).set ("st_rot_rate", 0.05f).set ("st_pan_depth", 20.0f).set ("st_pan_rate", 0.03f)
            .set ("tn_lp", 11000.0f)
            .p);

        v.push_back (B ("Distant Choir", "Ambient", "A choir far off in the fog: late, soft-edged, half voice and half pad")
            .set ("mix", 60.0f).set ("dry_level", -3.0f).set ("wet_level", -2.0f).set ("pad", 22.0f).set ("shimmer", 25.0f).set ("space", 90.0f)
            .set ("decay", 16.0f).set ("width", 150.0f)
            .set ("rev_algo", 1.0f).set ("rev_input", 40.0f).set ("rev_predelay", 110.0f).set ("rev_damping", 4500.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 65.0f).set ("cl_send", 90.0f).set ("cl_density", 6.0f).set ("cl_random", 50.0f)
            .layer (1, 0.0f, 100.0f, -60.0f).set ("cl1_fine", 10.0f).set ("cl1_formant", 2.0f).set ("cl1_delay", 40.0f)
            .layer (2, 0.0f, 100.0f, 60.0f).set ("cl2_fine", -10.0f).set ("cl2_formant", -3.0f).set ("cl2_delay", 75.0f)
            .layer (3, 12.0f, 60.0f, -30.0f).set ("cl3_formant", -2.0f).set ("cl3_delay", 110.0f)
            .layer (4, -12.0f, 60.0f, 30.0f).set ("cl4_formant", 3.0f).set ("cl4_delay", 55.0f).set ("cl4_cutoff", 4000.0f)
            .layer (5, 7.0f, 35.0f, 80.0f).set ("cl5_delay", 150.0f)
            .layer (6, 0.0f, 70.0f, -85.0f).set ("cl6_fine", 18.0f).set ("cl6_formant", 4.0f).set ("cl6_delay", 190.0f)
            .set ("st_depth", 70.0f).set ("tn_hp", 200.0f).set ("tn_lp", 6500.0f)
            .p);

        v.push_back (B ("Slow Sunrise", "Ambient", "Two minutes from a dark, narrow glow to full light. Plays once, then stays")
            .set ("mix", 50.0f).set ("shimmer", 20.0f).set ("space", 80.0f).set ("decay", 14.0f).set ("width", 90.0f)
            .set ("rev_damping", 2500.0f).set ("sh_tone", 4000.0f)
            .set ("ev_on", 1.0f).evolve ("rise").set ("ev_sync", 0.0f).set ("ev_time", 120.0f).set ("ev_mode", 1.0f)
            .set ("ev_bright", 90.0f).set ("ev_shimmer", 45.0f).set ("ev_width", 50.0f)
            .set ("tn_lp", 1500.0f).set ("eq1_gain", 2.0f)
            .p);
    }

    // ===================================================================================
    //  ELECTRONIC
    // ===================================================================================
    void electronic (std::vector<FactoryPreset>& v)
    {
        v.push_back (B ("Melodic Vocal", "Electronic", "Tight ducked plate with an octave echo trailing an eighth behind (at 120 bpm)")
            .set ("mix", 30.0f).set ("shimmer", 35.0f).set ("space", 45.0f).set ("decay", 2.8f).set ("width", 150.0f)
            .set ("rev_algo", 7.0f).set ("rev_predelay", 62.0f).set ("rev_damping", 10500.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 30.0f).set ("cl_send", 90.0f).set ("cl_density", 1.0f)
            .layer (1, 12.0f, 100.0f, 30.0f).set ("cl1_delay", 250.0f)
            .set ("lfo2_sync", 1.0f).set ("lfo2_div", 2.0f).set ("mod_lfo2_width", 15.0f)
            .set ("tn_hp", 220.0f).set ("tn_drive", 15.0f).set ("tn_sat_type", 1.0f).set ("eq4_gain", 2.0f)
            .set ("duck", 45.0f).set ("duck_release", 220.0f)
            .p);

        v.push_back (B ("Progressive Atmosphere", "Electronic", "A sixteen-bar opening: filter, width and halo rise while the bar pulses")
            .set ("mix", 36.0f).set ("shimmer", 42.0f).set ("space", 68.0f).set ("decay", 6.0f).set ("width", 110.0f)
            .set ("rev_algo", 2.0f).set ("rev_predelay", 30.0f).set ("rev_damping", 7000.0f).set ("sh_b_fb", 35.0f)
            .set ("ev_on", 1.0f).evolve ("rise").set ("ev_bars", 4.0f).set ("ev_bright", 60.0f).set ("ev_width", 45.0f)
            .set ("ev_shimmer", 30.0f).set ("ev_reverb", 25.0f)
            .set ("lfo1_sync", 1.0f).set ("mod_lfo1_cutoff", 18.0f)
            .set ("tn_lp", 3200.0f).set ("tn_res", 18.0f).set ("tn_drive", 10.0f).set ("tn_sat_type", 2.0f)
            .set ("duck", 40.0f)
            .p);

        v.push_back (B ("Techno Space", "Electronic", "Dark, resonant and locked to the beat: the filter plucks on every quarter")
            .set ("mix", 32.0f).set ("wet_level", -2.0f).set ("shimmer", 15.0f).set ("space", 60.0f).set ("decay", 4.2f).set ("width", 130.0f)
            .set ("rev_algo", 6.0f).set ("rev_predelay", 0.0f).set ("rev_damping", 5000.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 35.0f).set ("rv_send", 40.0f).set ("rv_sync", 1.0f).set ("rv_div", 1.0f)
            .set ("rv_density", 1.0f).set ("rv_attack", 70.0f)
            .set ("lfo4_sync", 1.0f).set ("lfo4_div", 5.0f).set ("lfo4_smooth", 12.0f).set ("mod_lfo4_cutoff", -55.0f)
            .set ("st_low_width", 0.0f)
            .set ("tn_hp", 180.0f).set ("tn_lp", 2400.0f).set ("tn_res", 48.0f).set ("tn_drive", 30.0f).set ("tn_sat_type", 2.0f)
            .set ("duck", 50.0f).set ("duck_release", 160.0f)
            .p);

        v.push_back (B ("Future Vocal", "Electronic", "Bright formant-shifted octaves, chopped into sixteenths in a glossy room")
            .set ("mix", 32.0f).set ("routing", 1.0f).set ("shimmer", 38.0f).set ("space", 40.0f).set ("decay", 2.6f).set ("width", 160.0f)
            .set ("rev_algo", 5.0f).set ("rev_damping", 15000.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 50.0f).set ("cl_density", 2.0f)
            .layer (1, 12.0f, 100.0f, -40.0f).set ("cl1_formant", 4.0f)
            .layer (2, 12.0f, 80.0f, 40.0f).set ("cl2_fine", -10.0f).set ("cl2_formant", 5.0f).set ("cl2_delay", 20.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 45.0f).set ("gr_send", 55.0f).set ("gr_mode", 4.0f).set ("gr_size", 70.0f).set ("gr_density", 9.0f)
            .set ("gr_position", 2.0f).set ("gr_random", 35.0f).set ("gr_spread", 100.0f)
            .set ("tn_hp", 260.0f).set ("tn_drive", 12.0f).set ("tn_sat_type", 2.0f).set ("tn_exciter", 40.0f).set ("eq4_gain", 3.0f)
            .set ("duck", 35.0f)
            .p);

        v.push_back (B ("Wide Horizon", "Electronic", "As wide as it goes and still mono-safe; the width breathes every four bars")
            .set ("mix", 34.0f).set ("shimmer", 30.0f).set ("space", 58.0f).set ("decay", 3.5f).set ("width", 190.0f)
            .set ("rev_damping", 11000.0f)
            .set ("st_side", 2.5f).set ("st_low_width", 20.0f).set ("st_xover", 260.0f).set ("st_diffusion", 60.0f).set ("st_asym", 35.0f)
            .set ("st_mod_l", 35.0f).set ("st_mod_r", 45.0f).set ("st_mod_rate", 0.5f)
            .set ("lfo2_sync", 1.0f).set ("lfo2_div", 1.0f).set ("mod_lfo2_width", 20.0f)
            .set ("tn_hp", 200.0f).set ("eq4_gain", 2.0f).set ("duck", 30.0f)
            .p);

        v.push_back (B ("Digital Angel", "Electronic", "Octave and double-octave halo through a nine-bit converter, flickering in time")
            .set ("mix", 34.0f).set ("wet_level", -2.0f).set ("shimmer", 62.0f).set ("space", 50.0f).set ("decay", 4.0f).set ("width", 155.0f)
            .set ("rev_algo", 5.0f).set ("rev_damping", 16000.0f)
            .set ("sh_b_pitch", 24.0f).set ("sh_b_fb", 50.0f).set ("sh_c_pitch", 19.0f).set ("sh_c_fb", 25.0f)
            .set ("sh_tone", 12000.0f).set ("sh_grain", 45.0f)
            .set ("lfo3_sync", 1.0f).set ("lfo3_div", 6.0f).set ("mod_lfo3_shimmer", 20.0f)
            .set ("tn_hp", 250.0f).set ("tn_lp", 15000.0f).set ("tn_exciter", 25.0f).set ("tn_bits", 9.0f).set ("tn_rate", 5.0f)
            .set ("duck", 25.0f)
            .p);

        v.push_back (B ("Sidechain Cathedral", "Electronic", "A huge space that pumps and dims: feed the kick to the side-chain input")
            .set ("mix", 40.0f).set ("shimmer", 35.0f).set ("space", 80.0f).set ("decay", 6.0f).set ("width", 170.0f)
            .set ("rev_algo", 1.0f).set ("rev_damping", 9000.0f).set ("sh_tone", 9000.0f)
            .set ("mod_env_cutoff", -60.0f).set ("env_source", 1.0f).set ("env_attack", 5.0f).set ("env_release", 200.0f)
            .set ("st_mid", -3.0f).set ("st_side", 2.0f).set ("st_low_width", 30.0f)
            .set ("tn_hp", 160.0f).set ("tn_drive", 8.0f).set ("eq1_gain", -3.0f)
            .set ("duck", 60.0f).set ("duck_source", 1.0f).set ("duck_release", 190.0f)
            .p);

        v.push_back (B ("Gated Sky", "Electronic", "A soft cloud opened and shut in eighth notes by a square-wave filter")
            .set ("mix", 38.0f).set ("shimmer", 45.0f).set ("space", 62.0f).set ("decay", 5.5f).set ("width", 160.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 9000.0f).set ("sh_tone", 10000.0f)
            .set ("lfo2_shape", 2.0f).set ("lfo2_sync", 1.0f).set ("lfo2_div", 6.0f).set ("lfo2_smooth", 18.0f).set ("mod_lfo2_cutoff", -100.0f)
            .set ("tn_hp", 200.0f).set ("tn_lp", 2500.0f).set ("tn_res", 15.0f)
            .set ("duck", 20.0f)
            .p);

        v.push_back (B ("Sixteenth Sparks", "Electronic", "The plate's tail is chopped into sixteenth-note sparks an octave up")
            .set ("mix", 32.0f).set ("routing", 2.0f).set ("shimmer", 20.0f).set ("pitch", 24.0f).set ("space", 42.0f).set ("decay", 3.0f)
            .set ("width", 160.0f)
            .set ("rev_algo", 7.0f).set ("rev_level", 50.0f).set ("rev_predelay", 10.0f).set ("rev_damping", 12000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 75.0f).set ("gr_mode", 4.0f).set ("gr_size", 60.0f).set ("gr_density", 9.0f).set ("gr_position", 1.0f)
            .set ("gr_random", 45.0f).set ("gr_pitch", 12.0f).set ("gr_overlap", 60.0f).set ("gr_direction", 15.0f).set ("gr_spread", 100.0f)
            .set ("tn_hp", 300.0f).set ("tn_exciter", 18.0f).set ("duck", 30.0f)
            .p);

        v.push_back (B ("Backbeat Reverse", "Electronic", "Reversed echoes on dotted quarters, each an octave above the one before")
            .set ("mix", 34.0f).set ("shimmer", 25.0f).set ("space", 40.0f).set ("decay", 2.4f).set ("width", 150.0f)
            .set ("rev_algo", 5.0f).set ("rev_damping", 12000.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 70.0f).set ("rv_send", 35.0f).set ("rv_sync", 1.0f).set ("rv_div", 4.0f).set ("rv_density", 1.0f)
            .set ("rv_pitch", 12.0f).set ("rv_attack", 90.0f).set ("rv_release", 4.0f).set ("rv_feedback", 35.0f).set ("rv_smear", 20.0f)
            .set ("lfo4_sync", 1.0f).set ("lfo4_div", 5.0f).set ("lfo4_smooth", 20.0f).set ("mod_lfo4_width", 25.0f)
            .set ("tn_hp", 180.0f).set ("tn_drive", 14.0f).set ("tn_sat_type", 1.0f).set ("duck", 28.0f)
            .p);

        v.push_back (B ("Chopped And Scattered", "Electronic", "Glitch: random slices at random intervals, thrown around on sixteenths")
            .set ("mix", 33.0f).set ("shimmer", 10.0f).set ("space", 35.0f).set ("decay", 1.8f).set ("width", 150.0f)
            .set ("rev_algo", 7.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 70.0f).set ("gr_send", 30.0f).set ("gr_mode", 5.0f).set ("gr_size", 90.0f).set ("gr_density", 14.0f)
            .set ("gr_position", 8.0f).set ("gr_random", 55.0f).set ("gr_spread", 100.0f)
            .set ("lfo3_shape", 5.0f).set ("lfo3_sync", 1.0f).set ("lfo3_div", 7.0f).set ("mod_lfo3_grpos", 35.0f).set ("mod_lfo3_pan", 40.0f)
            .set ("tn_hp", 200.0f).set ("tn_drive", 20.0f).set ("tn_sat_type", 2.0f).set ("tn_bits", 12.0f)
            .set ("duck", 30.0f)
            .p);

        v.push_back (B ("Acid Halo", "Electronic", "The voice opens a squelching filter in front of a short, driven plate")
            .set ("mix", 30.0f).set ("wet_level", -4.0f).set ("tone_pos", 1.0f).set ("shimmer", 30.0f).set ("space", 38.0f).set ("decay", 2.0f)
            .set ("width", 135.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 9000.0f)
            .set ("mod_env_cutoff", 65.0f).set ("env_attack", 8.0f).set ("env_release", 180.0f).set ("env_sens", 65.0f)
            .set ("tn_hp", 150.0f).set ("tn_lp", 1400.0f).set ("tn_res", 78.0f).set ("tn_drive", 45.0f).set ("tn_sat_type", 2.0f)
            .set ("duck", 20.0f)
            .p);

        v.push_back (B ("Unison Stack", "Electronic", "Eight detuned copies panned wall to wall: a supersaw made of your voice")
            .set ("mix", 36.0f).set ("shimmer", 15.0f).set ("space", 45.0f).set ("decay", 2.2f).set ("width", 180.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 80.0f).set ("cl_send", 45.0f).set ("cl_density", 8.0f).set ("cl_spread", 100.0f)
            .set ("cl_random", 30.0f).set ("cl_mod", 40.0f).set ("cl_mod_rate", 0.8f)
            .layer (1, 0.0f, 100.0f, -100.0f).set ("cl1_fine", 8.0f).set ("cl1_delay", 5.0f)
            .layer (2, 0.0f, 100.0f, 100.0f).set ("cl2_fine", -8.0f).set ("cl2_delay", 9.0f)
            .layer (3, 0.0f, 85.0f, -60.0f).set ("cl3_fine", 19.0f).set ("cl3_delay", 14.0f)
            .layer (4, 0.0f, 85.0f, 60.0f).set ("cl4_fine", -19.0f).set ("cl4_delay", 18.0f)
            .layer (5, 0.0f, 65.0f, -30.0f).set ("cl5_fine", 31.0f).set ("cl5_delay", 23.0f)
            .layer (6, 0.0f, 65.0f, 30.0f).set ("cl6_fine", -31.0f).set ("cl6_delay", 27.0f)
            .layer (7, 12.0f, 45.0f, -80.0f).set ("cl7_fine", 10.0f).set ("cl7_delay", 12.0f)
            .layer (8, -12.0f, 45.0f, 80.0f).set ("cl8_fine", -10.0f).set ("cl8_delay", 16.0f).set ("cl8_cutoff", 5000.0f)
            .set ("st_low_width", 30.0f)
            .set ("tn_hp", 160.0f).set ("tn_drive", 25.0f).set ("tn_sat_type", 2.0f).set ("tn_exciter", 20.0f).set ("eq4_gain", 2.0f)
            .set ("duck", 25.0f)
            .p);

        v.push_back (B ("Lo-Fi Bedroom", "Electronic", "Twelve bits, tired tape, a soft grain echo, a small dull plate: bedroom haze")
            .set ("mix", 30.0f).set ("shimmer", 12.0f).set ("space", 35.0f).set ("decay", 1.9f).set ("width", 85.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 5000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 40.0f).set ("gr_send", 30.0f).set ("gr_size", 200.0f).set ("gr_density", 14.0f).set ("gr_position", 6.0f)
            .set ("gr_random", 10.0f).set ("gr_overlap", 95.0f).set ("gr_feedback", 35.0f).set ("gr_spread", 40.0f)
            .set ("lfo1_rate", 0.5f).set ("mod_lfo1_size", 5.0f).set ("mod_lfo1_pitch", 2.0f)
            .set ("st_low_width", 0.0f)
            .set ("tn_hp", 180.0f).set ("tn_lp", 5800.0f).set ("tn_drive", 20.0f).set ("tn_sat_type", 1.0f).set ("tn_tape", 60.0f)
            .set ("tn_bits", 12.0f).set ("tn_rate", 3.0f).set ("tn_noise", 28.0f).set ("eq2_freq", 800.0f).set ("eq2_gain", 2.5f)
            .set ("dry_lp", 11000.0f).set ("dry_drive", 20.0f)
            .p);

        v.push_back (B ("Sixteen Bar Build", "Electronic", "A build-up: grains speed from quarters to a roll while pitch and filter rise")
            .set ("mix", 30.0f).set ("shimmer", 30.0f).set ("pitch", 0.0f).set ("decay", 3.5f).set ("width", 110.0f)
            .set ("rev_damping", 7000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 55.0f).set ("gr_send", 60.0f).set ("gr_mode", 4.0f).set ("gr_size", 80.0f).set ("gr_density", 2.2f)
            .set ("gr_position", 0.0f).set ("gr_random", 30.0f)
            .set ("ev_on", 1.0f).evolve ("swell").set ("ev_bars", 4.0f).set ("ev_grain", 58.0f).set ("ev_pitch", 100.0f).set ("ev_bright", 65.0f)
            .set ("ev_width", 40.0f).set ("ev_mix", 30.0f)
            .set ("tn_hp", 250.0f).set ("tn_lp", 2800.0f).set ("tn_res", 22.0f).set ("tn_drive", 15.0f).set ("tn_sat_type", 2.0f)
            .set ("duck", 20.0f)
            .p);

        v.push_back (B ("Metal Sheen", "Electronic", "Added octave and twelfth partials give the voice a hard synthetic sheen")
            .set ("mix", 33.0f).set ("shimmer", 20.0f).set ("space", 40.0f).set ("decay", 2.2f).set ("width", 150.0f)
            .set ("rev_algo", 5.0f).set ("rev_damping", 15000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 70.0f).set ("sp_send", 45.0f).set ("sp_sustain", 35.0f).set ("sp_smear", 0.0f).set ("sp_harm", 85.0f)
            .set ("sp_diffusion", 0.0f).set ("sp_motion", 0.0f).set ("sp_bright", 35.0f)
            .set ("tn_hp", 300.0f).set ("tn_exciter", 30.0f).set ("eq3_freq", 3200.0f).set ("eq3_gain", -2.0f)
            .set ("duck", 30.0f)
            .p);

        v.push_back (B ("Dub Chamber", "Electronic", "Dotted-eighth reverse echoes sink into a dark, resonant, swaying tank")
            .set ("mix", 36.0f).set ("wet_level", -2.0f).set ("shimmer", 10.0f).set ("decay", 3.8f).set ("width", 140.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 3500.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 70.0f).set ("rv_send", 55.0f).set ("rv_sync", 1.0f).set ("rv_div", 2.0f).set ("rv_density", 1.0f)
            .set ("rv_attack", 60.0f).set ("rv_release", 15.0f).set ("rv_feedback", 66.0f).set ("rv_smear", 30.0f)
            .set ("lfo1_rate", 0.08f).set ("mod_lfo1_cutoff", 30.0f)
            .set ("st_pan_depth", 30.0f).set ("st_pan_rate", 0.18f)
            .set ("tn_hp", 130.0f).set ("tn_lp", 2200.0f).set ("tn_res", 36.0f).set ("tn_drive", 35.0f).set ("tn_sat_type", 1.0f).set ("tn_tape", 30.0f)
            .set ("duck", 25.0f)
            .p);

        v.push_back (B ("Neon Quadrant", "Electronic", "MORPH: tight plate, octave sixteenths, dark dub filter, wide voice stack")
            .set ("mix", 28.0f).set ("shimmer", 20.0f).set ("space", 40.0f).set ("decay", 1.8f).set ("width", 140.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 11000.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 0.0f).set ("gr_send", 0.0f).set ("gr_mode", 4.0f).set ("gr_size", 65.0f).set ("gr_density", 9.0f)
            .set ("gr_position", 1.0f).set ("gr_pitch", 12.0f).set ("gr_spread", 100.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 0.0f).set ("cl_send", 0.0f).set ("cl_spread", 100.0f)
            .layer (1, 0.0f, 100.0f, -100.0f).set ("cl1_fine", 12.0f)
            .layer (2, 0.0f, 100.0f, 100.0f).set ("cl2_fine", -12.0f)
            .layer (3, 0.0f, 70.0f, -50.0f).set ("cl3_fine", 25.0f)
            .layer (4, 0.0f, 70.0f, 50.0f).set ("cl4_fine", -25.0f)
            .set ("tn_hp", 200.0f).set ("tn_sat_type", 2.0f).set ("duck", 40.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("shimmer", 35.0f).b ("gr_level", 75.0f).b ("gr_send", 50.0f).b ("tn_exciter", 20.0f)
            .c ("mix", 40.0f).c ("decay", 5.0f).c ("width", 110.0f).c ("rev_algo", 6.0f).c ("rev_damping", 3000.0f)
            .c ("tn_lp", 1800.0f).c ("tn_res", 45.0f).c ("tn_drive", 35.0f)
            .d ("shimmer", 30.0f).d ("decay", 3.0f).d ("width", 195.0f).d ("cl_level", 85.0f).d ("cl_send", 50.0f)
            .d ("tn_drive", 20.0f).d ("tn_exciter", 30.0f)
            .p);

        v.push_back (B ("Cutoff Playground", "Electronic", "MORPH is the filter: left to right opens it, downwards adds squelch and drive")
            .set ("mix", 36.0f).set ("shimmer", 30.0f).set ("space", 60.0f).set ("decay", 4.0f).set ("width", 140.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 9000.0f)
            .set ("tn_hp", 120.0f).set ("tn_lp", 900.0f).set ("tn_res", 20.0f).set ("tn_sat_type", 2.0f)
            .set ("duck", 25.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("shimmer", 50.0f).b ("tn_lp", 18000.0f).b ("tn_exciter", 20.0f)
            .c ("wet_level", -5.0f).c ("tn_lp", 700.0f).c ("tn_res", 80.0f).c ("tn_drive", 55.0f)
            .d ("wet_level", -5.0f).d ("shimmer", 50.0f).d ("tn_hp", 600.0f).d ("tn_lp", 9000.0f).d ("tn_res", 80.0f).d ("tn_drive", 55.0f)
            .p);

        v.push_back (B ("Drop And Build", "Electronic", "MORPH through a track: drop (tight), break (huge), build (thin), peak (bright)")
            .set ("mix", 20.0f).set ("shimmer", 10.0f).set ("space", 35.0f).set ("decay", 1.5f).set ("width", 130.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 9000.0f).set ("sh_b_pitch", 24.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 0.0f).set ("gr_send", 0.0f).set ("gr_mode", 4.0f).set ("gr_size", 55.0f).set ("gr_density", 9.0f)
            .set ("gr_position", 0.0f).set ("gr_pitch", 12.0f)
            .set ("tn_hp", 180.0f).set ("duck", 60.0f).set ("duck_release", 150.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("mix", 55.0f).b ("shimmer", 60.0f).b ("space", 85.0f).b ("decay", 10.0f).b ("width", 180.0f).b ("rev_algo", 2.0f).b ("duck", 10.0f)
            .c ("mix", 40.0f).c ("shimmer", 40.0f).c ("decay", 3.0f).c ("gr_level", 70.0f).c ("gr_send", 50.0f)
            .c ("tn_hp", 900.0f).c ("tn_res", 30.0f).c ("duck", 30.0f)
            .d ("mix", 45.0f).d ("shimmer", 75.0f).d ("decay", 5.0f).d ("width", 195.0f).d ("rev_algo", 5.0f).d ("sh_b_fb", 50.0f)
            .d ("tn_exciter", 40.0f).d ("duck", 35.0f)
            .p);

        v.push_back (B ("Four Bar Sweep", "Electronic", "A resonant filter sweeps a slow wash open and shut, twice every four bars")
            .set ("mix", 34.0f).set ("wet_level", -3.0f).set ("shimmer", 35.0f).set ("space", 65.0f).set ("decay", 5.0f).set ("width", 140.0f)
            .set ("rev_algo", 8.0f)
            .set ("ev_on", 1.0f).evolve ("wave").set ("ev_bars", 2.0f).set ("ev_bright", 75.0f).set ("ev_width", 30.0f)
            .set ("tn_lp", 1500.0f).set ("tn_res", 40.0f).set ("tn_drive", 20.0f)
            .set ("duck", 30.0f)
            .p);
    }

    // ===================================================================================
    //  EXPERIMENTAL
    // ===================================================================================
    void experimental (std::vector<FactoryPreset>& v)
    {
        v.push_back (B ("Spectral Ghost", "Experimental", "A bodiless double: smeared, whispering, out of tune, its low band frozen")
            .set ("mix", 50.0f).set ("dry_level", -3.0f).set ("shimmer", 30.0f).set ("decay", 10.0f).set ("width", 170.0f)
            .set ("rev_algo", 8.0f).set ("rev_input", 0.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 80.0f).set ("sp_send", 90.0f).set ("sp_frz_low", 1.0f).set ("sp_sustain", 78.0f).set ("sp_smear", 85.0f)
            .set ("sp_stretch", 8.0f).set ("sp_diffusion", 92.0f).set ("sp_motion", 60.0f).set ("sp_motion_rate", 0.25f)
            .set ("mod_rnd_spshift", 3.0f).set ("rnd_rate", 0.15f).set ("rnd_smooth", 100.0f)
            .set ("tn_hp", 300.0f)
            .p);

        v.push_back (B ("Broken Reality", "Experimental", "Random slices, wrong formants, seven bits; the pitch sags when you push")
            .set ("mix", 45.0f).set ("routing", 1.0f).set ("order", 6.0f).set ("dry_level", -2.0f).set ("wet_level", -3.0f)
            .set ("shimmer", 20.0f).set ("decay", 2.5f).set ("width", 160.0f)
            .set ("rev_algo", 7.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 70.0f).set ("gr_send", 40.0f).set ("gr_mode", 5.0f).set ("gr_size", 70.0f).set ("gr_density", 22.0f)
            .set ("gr_position", 15.0f).set ("gr_random", 90.0f).set ("gr_feedback", 35.0f).set ("gr_spread", 100.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 40.0f).set ("cl_density", 2.0f)
            .layer (1, -12.0f, 100.0f, -60.0f).set ("cl1_formant", 6.0f)
            .layer (2, 7.0f, 70.0f, 60.0f).set ("cl2_formant", -6.0f)
            .set ("mod_env_pitch", -22.0f).set ("env_attack", 5.0f).set ("env_release", 400.0f)
            .set ("lfo3_shape", 5.0f).set ("lfo3_rate", 3.0f).set ("mod_lfo3_grsize", 60.0f).set ("mod_lfo3_pan", 50.0f)
            .set ("tn_hp", 120.0f).set ("tn_drive", 30.0f).set ("tn_sat_type", 2.0f).set ("tn_bits", 7.0f).set ("tn_rate", 12.0f)
            .p);

        v.push_back (B ("Infinite Reverse", "Experimental", "The past played backwards at half speed, feeding itself: deeper every pass")
            .set ("mix", 50.0f).set ("dry_level", -2.0f).set ("wet_level", -3.0f).set ("shimmer", 35.0f).set ("space", 85.0f).set ("decay", 40.0f)
            .set ("width", 165.0f)
            .set ("rev_algo", 2.0f).set ("rev_input", 0.0f).set ("rev_damping", 7000.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 70.0f).set ("rv_send", 90.0f).set ("rv_length", 3000.0f).set ("rv_density", 4.0f).set ("rv_pitch", -12.0f)
            .set ("rv_attack", 90.0f).set ("rv_release", 10.0f).set ("rv_feedback", 85.0f).set ("rv_smear", 70.0f).set ("rv_shimmer", 40.0f)
            .set ("tn_hp", 140.0f).set ("tn_lp", 12000.0f)
            .p);

        v.push_back (B ("Granular Universe", "Experimental", "The reverb exploded into particles: sprayed across seconds, both directions")
            .set ("mix", 55.0f).set ("routing", 2.0f).set ("dry_level", -3.0f).set ("shimmer", 42.0f).set ("space", 75.0f).set ("decay", 9.0f)
            .set ("width", 180.0f)
            .set ("rev_algo", 4.0f).set ("rev_level", 50.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 85.0f).set ("gr_mode", 1.0f).set ("gr_size", 180.0f).set ("gr_density", 60.0f).set ("gr_position", 30.0f)
            .set ("gr_random", 100.0f).set ("gr_speed", 60.0f).set ("gr_direction", 50.0f).set ("gr_feedback", 45.0f).set ("gr_spread", 100.0f)
            .set ("mod_rnd_grpos", 40.0f).set ("rnd_rate", 0.5f).set ("lfo2_rate", 0.13f).set ("mod_lfo2_grsize", 50.0f)
            .set ("st_pan_depth", 25.0f).set ("st_pan_rate", 0.3f)
            .set ("tn_hp", 120.0f)
            .p);

        v.push_back (B ("Frozen Echo", "Experimental", "MORPH one grain echo four ways: live, frozen in place, reversed, shattered")
            .set ("mix", 48.0f).set ("shimmer", 25.0f).set ("decay", 8.0f).set ("width", 150.0f)
            .set ("rev_algo", 8.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 70.0f).set ("gr_size", 260.0f).set ("gr_density", 18.0f).set ("gr_position", 25.0f)
            .set ("gr_random", 15.0f).set ("gr_overlap", 90.0f).set ("gr_feedback", 68.0f)
            .set ("tn_hp", 110.0f)
            .set ("fz_mode", 1.0f).set ("fz_sustain", 85.0f).set ("fz_release", 6.0f).set ("fz_pitch", 12.0f).set ("fz_motion", 70.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: Frozen mode holds what the echo has   C: Reverse mode   D: Random mode, crushed
            .b ("gr_mode", 2.0f).b ("gr_level", 85.0f).b ("gr_size", 420.0f).b ("gr_density", 26.0f).b ("gr_random", 55.0f)
            .b ("gr_speed", 20.0f).b ("gr_feedback", 0.0f)
            .c ("shimmer", 45.0f).c ("gr_mode", 3.0f).c ("gr_size", 600.0f).c ("gr_density", 9.0f).c ("gr_position", 10.0f).c ("gr_feedback", 50.0f)
            .d ("shimmer", 60.0f).d ("gr_mode", 5.0f).d ("gr_level", 75.0f).d ("gr_size", 55.0f).d ("gr_density", 70.0f).d ("gr_random", 100.0f)
            .d ("gr_feedback", 30.0f).d ("tn_bits", 9.0f)
            .p);

        v.push_back (B ("Alien Atmosphere", "Experimental", "Stretched, scattered partials and two wrong-sized doubles that climb in steps")
            .set ("mix", 52.0f).set ("dry_level", -3.0f).set ("wet_level", -2.0f).set ("shimmer", 42.0f).set ("pitch", 7.0f).set ("decay", 9.0f)
            .set ("width", 170.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 9000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 65.0f).set ("sp_send", 60.0f).set ("sp_sustain", 60.0f).set ("sp_shift", 7.0f).set ("sp_stretch", 65.0f)
            .set ("sp_scatter", 55.0f).set ("sp_diffusion", 30.0f).set ("sp_motion", 70.0f).set ("sp_motion_rate", 0.8f)
            .set ("cl_on", 1.0f).set ("cl_level", 50.0f).set ("cl_density", 2.0f)
            .layer (1, 0.0f, 100.0f, -70.0f).set ("cl1_formant", 12.0f)
            .layer (2, 0.0f, 100.0f, 70.0f).set ("cl2_fine", 20.0f).set ("cl2_formant", -12.0f)
            .set ("ev_on", 1.0f).evolve ("steps").set ("ev_bars", 2.0f).set ("ev_pitch", 100.0f).set ("ev_width", 30.0f)
            .set ("st_rot_depth", 50.0f).set ("st_rot_rate", 0.3f)
            .p);

        v.push_back (B ("Bit Cathedral", "Experimental", "The voice is crushed to five bits first, then forgiven by a huge cathedral")
            .set ("mix", 45.0f).set ("wet_level", -3.0f).set ("tone_pos", 1.0f).set ("shimmer", 35.0f).set ("space", 85.0f).set ("decay", 9.0f)
            .set ("width", 160.0f)
            .set ("rev_algo", 1.0f).set ("rev_predelay", 40.0f)
            .set ("tn_hp", 200.0f).set ("tn_lp", 9000.0f).set ("tn_bits", 5.0f).set ("tn_rate", 18.0f)
            .p);

        v.push_back (B ("Double Negative", "Experimental", "Reversed phrases cut into reversed grains an octave down: backwards twice")
            .set ("mix", 45.0f).set ("routing", 1.0f).set ("order", 14.0f).set ("dry_level", -2.0f).set ("shimmer", 20.0f).set ("decay", 5.0f)
            .set ("width", 150.0f)
            .set ("rev_damping", 7000.0f)
            .set ("rv_on", 1.0f).set ("rv_send", 30.0f).set ("rv_length", 900.0f).set ("rv_attack", 80.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 70.0f).set ("gr_mode", 3.0f).set ("gr_size", 480.0f).set ("gr_density", 10.0f).set ("gr_position", 12.0f)
            .set ("gr_random", 40.0f).set ("gr_pitch", -12.0f).set ("gr_feedback", 40.0f)
            .p);

        v.push_back (B ("Whale Song", "Experimental", "Everything pitched glides slowly up and down by several semitones: deep calls")
            .set ("mix", 50.0f).set ("dry_level", -2.0f).set ("wet_level", -2.0f).set ("shimmer", 50.0f).set ("space", 88.0f).set ("decay", 14.0f)
            .set ("width", 160.0f)
            .set ("rev_algo", 2.0f).set ("rev_damping", 5000.0f).set ("sh_tone", 6000.0f).set ("sh_grain", 180.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 55.0f).set ("cl_send", 80.0f).set ("cl_density", 2.0f).set ("cl_random", 60.0f)
            .layer (1, -12.0f, 100.0f, -40.0f).set ("cl1_formant", 6.0f)
            .layer (2, -24.0f, 60.0f, 40.0f).set ("cl2_formant", 10.0f).set ("cl2_cutoff", 4000.0f)
            .set ("lfo1_rate", 0.07f).set ("mod_lfo1_pitch", 40.0f).set ("lfo2_rate", 0.05f).set ("mod_lfo2_pitch", -25.0f)
            .set ("st_depth", 35.0f).set ("tn_lp", 8000.0f).set ("tn_res", 20.0f)
            .p);

        v.push_back (B ("Insect Swarm", "Experimental", "Hundreds of eight-millisecond grains two octaves up, buzzing around your head")
            .set ("mix", 42.0f).set ("wet_level", -2.0f).set ("shimmer", 15.0f).set ("space", 30.0f).set ("decay", 2.5f).set ("width", 180.0f)
            .set ("rev_algo", 5.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 80.0f).set ("gr_send", 45.0f).set ("gr_mode", 1.0f).set ("gr_size", 8.0f).set ("gr_density", 200.0f)
            .set ("gr_position", 2.0f).set ("gr_random", 100.0f).set ("gr_pitch", 24.0f).set ("gr_direction", 50.0f).set ("gr_spread", 100.0f)
            .set ("mod_rnd_cutoff", 30.0f).set ("mod_rnd_pan", 45.0f).set ("rnd_rate", 4.0f).set ("rnd_smooth", 40.0f)
            .set ("st_rot_depth", 60.0f).set ("st_rot_rate", 1.8f)
            .set ("tn_hp", 900.0f).set ("tn_lp", 14000.0f).set ("tn_res", 40.0f)
            .p);

        v.push_back (B ("Endless Staircase", "Experimental", "Every pass through the halo climbs one semitone: a staircase with no top")
            .set ("mix", 42.0f).set ("wet_level", -2.0f).set ("shimmer", 85.0f).set ("pitch", 1.0f).set ("space", 45.0f).set ("decay", 8.0f)
            .set ("diffusion", 90.0f).set ("width", 150.0f)
            .set ("rev_algo", 5.0f).set ("rev_damping", 9000.0f)
            .set ("sh_a_fb", 90.0f).set ("sh_tone", 9000.0f).set ("sh_low_cut", 200.0f).set ("sh_grain", 70.0f)
            .set ("lfo1_rate", 0.12f).set ("mod_lfo1_shimmer", 15.0f)
            .set ("tn_hp", 150.0f)
            .p);

        v.push_back (B ("Radio From Mars", "Experimental", "A faint transmission: band-passed, nine bits, drifting off station in noise")
            .set ("mix", 40.0f).set ("dry_level", -2.0f).set ("wet_level", -3.0f).set ("shimmer", 15.0f).set ("space", 40.0f).set ("decay", 2.2f)
            .set ("width", 35.0f)
            .set ("rev_algo", 7.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 50.0f).set ("sp_sustain", 20.0f).set ("sp_scatter", 30.0f).set ("sp_diffusion", 20.0f)
            .set ("lfo3_rate", 0.9f).set ("mod_lfo3_cutoff", 25.0f)
            .set ("st_low_width", 0.0f)
            .set ("tn_hp", 650.0f).set ("tn_lp", 2900.0f).set ("tn_res", 42.0f).set ("tn_drive", 40.0f).set ("tn_sat_type", 2.0f)
            .set ("tn_bits", 9.0f).set ("tn_rate", 4.0f).set ("tn_noise", 55.0f)
            .set ("dry_hp", 450.0f).set ("dry_lp", 3200.0f).set ("dry_drive", 45.0f)
            .p);

        v.push_back (B ("Hall Of Mirrors", "Experimental", "Eight reflections of you, each later, further out and with a different face")
            .set ("mix", 46.0f).set ("shimmer", 0.0f).set ("space", 70.0f).set ("width", 180.0f)
            .set ("rev_early", 100.0f).set ("rev_late", 0.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 85.0f).set ("cl_send", 40.0f).set ("cl_density", 8.0f).set ("cl_spread", 100.0f)
            .set ("cl_random", 10.0f).set ("cl_mod", 10.0f)
            .layer (1, 0.0f, 100.0f, -100.0f).set ("cl1_delay", 90.0f).set ("cl1_formant", 2.0f)
            .layer (2, 0.0f, 90.0f, 100.0f).set ("cl2_delay", 170.0f).set ("cl2_formant", -2.0f)
            .layer (3, 0.0f, 80.0f, -60.0f).set ("cl3_delay", 250.0f).set ("cl3_formant", 4.0f)
            .layer (4, 0.0f, 70.0f, 60.0f).set ("cl4_delay", 330.0f).set ("cl4_formant", -4.0f)
            .layer (5, 0.0f, 60.0f, -30.0f).set ("cl5_delay", 400.0f).set ("cl5_formant", 6.0f)
            .layer (6, 0.0f, 50.0f, 30.0f).set ("cl6_delay", 450.0f).set ("cl6_formant", -6.0f)
            .layer (7, 0.0f, 40.0f, -80.0f).set ("cl7_delay", 480.0f).set ("cl7_formant", 8.0f)
            .layer (8, 0.0f, 35.0f, 80.0f).set ("cl8_delay", 500.0f).set ("cl8_formant", -8.0f)
            .set ("st_asym", 100.0f).set ("st_diffusion", 80.0f).set ("tn_hp", 150.0f)
            .p);

        v.push_back (B ("Giant And Child", "Experimental", "MORPH the size of the singer: natural double, child, giant, or both at once")
            .set ("mix", 45.0f).set ("dry_level", -6.0f).set ("shimmer", 10.0f).set ("space", 40.0f).set ("decay", 2.5f).set ("width", 140.0f)
            .set ("rev_algo", 5.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 90.0f).set ("cl_send", 40.0f).set ("cl_density", 3.0f)
            .layer (1, 0.0f, 100.0f, -50.0f).set ("cl1_fine", 6.0f)
            .layer (2, 0.0f, 100.0f, 50.0f).set ("cl2_fine", -6.0f)
            .layer (3, 0.0f, 70.0f, 0.0f).set ("cl3_fine", 0.0f).set ("cl3_delay", 25.0f)
            .set ("tn_hp", 100.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("cl1_formant", 8.0f).b ("cl2_formant", 10.0f).b ("cl3_formant", 12.0f).b ("tn_exciter", 20.0f)
            .c ("decay", 5.0f).c ("cl1_formant", -8.0f).c ("cl2_formant", -10.0f).c ("cl3_formant", -12.0f).c ("tn_lp", 6000.0f)
            .d ("width", 190.0f).d ("cl_random", 80.0f).d ("cl1_formant", 12.0f).d ("cl2_formant", -12.0f)
            .p);

        v.push_back (B ("Hollow Earth", "Experimental", "The two middle bands freeze on your first sound; only rumble and air stay live")
            .set ("mix", 50.0f).set ("dry_level", -2.0f).set ("shimmer", 20.0f).set ("pitch", -12.0f).set ("decay", 12.0f).set ("width", 160.0f)
            .set ("rev_algo", 6.0f).set ("rev_input", 30.0f).set ("rev_damping", 6000.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 85.0f).set ("sp_send", 70.0f).set ("sp_frz_lomid", 1.0f).set ("sp_frz_himid", 1.0f)
            .set ("sp_sustain", 70.0f).set ("sp_smear", 40.0f).set ("sp_harm", 30.0f).set ("sp_diffusion", 60.0f).set ("sp_motion", 50.0f)
            .set ("tn_hp", 30.0f).set ("eq1_gain", 3.0f)
            .p);

        v.push_back (B ("Feedback Garden", "Experimental", "Three transposing feedback loops, pushed to the edge and held back by the wet")
            .set ("mix", 45.0f).set ("wet_level", -4.0f).set ("shimmer", 70.0f).set ("decay", 7.0f).set ("width", 160.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 6500.0f).set ("sh_b_pitch", 5.0f).set ("sh_c_pitch", -7.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 50.0f).set ("gr_send", 60.0f).set ("gr_mode", 3.0f).set ("gr_size", 140.0f).set ("gr_density", 25.0f)
            .set ("gr_position", 18.0f).set ("gr_pitch", 7.0f).set ("gr_feedback", 80.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 40.0f).set ("rv_length", 700.0f).set ("rv_pitch", -5.0f).set ("rv_feedback", 75.0f)
            .set ("lfo1_rate", 0.09f).set ("mod_lfo1_fb", 55.0f).set ("lfo2_rate", 0.14f).set ("mod_lfo2_shimmer", 25.0f)
            .set ("mod_env_fb", -40.0f).set ("env_source", 2.0f).set ("env_attack", 30.0f).set ("env_release", 600.0f)
            .set ("tn_lp", 9000.0f).set ("tn_drive", 15.0f).set ("tn_sat_type", 1.0f)
            .p);

        v.push_back (B ("Gravity Well", "Experimental", "Every eight seconds the halo loses its footing and slides down an octave")
            .set ("mix", 46.0f).set ("dry_level", -1.0f).set ("shimmer", 45.0f).set ("decay", 8.0f).set ("width", 150.0f)
            .set ("rev_algo", 6.0f).set ("rev_damping", 7000.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 40.0f).set ("cl_density", 2.0f)
            .set ("ev_on", 1.0f).evolve ("late").set ("ev_sync", 0.0f).set ("ev_time", 8.0f).set ("ev_pitch", -100.0f).set ("ev_bright", -55.0f)
            .set ("ev_width", -40.0f).set ("ev_mix", 15.0f)
            .set ("tn_tape", 35.0f)
            .p);

        v.push_back (B ("Data Stream", "Experimental", "Thirty-second-note blips, six bits, a sample-and-hold filter: a modem singing")
            .set ("mix", 38.0f).set ("wet_level", -4.0f).set ("shimmer", 0.0f).set ("space", 25.0f).set ("decay", 1.2f).set ("width", 170.0f)
            .set ("rev_algo", 7.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 80.0f).set ("gr_send", 25.0f).set ("gr_mode", 4.0f).set ("gr_size", 22.0f).set ("gr_density", 20.0f)
            .set ("gr_position", 4.0f).set ("gr_random", 100.0f).set ("gr_pitch", 12.0f).set ("gr_spread", 100.0f)
            .set ("lfo3_shape", 5.0f).set ("lfo3_sync", 1.0f).set ("lfo3_div", 7.0f).set ("mod_lfo3_cutoff", 60.0f).set ("mod_lfo3_pan", 55.0f)
            .set ("tn_hp", 300.0f).set ("tn_lp", 3000.0f).set ("tn_res", 55.0f).set ("tn_bits", 6.0f).set ("tn_rate", 8.0f)
            .p);

        v.push_back (B ("Machine Choir", "Experimental", "Four rigid doubles with swapped formants, fused into one buzzing spectrum")
            .set ("mix", 46.0f).set ("routing", 1.0f).set ("order", 4.0f).set ("dry_level", -3.0f).set ("wet_level", -4.0f)
            .set ("shimmer", 15.0f).set ("decay", 6.0f).set ("width", 150.0f)
            .set ("rev_algo", 1.0f).set ("rev_damping", 6000.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 70.0f).set ("cl_send", 30.0f).set ("cl_random", 0.0f).set ("cl_mod", 0.0f)
            .layer (1, 0.0f, 100.0f, -60.0f).set ("cl1_formant", -6.0f)
            .layer (2, 0.0f, 100.0f, 60.0f).set ("cl2_formant", 6.0f)
            .layer (3, -12.0f, 70.0f, -20.0f).set ("cl3_formant", 3.0f)
            .layer (4, 12.0f, 55.0f, 20.0f).set ("cl4_formant", -5.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 70.0f).set ("sp_send", 60.0f).set ("sp_sustain", 50.0f).set ("sp_smear", 0.0f).set ("sp_stretch", -10.0f)
            .set ("sp_harm", 60.0f).set ("sp_diffusion", 0.0f).set ("sp_motion", 0.0f)
            .set ("tn_lp", 8000.0f).set ("tn_drive", 55.0f).set ("tn_sat_type", 2.0f).set ("tn_bits", 11.0f)
            .p);

        v.push_back (B ("Point Of No Return", "Experimental", "MORPH from a calm space into particles, a melting spectrum, total collapse")
            .set ("mix", 40.0f).set ("shimmer", 42.0f).set ("space", 70.0f).set ("decay", 8.0f).set ("width", 150.0f)
            .set ("rev_algo", 2.0f)
            .set ("gr_on", 1.0f).set ("gr_level", 0.0f).set ("gr_send", 0.0f).set ("gr_mode", 1.0f).set ("gr_pitch", 12.0f).set ("gr_spread", 100.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 0.0f).set ("sp_send", 0.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 0.0f).set ("rv_send", 0.0f).set ("rv_length", 1800.0f).set ("rv_density", 4.0f)
            .set ("tn_hp", 110.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("mix", 60.0f).b ("gr_level", 85.0f).b ("gr_send", 70.0f).b ("gr_size", 30.0f).b ("gr_density", 120.0f).b ("gr_random", 100.0f)
            .c ("mix", 65.0f).c ("rev_input", 10.0f).c ("sp_level", 85.0f).c ("sp_send", 80.0f).c ("sp_sustain", 95.0f).c ("sp_smear", 90.0f)
            .c ("sp_stretch", -60.0f).c ("sp_scatter", 70.0f).c ("tn_lp", 5000.0f)
            .d ("mix", 75.0f).d ("wet_level", -4.0f).d ("shimmer", 85.0f).d ("decay", 40.0f).d ("bloom", 50.0f).d ("width", 30.0f)
            .d ("rv_level", 85.0f).d ("rv_send", 90.0f).d ("rv_feedback", 85.0f).d ("rv_shimmer", 60.0f).d ("tn_drive", 40.0f)
            .p);

        v.push_back (B ("Random Arp Halo", "Experimental", "A stepped LFO retunes the halo at random a few times a second")
            .set ("mix", 44.0f).set ("shimmer", 65.0f).set ("space", 58.0f).set ("decay", 6.0f).set ("width", 150.0f)
            .set ("rev_algo", 3.0f).set ("rev_damping", 10000.0f).set ("sh_tone", 11000.0f).set ("sh_grain", 50.0f)
            .set ("lfo3_shape", 5.0f).set ("lfo3_rate", 2.5f).set ("lfo3_smooth", 10.0f).set ("mod_lfo3_pitch", 60.0f).set ("mod_lfo3_pan", 30.0f)
            .set ("tn_hp", 180.0f)
            .p);
    }

    // ===================================================================================
    //  SUBTLE MIXING
    // ===================================================================================
    void subtle (std::vector<FactoryPreset>& v)
    {
        v.push_back (B ("Vocal Space", "Subtle Mixing", "A short, clean hall just behind the singer: space without a tail to manage")
            .set ("mix", 16.0f).set ("shimmer", 0.0f).set ("space", 32.0f).set ("decay", 1.4f).set ("width", 110.0f).set ("modulation", 15.0f)
            .set ("rev_predelay", 22.0f).set ("rev_damping", 7500.0f).set ("rev_high_decay", 0.5f).set ("rev_early", 48.0f)
            .set ("tn_hp", 160.0f).set ("duck", 22.0f)
            .p);

        v.push_back (B ("Soft Shimmer", "Subtle Mixing", "A hint of octave halo on a small chamber, low enough to hide in a dense mix")
            .set ("mix", 18.0f).set ("shimmer", 22.0f).set ("space", 42.0f).set ("decay", 2.4f).set ("width", 125.0f).set ("modulation", 25.0f)
            .set ("rev_algo", 5.0f).set ("rev_predelay", 30.0f).set ("rev_damping", 8500.0f).set ("rev_early", 0.0f)
            .set ("sh_a_fb", 60.0f).set ("sh_tone", 6500.0f).set ("sh_low_cut", 300.0f).set ("sh_grain", 120.0f)
            .set ("st_low_width", 40.0f).set ("tn_hp", 200.0f).set ("duck", 30.0f)
            .p);

        v.push_back (B ("Natural Width", "Subtle Mixing", "No reverb at all: two finely detuned copies left and right widen the voice")
            .set ("mix", 20.0f).set ("rev_on", 0.0f).set ("width", 130.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 70.0f).set ("cl_density", 2.0f).set ("cl_spread", 100.0f).set ("cl_random", 10.0f).set ("cl_mod", 15.0f)
            // (no layer delays here: the cloud's own analysis window already puts the copies some 40 ms behind the voice)
            .layer (1, 0.0f, 100.0f, -100.0f).set ("cl1_fine", 7.0f)
            .layer (2, 0.0f, 100.0f, 100.0f).set ("cl2_fine", -7.0f).set ("cl2_delay", 6.0f)
            .set ("st_low_width", 0.0f).set ("st_xover", 250.0f).set ("tn_hp", 120.0f)
            .p);

        v.push_back (B ("Airy Vocal", "Subtle Mixing", "Only the top of a bright chamber, plus a little air on the voice itself")
            .set ("mix", 18.0f).set ("shimmer", 18.0f).set ("space", 35.0f).set ("decay", 1.6f).set ("width", 135.0f)
            .set ("rev_algo", 5.0f).set ("rev_damping", 15000.0f).set ("rev_high_decay", 0.9f)
            .set ("sh_tone", 12000.0f).set ("sh_low_cut", 500.0f)
            .set ("tn_hp", 420.0f).set ("tn_exciter", 32.0f).set ("eq4_gain", 2.0f).set ("dry_air", 2.5f)
            .set ("duck", 25.0f)
            .p);

        v.push_back (B ("Gentle Plate", "Subtle Mixing", "The plate every vocal has met: dense, smooth, under two seconds")
            .set ("mix", 17.0f).set ("shimmer", 0.0f).set ("space", 40.0f).set ("decay", 1.8f).set ("diffusion", 85.0f).set ("width", 115.0f)
            .set ("rev_algo", 7.0f).set ("rev_predelay", 12.0f).set ("rev_density", 85.0f).set ("rev_damping", 7000.0f)
            .set ("rev_low_xover", 320.0f).set ("rev_low_decay", 0.8f).set ("rev_high_decay", 0.75f).set ("rev_early", 0.0f)
            .set ("tn_hp", 180.0f).set ("duck", 15.0f)
            .p);

        v.push_back (B ("Vocal Depth", "Subtle Mixing", "Pushes a dark hall back behind the singer: depth instead of wetness")
            .set ("mix", 20.0f).set ("shimmer", 5.0f).set ("space", 50.0f).set ("decay", 2.2f).set ("width", 100.0f)
            .set ("rev_predelay", 0.0f).set ("rev_damping", 4500.0f).set ("rev_high_decay", 0.4f).set ("rev_early", 15.0f)
            .set ("st_depth", 45.0f).set ("tn_hp", 140.0f).set ("tn_lp", 9000.0f)
            .set ("duck", 18.0f)
            .p);

        v.push_back (B ("Studio Chamber", "Subtle Mixing", "A tight live chamber: early reflections up front, barely a second of tail")
            .set ("mix", 15.0f).set ("shimmer", 0.0f).set ("space", 28.0f).set ("decay", 1.1f).set ("width", 105.0f).set ("modulation", 10.0f)
            .set ("rev_algo", 5.0f).set ("rev_predelay", 8.0f).set ("rev_density", 88.0f).set ("rev_damping", 9000.0f).set ("rev_low_decay", 0.7f)
            .set ("rev_early", 62.0f).set ("rev_late", 60.0f)
            .set ("st_asym", 15.0f).set ("tn_hp", 150.0f).set ("tn_lp", 13000.0f)
            .p);

        v.push_back (B ("Ducked Hall", "Subtle Mixing", "A real hall that steps aside while you sing and opens between the lines")
            .set ("mix", 22.0f).set ("shimmer", 0.0f).set ("space", 68.0f).set ("decay", 2.9f).set ("width", 138.0f).set ("modulation", 45.0f)
            .set ("rev_predelay", 60.0f).set ("rev_damping", 10000.0f).set ("rev_low_decay", 0.85f).set ("rev_early", 0.0f)
            .set ("st_low_width", 30.0f).set ("tn_hp", 170.0f).set ("tn_lp", 11000.0f)
            .set ("duck", 58.0f).set ("duck_release", 420.0f)
            .p);

        v.push_back (B ("Velvet Double", "Subtle Mixing", "A second take that never quite matches: loose doubles on warm tape")
            .set ("mix", 20.0f).set ("shimmer", 0.0f).set ("space", 25.0f).set ("decay", 0.9f).set ("width", 110.0f)
            .set ("rev_algo", 7.0f).set ("rev_level", 60.0f)
            .set ("cl_on", 1.0f).set ("cl_send", 20.0f).set ("cl_density", 2.0f).set ("cl_random", 45.0f).set ("cl_mod", 30.0f).set ("cl_mod_rate", 0.25f)
            .layer (1, 0.0f, 100.0f, -25.0f).set ("cl1_fine", 9.0f).set ("cl1_delay", 4.0f)
            .layer (2, 0.0f, 80.0f, 25.0f).set ("cl2_fine", -11.0f).set ("cl2_delay", 22.0f).set ("cl2_formant", -0.5f)
            .set ("tn_hp", 110.0f).set ("tn_lp", 12000.0f).set ("tn_tape", 30.0f)
            .p);

        v.push_back (B ("Octave Air", "Subtle Mixing", "A quiet octave-up shadow, mostly inside the reverb: lift without harshness")
            .set ("mix", 15.0f).set ("shimmer", 0.0f).set ("space", 38.0f).set ("decay", 1.6f)
            .set ("rev_algo", 5.0f).set ("rev_input", 60.0f)
            .set ("cl_on", 1.0f).set ("cl_level", 32.0f).set ("cl_send", 100.0f).set ("cl_density", 1.0f).set ("cl_random", 10.0f)
            .layer (1, 12.0f, 100.0f, 0.0f).set ("cl1_cutoff", 9000.0f)
            .set ("tn_hp", 300.0f).set ("duck", 20.0f)
            .p);

        v.push_back (B ("Tape Room", "Subtle Mixing", "A small plate printed to tape: rounded top, a little glue and warmth")
            .set ("mix", 18.0f).set ("shimmer", 0.0f).set ("space", 36.0f).set ("decay", 1.4f).set ("width", 100.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 5000.0f)
            .set ("tn_hp", 120.0f).set ("tn_lp", 8500.0f).set ("tn_drive", 14.0f).set ("tn_sat_type", 1.0f).set ("tn_tape", 48.0f)
            .set ("eq1_gain", 1.5f).set ("dry_drive", 8.0f)
            .p);

        v.push_back (B ("Bright Ambience", "Subtle Mixing", "Early reflections only: the voice gets a room around it and no tail at all")
            .set ("mix", 22.0f).set ("shimmer", 0.0f).set ("space", 42.0f).set ("decay", 1.0f).set ("width", 140.0f)
            .set ("rev_predelay", 5.0f).set ("rev_damping", 12000.0f).set ("rev_early", 100.0f).set ("rev_late", 0.0f)
            .set ("st_asym", 20.0f).set ("tn_hp", 200.0f).set ("eq4_gain", 1.5f)
            .p);

        v.push_back (B ("Side Bloom", "Subtle Mixing", "The reverb lives at the sides and leaves the middle to the singer")
            .set ("mix", 20.0f).set ("wet_level", 3.0f).set ("shimmer", 10.0f).set ("space", 48.0f).set ("decay", 2.0f).set ("width", 140.0f)
            .set ("rev_predelay", 25.0f).set ("rev_damping", 9000.0f)
            .set ("st_mid", -9.0f).set ("st_side", 3.0f).set ("st_low_width", 40.0f).set ("st_diffusion", 45.0f)
            .set ("tn_hp", 220.0f).set ("duck", 12.0f)
            .p);

        v.push_back (B ("Ballad Hall", "Subtle Mixing", "Three seconds of warm hall for slow songs: late, ducked, gently moving")
            .set ("mix", 24.0f).set ("shimmer", 12.0f).set ("space", 62.0f).set ("decay", 3.0f).set ("diffusion", 85.0f).set ("width", 125.0f)
            .set ("modulation", 35.0f)
            .set ("rev_predelay", 48.0f).set ("rev_damping", 7000.0f).set ("rev_low_decay", 1.15f).set ("sh_tone", 6000.0f)
            .set ("st_mod_l", 18.0f).set ("st_mod_r", 24.0f)
            .set ("tn_hp", 150.0f).set ("eq4_gain", 1.5f).set ("dry_air", 1.0f)
            .set ("duck", 35.0f).set ("duck_release", 500.0f)
            .p);

        v.push_back (B ("Reverse Breath", "Subtle Mixing", "A short reversed swell breathes in before each word; a small plate follows")
            .set ("mix", 16.0f).set ("shimmer", 0.0f).set ("space", 38.0f).set ("decay", 1.6f)
            .set ("rev_algo", 7.0f)
            .set ("rv_on", 1.0f).set ("rv_level", 38.0f).set ("rv_send", 40.0f).set ("rv_length", 320.0f).set ("rv_density", 1.0f)
            .set ("rv_attack", 92.0f).set ("rv_release", 3.0f).set ("rv_smear", 25.0f)
            .set ("tn_hp", 220.0f).set ("duck", 15.0f)
            .p);

        v.push_back (B ("Whisper Air", "Subtle Mixing", "No reverb: a breathy, phase-dissolved copy of the top end adds air and width")
            .set ("mix", 14.0f).set ("rev_on", 0.0f).set ("width", 135.0f)
            .set ("sp_on", 1.0f).set ("sp_level", 55.0f).set ("sp_sustain", 12.0f).set ("sp_smear", 0.0f).set ("sp_diffusion", 100.0f)
            .set ("sp_motion", 10.0f).set ("sp_bright", 45.0f)
            .set ("tn_hp", 1200.0f).set ("tn_lp", 16000.0f)
            .p);

        v.push_back (B ("Chorus Tail", "Subtle Mixing", "A plate whose tail moves like a slow chorus; the voice itself stays still")
            .set ("mix", 20.0f).set ("shimmer", 6.0f).set ("space", 45.0f).set ("decay", 2.0f).set ("width", 135.0f).set ("modulation", 78.0f)
            .set ("rev_algo", 7.0f).set ("rev_damping", 9000.0f).set ("rev_mod_rate", 1.3f)
            .set ("st_mod_l", 30.0f).set ("st_mod_r", 38.0f).set ("st_mod_rate", 0.7f)
            .set ("tn_hp", 190.0f)
            .p);

        v.push_back (B ("Room Finder", "Subtle Mixing", "MORPH to audition four rooms on a vocal: plate, hall, chamber, dark room")
            .set ("mix", 17.0f).set ("shimmer", 0.0f).set ("space", 40.0f).set ("decay", 1.6f).set ("width", 115.0f)
            .set ("rev_algo", 7.0f).set ("rev_predelay", 15.0f)
            .set ("tn_hp", 170.0f).set ("duck", 20.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("mix", 20.0f).b ("space", 60.0f).b ("decay", 2.6f).b ("width", 130.0f).b ("rev_algo", 0.0f).b ("rev_predelay", 40.0f)
            .c ("mix", 15.0f).c ("space", 28.0f).c ("decay", 1.0f).c ("rev_algo", 5.0f).c ("rev_predelay", 5.0f).c ("rev_early", 70.0f)
            .d ("space", 45.0f).d ("decay", 1.8f).d ("width", 95.0f).d ("rev_algo", 6.0f).d ("rev_damping", 3000.0f).d ("tn_lp", 7000.0f)
            .p);

        v.push_back (B ("Placement Pad", "Subtle Mixing", "MORPH places the reverb: left-right is narrow to wide, up-down is near to far")
            .set ("mix", 16.0f).set ("shimmer", 10.0f).set ("space", 45.0f).set ("decay", 1.8f).set ("diffusion", 85.0f).set ("width", 70.0f)
            .set ("modulation", 20.0f)
            .set ("rev_predelay", 10.0f).set ("rev_density", 85.0f).set ("rev_damping", 8500.0f).set ("rev_early", 20.0f)
            .set ("st_low_width", 50.0f).set ("tn_hp", 160.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            // B: near and wide   C: far and narrow   D: far and wide
            .b ("width", 140.0f).b ("st_side", 2.0f).b ("st_diffusion", 40.0f)
            .c ("mix", 24.0f).c ("space", 65.0f).c ("decay", 2.8f).c ("rev_predelay", 0.0f).c ("rev_damping", 4000.0f).c ("st_depth", 60.0f)
            .d ("width", 140.0f).d ("st_side", 2.0f).d ("st_diffusion", 40.0f)
            .d ("mix", 24.0f).d ("space", 65.0f).d ("decay", 2.8f).d ("rev_predelay", 0.0f).d ("rev_damping", 4000.0f).d ("st_depth", 60.0f)
            .p);

        v.push_back (B ("Song Sections", "Subtle Mixing", "MORPH with the arrangement: verse (close), chorus (wide), bridge (dark), outro")
            .set ("mix", 13.0f).set ("shimmer", 0.0f).set ("space", 26.0f).set ("decay", 1.0f).set ("width", 100.0f).set ("modulation", 12.0f)
            .set ("rev_algo", 5.0f).set ("rev_predelay", 8.0f).set ("rev_early", 70.0f).set ("rev_late", 40.0f)
            .set ("tn_hp", 200.0f).set ("tn_lp", 12000.0f).set ("duck", 30.0f)
            .set ("morph_on", 1.0f).set ("morph_x", 0.0f).set ("morph_y", 100.0f)
            .b ("mix", 22.0f).b ("shimmer", 20.0f).b ("space", 58.0f).b ("decay", 2.6f).b ("width", 140.0f)
            .b ("rev_algo", 0.0f).b ("rev_predelay", 35.0f).b ("rev_early", 30.0f).b ("rev_late", 100.0f).b ("tn_lp", 17000.0f)
            .c ("mix", 24.0f).c ("space", 55.0f).c ("decay", 3.0f).c ("rev_algo", 6.0f).c ("rev_early", 10.0f).c ("rev_late", 100.0f)
            .c ("st_depth", 30.0f).c ("tn_lp", 6000.0f)
            .d ("mix", 30.0f).d ("shimmer", 30.0f).d ("space", 70.0f).d ("decay", 6.0f).d ("bloom", 20.0f).d ("width", 150.0f)
            .d ("rev_algo", 0.0f).d ("rev_early", 20.0f).d ("rev_late", 100.0f).d ("tn_lp", 17000.0f).d ("duck", 10.0f)
            .p);

        v.push_back (B ("Slow Lift", "Subtle Mixing", "Sixteen bars of patience: mix, width and halo creep up towards the chorus")
            .set ("mix", 14.0f).set ("shimmer", 5.0f).set ("space", 44.0f).set ("decay", 1.8f).set ("width", 110.0f)
            .set ("rev_algo", 7.0f).set ("rev_predelay", 28.0f)
            .set ("ev_on", 1.0f).evolve ("rise").set ("ev_bars", 4.0f).set ("ev_mix", 12.0f).set ("ev_width", 20.0f)
            .set ("ev_shimmer", 15.0f).set ("ev_reverb", 20.0f)
            .set ("tn_hp", 170.0f).set ("duck", 20.0f)
            .p);

        v.push_back (B ("Silk Plate", "Subtle Mixing", "A plate that turns its own top down on loud, sibilant moments")
            .set ("mix", 19.0f).set ("shimmer", 0.0f).set ("space", 44.0f).set ("decay", 2.0f).set ("width", 130.0f).set ("modulation", 40.0f)
            .set ("rev_algo", 7.0f).set ("rev_predelay", 35.0f).set ("rev_damping", 6500.0f)
            .set ("mod_env_cutoff", -40.0f).set ("env_attack", 3.0f).set ("env_release", 120.0f).set ("env_sens", 60.0f)
            .set ("tn_hp", 200.0f).set ("tn_lp", 14000.0f).set ("eq3_freq", 6500.0f).set ("eq3_gain", -3.0f).set ("eq3_q", 1.5f)
            .p);
    }
}

// =======================================================================================
const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> all = []
    {
        std::vector<FactoryPreset> v;
        v.reserve (136);

        ethereal (v);
        cinematic (v);
        ambient (v);
        electronic (v);
        experimental (v);
        subtle (v);

        return v;
    }();

    return all;
}

} // namespace vox
