#pragma once
// Reine C++-DSP-Klasse (ohne JUCE-Abhängigkeit) -> separat testbar.
#include <algorithm>
#include <cmath>

namespace vr
{
struct RiderParams
{
    float targetDb   = -18.0f; // gewünschter Vocal-Pegel (RMS, dBFS)
    float upperDb    = 9.0f;   // max. Anhebung
    float lowerDb    = 12.0f;  // max. Absenkung
    float speed      = 0.5f;   // 0..1
    float vocalSens  = 0.5f;   // 0..1 (höher = leisere Signale zählen als Gesang)
    float musicSens  = 0.0f;   // 0..1 (Einfluss des Sidechain-Signals)
};

class RiderEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        rmsCoeffVocal = coeffFromMs (80.0f);
        rmsCoeffMusic = coeffFromMs (300.0f);
        hpCoeff       = 1.0f - std::exp (-2.0f * 3.14159265f * 100.0f / sr);
        holdSamples   = (int) (0.25f * sr);
        relaxCoeff    = coeffFromMs (1500.0f);
        reset();
    }

    void reset()
    {
        hp1 = hp2 = 0.0f;
        vocalMs = musicMs = 0.0f;
        gainDb = 0.0f;
        gateOpen = false;
        holdCounter = 0;
    }

    void setParams (const RiderParams& p) { params = p; }

    // Ein Sample Detektor-Eingang (mono). Gibt den linearen Gain zurück.
    float process (float vocal, float music, bool hasMusic)
    {
        // Rumpel-Filter (2x Einpol-Hochpass ~100 Hz), damit Trittschall/Plosive nicht steuern
        hp1 += hpCoeff * (vocal - hp1);
        const float a = vocal - hp1;
        hp2 += hpCoeff * (a - hp2);
        const float v = a - hp2;

        vocalMs += rmsCoeffVocal * (v * v - vocalMs);
        musicMs += rmsCoeffMusic * (music * music - musicMs);

        const float vocalDb = 10.0f * std::log10 (vocalMs + 1.0e-12f);

        // Gate mit Hysterese: Pausen werden nicht "hochgezogen"
        const float openThr  = lerp (-30.0f, -65.0f, params.vocalSens);
        const float closeThr = openThr - 3.0f;
        if (! gateOpen && vocalDb > openThr)  gateOpen = true;
        if (gateOpen  && vocalDb < closeThr) { gateOpen = false; holdCounter = holdSamples; }

        const float attackMs  = lerp (60.0f, 8.0f,   params.speed);
        const float releaseMs = lerp (900.0f, 120.0f, params.speed);

        if (gateOpen)
        {
            float effTarget = params.targetDb;
            if (hasMusic && params.musicSens > 0.0f)
            {
                // Gesang soll mind. 'margin' dB über der Musik liegen
                const float musicDb = 10.0f * std::log10 (musicMs + 1.0e-12f);
                const float need = (musicDb + kMargin) - params.targetDb;
                effTarget += params.musicSens * std::max (0.0f, need);
            }

            const float desired = std::clamp (effTarget - vocalDb, -params.lowerDb, params.upperDb);
            const float c = coeffFromMs (desired < gainDb ? attackMs : releaseMs);
            gainDb += c * (desired - gainDb);
        }
        else if (holdCounter > 0)
        {
            --holdCounter; // Gain einfrieren
        }
        else
        {
            gainDb += relaxCoeff * (0.0f - gainDb); // langsam Richtung 0 dB
        }

        gainDb = std::clamp (gainDb, -params.lowerDb, params.upperDb);
        lastVocalDb = vocalDb;
        return std::exp (gainDb * 0.11512925465f);
    }

    float getGainDb() const    { return gainDb; }
    float getVocalDb() const   { return lastVocalDb; }

private:
    static constexpr float kMargin = 4.0f;
    static float lerp (float a, float b, float t) { return a + (b - a) * t; }
    float coeffFromMs (float ms) const { return 1.0f - std::exp (-1.0f / (0.001f * ms * sr)); }

    RiderParams params;
    float sr = 44100.0f;
    float rmsCoeffVocal = 0, rmsCoeffMusic = 0, hpCoeff = 0, relaxCoeff = 0;
    int holdSamples = 0, holdCounter = 0;
    float hp1 = 0, hp2 = 0, vocalMs = 0, musicMs = 0, gainDb = 0, lastVocalDb = -120.0f;
    bool gateOpen = false;
};
} // namespace vr
