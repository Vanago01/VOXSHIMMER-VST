#include "Widgets.h"

namespace vox::ui
{

/** The tooltips: the name of a control, then what turning it does to the sound.

    Every sentence says what the engine really does with the parameter (VoxEngine::control
    and the Settings of the engines), so when that changes, the sentence changes with it.
    The single parameters have a line each; the indexed families - the cloud's layers, the
    EQ bands, the LFOs and the modulation matrix - are worked out from where the index
    falls. Plain ASCII only: that is what juce::String expects of a char literal. */
juce::String helpFor (int paramIndex)
{
    if (paramIndex < 0 || paramIndex >= vox::kNumParams)
        return {};

    juce::String text;

    switch (paramIndex)
    {
        // ---- mix and routing
        case vox::inGain:           text = "Level of the voice coming in, before it splits into the dry path and the effect. Presets leave it alone."; break;
        case vox::outGain:          text = "Level of everything going out, dry voice and effect together. Presets leave it alone."; break;
        case vox::mix:              text = "Balance between the dry voice and the effect: 0 % is the voice alone, 100 % the effect alone."; break;
        case vox::dryLevel:         text = "Trims the dry voice on top of Mix; all the way down it is silent."; break;
        case vox::wetLevel:         text = "Trims the effect on top of Mix; all the way down it is silent."; break;
        case vox::wetOnly:          text = "Removes the dry voice and passes the effect alone, whatever Mix says: for use on a send track."; break;
        case vox::routing:          text = "The generators hear the voice (Parallel), the ones before them too (Cascade) or the reverb tail (Post-Reverb)."; break;
        case vox::order:            text = "The order of the four generators. It matters in Cascade routing, where each hears the ones before it."; break;
        case vox::tonePos:          text = "Post shapes the finished effect; Pre shapes the voice before it enters the generators and the reverb."; break;
        case vox::oversampling:     text = "Runs saturation, tape and the enhancer at 2 or 4 times the sample rate: cleaner highs, more processor load."; break;
        case vox::duck:             text = "Lowers the effect while the voice sounds, so the words stay clear and the tail rises in the gaps."; break;
        case vox::duckSource:       text = "What Ducking listens to: the voice itself, or the side-chain input if one is connected."; break;
        case vox::duckRelease:      text = "How quickly the effect comes back up after the voice stops."; break;
        case vox::bypass:           text = "Passes the untouched input through, with a short crossfade. Tails are cleared, so nothing old comes back."; break;

        // ---- the ten main controls (FREEZE is a key) and the pad macro
        case vox::shimmer:          text = "How much of the tail is fed back at a new pitch, over and over: the halo that builds around the voice."; break;
        case vox::space:            text = "Size of the room: small and close at the bottom, vast and slow to unfold at the top."; break;
        case vox::decay:            text = "How long the tail rings on; all the way up it never ends."; break;
        case vox::pitch:            text = "Interval of shimmer layer A in semitones: +12 is the usual octave up, +7 a fifth, -12 an octave down."; break;
        case vox::diffusion:        text = "Smears the sound on its way into the tail: low keeps consonants distinct, high makes it swell in softly."; break;
        case vox::bloom:            text = "Slowly swells the tail: longer, denser, more shimmer. It builds over seconds; at the top it never ends."; break;
        case vox::width:            text = "Stereo width of the effect above the crossover: 100 % is unchanged, 200 % the widest. Stereo Space must be on."; break;
        case vox::modulation:       text = "How much the tail drifts in pitch: a little keeps it smooth and alive, a lot gives a chorus-like wobble."; break;
        case vox::freeze:           text = "Holds the wet sound of this moment for as long as it is on; everything else keeps running, so sing over it."; break;
        case vox::dream:            text = "One dial that fades in cloud, grains, reverse and spectral haze, even if they are off, plus stereo movement."; break;
        case vox::pad:              text = "Turns the voice into a sustained pad: as it goes up the dry voice fades and long, smooth layers take over."; break;

        // ---- 01 shimmer reverb
        case vox::revOn:            text = "Switches the shimmer reverb on or off. Off, the generators are heard through their own levels only."; break;
        case vox::revAlgo:          text = "The character of the room, from a tight plate to slow, blooming clouds. Changing it clears the tail."; break;
        case vox::revPredelay:      text = "A gap between the voice and the start of its reverb; longer keeps the words in front of the tail."; break;
        case vox::revDensity:       text = "How thick the echoes inside the tail are: low is open and grainy, high is smooth and dense."; break;
        case vox::revDamping:       text = "Everything above this frequency rings for as long as High Decay says; lower usually means a darker tail."; break;
        case vox::revLowXover:      text = "Everything below this frequency rings for as long as Low Decay says."; break;
        case vox::revLowDecay:      text = "How long the lows of the tail ring: under 1x they fade first, over 1x they outlast the rest and add weight."; break;
        case vox::revHighDecay:     text = "How long the highs of the tail ring: under 1x they fade first and it darkens, over 1x they outlast the rest."; break;
        case vox::revEarly:         text = "Level of the first distinct echoes, which place the voice in a room. Some algorithms have none."; break;
        case vox::revLate:          text = "Level of the tail itself, the long wash that follows the first echoes."; break;
        case vox::revModRate:       text = "How fast the tail drifts in pitch; how far is set with Modulation."; break;
        case vox::revInput:         text = "How much of the voice goes straight into the reverb. At 0 % it only hears what the generators send."; break;
        case vox::revLevel:         text = "How loud the reverb is in the effect. The generators keep their own levels."; break;
        case vox::shAFb:            text = "Strength of shimmer layer A, the one tuned with Pitch. Shimmer sets the amount for all three layers."; break;
        case vox::shBPitch:         text = "Interval of shimmer layer B in semitones; +7 adds a fifth to the halo."; break;
        case vox::shBFb:            text = "Strength of shimmer layer B. At 0 % the layer is silent."; break;
        case vox::shCPitch:         text = "Interval of shimmer layer C in semitones; -12 adds an octave below."; break;
        case vox::shCFb:            text = "Strength of shimmer layer C. At 0 % the layer is silent."; break;
        case vox::shTone:           text = "Low-pass in the shimmer loop: lower keeps the halo soft, higher lets it turn bright and glassy."; break;
        case vox::shLowCut:         text = "Keeps everything below this frequency out of the shimmer loop, so the halo does not turn muddy."; break;
        case vox::shGrain:          text = "Grain length of the shimmer's pitch shifters: longer is smoother, shorter is tighter with more flutter."; break;

        // ---- 02 spectral shimmer
        case vox::spOn:             text = "Switches the spectral engine on: it holds the harmonics of the voice, moves them and dissolves them."; break;
        case vox::spLevel:          text = "Level of the spectral sound itself, straight to the output rather than into the reverb."; break;
        case vox::spSend:           text = "How much of the spectral sound is sent into the shimmer reverb. Not used in Post-Reverb routing."; break;
        case vox::spFreeze:         text = "Holds the whole spectrum as it is until switched off. With nothing to hold yet, it waits for the first sound."; break;
        case vox::spFrzLow:         text = "Holds what sounds below 250 Hz while the rest follows the voice. It waits for sound if there is none."; break;
        case vox::spFrzLoMid:       text = "Holds the band from 250 Hz to 1.2 kHz while the rest follows the voice. It waits for sound if there is none."; break;
        case vox::spFrzHiMid:       text = "Holds the band from 1.2 kHz to 5 kHz while the rest follows the voice. It waits for sound if there is none."; break;
        case vox::spFrzHigh:        text = "Holds what sounds above 5 kHz while the rest follows the voice. It waits for sound if there is none."; break;
        case vox::spSustain:        text = "How long each harmonic rings on after the voice has left it, from a moment to about twenty seconds."; break;
        case vox::spSmear:          text = "How slowly new sound is let in: higher values soften the attacks and let notes melt into one another."; break;
        case vox::spShift:          text = "Transposes everything the engine holds, in semitones, with fine steps for detuning."; break;
        case vox::spStretch:        text = "Spreads the harmonics away from 1 kHz, or pulls them towards it below zero: bell-like, metallic tones."; break;
        case vox::spScatter:        text = "Moves the harmonics to new, slowly wandering places, band by band: a note loosens into a shifting cluster."; break;
        case vox::spHarm:           text = "Adds an octave and a twelfth above everything that sounds, like overtones drawn out of the voice."; break;
        case vox::spDiffusion:      text = "Dissolves the voice into haze: at full, what is left of a sung note is its colour, held like breath."; break;
        case vox::spMotion:         text = "Lets every band of the spectrum swell and fade at its own pace, so a held sound keeps changing colour."; break;
        case vox::spMotionRate:     text = "How fast the bands swell and fade; how far is set with Spectral Motion."; break;
        case vox::spBright:         text = "Tilts the spectral sound around 1 kHz: up for more air and less body, down for the opposite."; break;

        // ---- 03 octave cloud (the layers follow further down)
        case vox::clOn:             text = "Switches the octave cloud on: up to eight transposed copies of the voice that still sound like the singer."; break;
        case vox::clLevel:          text = "Level of the cloud itself, straight to the output rather than into the reverb."; break;
        case vox::clSend:           text = "How much of the cloud is sent into the shimmer reverb. Not used in Post-Reverb routing."; break;
        case vox::clUpper:          text = "Level of every layer tuned above the voice, apart from the fifths and fourths."; break;
        case vox::clLower:          text = "Level of every layer tuned below the voice, apart from the fifths and fourths."; break;
        case vox::clFifth:          text = "Level of the layers tuned a fifth or a fourth away (7 or 5 semitones), in any octave, up or down."; break;
        case vox::clDensity:        text = "How many of the eight layers sound, counted from layer 1; values in between fade the next one in."; break;
        case vox::clSpread:         text = "How far the layers move out to their own pan positions; at 0 % they all sit in the centre."; break;
        case vox::clRandom:         text = "Lets every layer wander slightly in pitch, level and timing, so the cloud sounds like separate singers."; break;
        case vox::clMod:            text = "Gives every layer a gentle vibrato of its own; together they sound like a slow chorus."; break;
        case vox::clModRate:        text = "How fast the layers' vibrato moves; how far is set with Cloud Modulation."; break;

        // ---- 04 reverse atmosphere
        case vox::rvOn:             text = "Switches the reverse engine on: the voice is recorded and played backwards in overlapping swells."; break;
        case vox::rvLevel:          text = "Level of the reverse sound itself, straight to the output rather than into the reverb."; break;
        case vox::rvSend:           text = "How much of the reverse sound is sent into the shimmer reverb. Not used in Post-Reverb routing."; break;
        case vox::rvLength:         text = "How long each backwards swell lasts. Not used while Reverse Sync is on."; break;
        case vox::rvSync:           text = "Locks the swells to the host tempo: Reverse Division sets their length and they follow the song position."; break;
        case vox::rvDiv:            text = "Length of each swell as a note value, used while Reverse Sync is on."; break;
        case vox::rvDensity:        text = "How many backwards streams overlap, up to six: one gives separate swells, more a continuous wash."; break;
        case vox::rvPitch:          text = "Transposes the backwards sound in semitones; higher pitches also run through the recording faster."; break;
        case vox::rvAttack:         text = "How much of each pass is spent swelling in: high gives the long reverse rise, low starts abruptly."; break;
        case vox::rvRelease:        text = "How each pass ends: low cuts off sharply at its peak, as reversed sound does, high fades it away."; break;
        case vox::rvFeedback:       text = "Feeds the backwards sound into the recording again, so it returns as fading echoes."; break;
        case vox::rvSmear:          text = "Smears the voice before it is recorded: low keeps the reversed words crisp, high turns them to mist."; break;
        case vox::rvFreeze:         text = "Stops the recording: the streams keep turning the same moment over. If nothing is recorded yet, it waits."; break;
        case vox::rvShimmer:        text = "Adds a copy of the backwards sound an octave higher."; break;

        // ---- 05 granular cloud
        case vox::grOn:             text = "Switches the granular engine on: the last seconds of the voice replayed as a cloud of short grains."; break;
        case vox::grLevel:          text = "Level of the grains themselves, straight to the output rather than into the reverb."; break;
        case vox::grSend:           text = "How much of the grains is sent into the shimmer reverb. Not used in Post-Reverb routing."; break;
        case vox::grMode:           text = "How grains are scheduled and shaped. Frozen records while there is a voice and holds when it stops."; break;
        case vox::grSize:           text = "Length of each grain: short ones turn the voice into a buzz, long ones keep whole syllables."; break;
        case vox::grDensity:        text = "How many grains start each second: few give separate drops, many a continuous texture."; break;
        case vox::grPosition:       text = "How far back in the recording the grains are taken from: 0 % is just now, 100 % six seconds ago."; break;
        case vox::grRandom:         text = "Scatters the grains in place, timing, length and level; in some modes also in pitch."; break;
        case vox::grPitch:          text = "Transposes every grain, in semitones with fine steps."; break;
        case vox::grSpeed:          text = "How the reading point travels: 100 % keeps up with the singer, 0 % stands still, below zero it walks back."; break;
        case vox::grOverlap:        text = "How softly grains fade in and out: low gives hard, clicking edges, high lets them melt into each other."; break;
        case vox::grDirection:      text = "The chance that a grain plays backwards. The Reverse and Random modes decide that for themselves."; break;
        case vox::grFeedback:       text = "Feeds the grains into the recording again, so later grains are made of grains: denser and longer."; break;
        case vox::grSpread:         text = "How far across the stereo field the grains are thrown; at 0 % they all sit in the centre."; break;
        case vox::grFreeze:         text = "Stops the recording: the grains go on for ever with what is in memory. If it is empty, it waits for sound."; break;

        // ---- 06 modulation (the LFOs and the matrix follow further down)
        case vox::envAttack:        text = "How quickly the Envelope source rises when the sound gets louder."; break;
        case vox::envRelease:       text = "How slowly the Envelope source falls back when the sound gets quieter."; break;
        case vox::envSens:          text = "How strongly the Envelope source reacts: raise it for quiet singing, lower it if it stays at the top."; break;
        case vox::envSource:        text = "What the Envelope source listens to: the voice, the side-chain input or the finished effect."; break;
        case vox::rndRate:          text = "How often the Random source moves on to a new value."; break;
        case vox::rndSmooth:        text = "At 0 % the Random source jumps from value to value; at 100 % it glides smoothly between them."; break;

        // ---- 07 stereo space
        case vox::stOn:             text = "Switches all stereo shaping of the effect on or off, including the main Width control."; break;
        case vox::stMid:            text = "Level of the centre of the effect: what left and right have in common."; break;
        case vox::stSide:           text = "Level of what differs between left and right. A guard keeps it from outweighing the centre."; break;
        case vox::stLowWidth:       text = "Stereo width of the effect below the Width Crossover; keep it low for a firm, centred low end."; break;
        case vox::stXover:          text = "Below this frequency Low Width sets how wide the effect is, above it Width does."; break;
        case vox::stDiffusion:      text = "Adds width from blurred copies of the centre, placed in the sides only: it disappears in mono."; break;
        case vox::stAsym:           text = "Adds a few early echoes that arrive at different times left and right, like a room that is not symmetric."; break;
        case vox::stPanRate:        text = "How fast the effect swings from side to side; how far is set with Auto-Pan Depth."; break;
        case vox::stPanDepth:       text = "How far the effect swings from side to side."; break;
        case vox::stRotRate:        text = "How fast the stereo image turns back and forth; how far is set with Rotation Depth."; break;
        case vox::stRotDepth:       text = "How far the whole stereo image turns back and forth, up to 60 degrees each way."; break;
        case vox::stDepth:          text = "Moves the effect into the distance: further away it gets darker and a little quieter."; break;
        case vox::stPos:            text = "Places the effect to the left or the right of the centre."; break;
        case vox::stModL:           text = "Chorus-like movement of the left channel, independent of the right one."; break;
        case vox::stModR:           text = "Chorus-like movement of the right channel, independent of the left one."; break;
        case vox::stModRate:        text = "How fast the left and right channels move; the right always runs a little faster than the left."; break;

        // ---- 08 tone and texture (the EQ bands follow further down)
        case vox::tnOn:             text = "Switches all tone shaping on or off: the filters, EQ and textures of the effect and the dry voice's chain."; break;
        case vox::tnHP:             text = "Cuts the lows of the effect below this frequency, to keep it clear of mud and rumble. At 20 Hz it is off."; break;
        case vox::tnLP:             text = "Cuts the highs of the effect above this frequency, for a darker, softer sound. At 20 kHz it is off."; break;
        case vox::tnRes:            text = "Adds a ringing peak at the cut-off points of the wet high-pass and low-pass."; break;
        case vox::tnDrive:          text = "Drives the effect into saturation: a little adds warmth and density, a lot adds grit."; break;
        case vox::tnSatType:        text = "The character of Saturation: Warm is rounded and full, Tape smooth and even, Soft Clip has the hardest edge."; break;
        case vox::tnTape:           text = "Adds tape character: slow wow and flutter in the pitch, a low bump, softened highs, gentle saturation."; break;
        case vox::tnExciter:        text = "Adds new overtones made from the highs of the effect, for more air."; break;
        case vox::tnBits:           text = "Reduces the resolution of the effect: lower values add digital grit. At 24 bit it is off."; break;
        case vox::tnRate:           text = "Lowers the sample rate of the effect by this factor, for metallic, lo-fi overtones. At 1x it is off."; break;
        case vox::tnNoise:          text = "Adds a layer of soft noise that breathes with the effect and falls silent when it does."; break;
        case vox::dryHP:            text = "Cuts the lows of the dry voice below this frequency. At 20 Hz it is off."; break;
        case vox::dryLP:            text = "Cuts the highs of the dry voice above this frequency. At 20 kHz it is off."; break;
        case vox::dryDrive:         text = "Gently saturates the dry voice, making it warmer and thicker."; break;
        case vox::dryAir:           text = "Lifts or lowers the top of the dry voice, from about 9 kHz upwards."; break;

        // ---- frozen universe: what the FREEZE key holds
        case vox::fzMode:           text = "Snapshot holds the moment Freeze was pressed; Gather keeps adding whatever sounds after it."; break;
        case vox::fzSustain:        text = "How long the frozen sound lasts while Freeze is on: 100 % is for ever, 0 % dies away in about three seconds."; break;
        case vox::fzRelease:        text = "How long the frozen sound takes to fade out after Freeze is switched off."; break;
        case vox::fzPitch:          text = "Transposes the frozen sound in semitones."; break;
        case vox::fzMotion:         text = "How much the frozen sound moves inside: its bands swell and fade and its pitch drifts very slightly."; break;
        case vox::fzLevel:          text = "How loud the frozen sound is."; break;

        // ---- evolve
        case vox::evOn:             text = "Switches the evolve curve on: one drawn shape that moves all its targets together over time."; break;
        case vox::evSync:           text = "On, a cycle lasts Evolve Length in bars and follows the song position; off, it lasts Evolve Time."; break;
        case vox::evBars:           text = "Length of one cycle of the curve in bars, used while Evolve Sync is on."; break;
        case vox::evTime:           text = "Length of one cycle of the curve in seconds, used while Evolve Sync is off."; break;
        case vox::evMode:           text = "Loop repeats the curve, One-Shot plays it once and stays at its end, Ping-Pong runs it there and back."; break;
        case vox::evDepth:          text = "Scales the whole curve: how far all the Evolve targets are moved together."; break;
        case vox::evReverb:         text = "How far the curve lengthens Decay and enlarges Space as it rises; negative values do the opposite."; break;
        case vox::evShimmer:        text = "How far the curve raises Shimmer as it rises; negative values lower it instead."; break;
        case vox::evPitch:          text = "How far the curve bends the pitch of shimmer, cloud, grains and reverse: 100 % is an octave up, -100 % down."; break;
        case vox::evWidth:          text = "How far the curve widens the effect as it rises; negative values narrow it instead."; break;
        case vox::evBright:         text = "How far the curve brightens the reverb, the spectral sound and the wet low-pass; negative values darken them."; break;
        case vox::evGrain:          text = "How far the curve raises Grain Density as it rises; negative values thin the grains out instead."; break;
        case vox::evBloom:          text = "How far the curve raises Bloom as it rises; negative values lower it instead."; break;
        case vox::evMix:            text = "How far the curve moves Mix towards the effect as it rises; negative values move it towards the dry voice."; break;

        // ---- morph: the corners are A (top left), B (top right), C (bottom left), D (bottom right)
        case vox::morphOn:          text = "Makes the sound a blend of the four stored corners A, B, C and D; the puck then decides, not the dials."; break;
        case vox::morphX:           text = "Moves between the left corners (A top, C bottom) at 0 % and the right corners (B top, D bottom) at 100 %."; break;
        case vox::morphY:           text = "Moves between the bottom corners (C left, D right) at 0 % and the top corners (A left, B right) at 100 %."; break;

        default:                    break;
    }

    // ---- the indexed families: which one the index falls in, and where in it
    if (paramIndex >= vox::matrixBase)
    {
        const int source = (paramIndex - vox::matrixBase) / vox::kNumModDests;
        const int dest   = (paramIndex - vox::matrixBase) % vox::kNumModDests;

        // a destination that goes by another name on its own control, or has a scale worth knowing
        const char* note = "";

        switch (dest)
        {
            case vox::dstPitch:     note = ", an octave at 100 %"; break;
            case vox::dstSize:      note = " (the Space control)"; break;
            case vox::dstPan:       note = " (the Position control)"; break;
            case vox::dstCutoff:    note = " (the Wet Low-Pass)"; break;
            case vox::dstFeedback:  note = " (shimmer, grain and reverse)"; break;
            case vox::dstModDepth:  note = " (the Modulation control)"; break;
            default:                break;
        }

        text = "How much " + vox::modSourceNames()[source] + " moves " + vox::modDestNames()[dest] + note
             + "; negative values move it the other way.";
    }
    else if (paramIndex >= vox::lfoBase)
    {
        switch ((paramIndex - vox::lfoBase) % vox::kLfoFields)
        {
            case vox::lfShape:      text = "The pattern this LFO repeats: a wave, a random glide, random steps or a curve you draw yourself."; break;
            case vox::lfSync:       text = "Takes the speed from the host tempo and Division instead of Rate, and follows the song while it plays."; break;
            case vox::lfRate:       text = "How fast this LFO runs, in cycles per second. Not used while Sync is on."; break;
            case vox::lfDiv:        text = "Length of one cycle as a note value, from 1/16 to 8 bars. Used while Sync is on."; break;
            case vox::lfPhase:      text = "Shifts where in its cycle this LFO is; use it to set two LFOs of the same speed apart."; break;
            case vox::lfDepth:      text = "Scales everything this LFO does in the matrix; at 0 % it does nothing."; break;
            case vox::lfSmooth:     text = "Rounds off the corners and jumps of the shape, with up to a second of glide."; break;
            default:                break;
        }
    }
    else if (paramIndex >= vox::eqBase)
    {
        // band 1 is a low shelf, bands 2 and 3 are bells, band 4 is a high shelf
        const int band = (paramIndex - vox::eqBase) / vox::kEqFields;
        const bool lowShelf = band == 0, highShelf = band == vox::kNumEqBands - 1;

        switch ((paramIndex - vox::eqBase) % vox::kEqFields)
        {
            case vox::eqfFreq:
                text = lowShelf  ? "Where the low shelf turns over: its gain works on everything below this frequency."
                     : highShelf ? "Where the high shelf turns over: its gain works on everything above this frequency."
                                 : "Centre of this bell: its gain works on the region around this frequency.";
                break;

            case vox::eqfGain:
                text = lowShelf  ? "Lifts or cuts the lows of the effect, below the frequency of this shelf."
                     : highShelf ? "Lifts or cuts the highs of the effect, above the frequency of this shelf."
                                 : "Lifts or cuts the effect around the frequency of this bell.";
                break;

            case vox::eqfQ:
                text = (lowShelf || highShelf) ? "Shape of the shelf's slope: higher values make it steeper, with a bump and a dip beside it."
                                               : "Width of the bell: low values are broad and gentle, high values narrow and pointed.";
                break;

            default:
                break;
        }
    }
    else if (paramIndex >= vox::clLayerBase)
    {
        const int layer = (paramIndex - vox::clLayerBase) / vox::kClFields;
        const int field = (paramIndex - vox::clLayerBase) % vox::kClFields;

        switch (field)
        {
            case vox::clfPitch:     text = "Interval of this layer from the voice in semitones: 12 is an octave, 7 a fifth, 0 a unison."; break;
            case vox::clfFine:      text = "Detunes this layer by up to half a semitone; small offsets between layers thicken the cloud."; break;
            case vox::clfPan:       text = "Where this layer sits between left and right. Cloud Spread scales all the pans together."; break;
            case vox::clfDelay:     text = "How long after the voice this layer enters; staggered layers sound like a group, not one voice."; break;
            case vox::clfFormant:   text = "Changes the size of this layer's voice, not its pitch: up is smaller and brighter, down larger and darker."; break;
            case vox::clfCutoff:    text = "Low-pass for this layer: lower values soften it and set it further back. At the top it is open."; break;

            case vox::clfLevel:
                text = "How loud this layer is in the cloud.";

                // (OCTAVE DENSITY counts the layers in from the first: layer 1 always sounds)
                if (layer > 0)
                    text += " It is heard once Octave Density goes above " + juce::String (layer) + ".";

                break;

            default:
                break;
        }
    }

    if (text.isEmpty())
    {
        jassertfalse;       // a parameter that is in the table and not in here
        return vox::info (paramIndex).name;
    }

    return vox::info (paramIndex).name + ". " + text;
}

} // namespace vox::ui
