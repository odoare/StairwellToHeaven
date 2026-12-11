/*
  ------------------------------------------------------------------------------
    DecayStairs.cpp

    See DecayStairs.h.

    Author: Olivier Doaré, github.com/odoare
    (c) 2026 Olivier Doaré
    SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-FXME-Commercial
  ------------------------------------------------------------------------------
*/

#include "DecayStairs.h"
#include "Theme.h"
#include <cmath>
#include <limits>

namespace
{
    constexpr double lowHz = 20.0, highHz = 22000.0;

    double stepCentreHz (int i) { return 25.0 * std::pow (2.0, (double) i / 3.0); }

    float freqToX (double hz, juce::Rectangle<float> r)
    {
        return r.getX() + r.getWidth() * (float) (std::log (hz / lowHz) / std::log (highHz / lowHz));
    }

    juce::String seconds (float s)
    {
        return s < 10.0f ? juce::String (s, 2) + " s" : juce::String (s, 1) + " s";
    }

    juce::String hertz (float hz)
    {
        return hz < 1000.0f ? juce::String (juce::roundToInt (hz)) + " Hz"
                            : juce::String (hz / 1000.0f, hz < 10000.0f ? 2 : 1) + " kHz";
    }

    /** The low and high cuts' gain at `hz` (the engine's 12 dB/octave
        Butterworth high- and low-pass; 1 where a cut is off). */
    float cutGain (double hz, float lowCutHz, float highCutHz)
    {
        double g = 1.0;
        if (lowCutHz > sth::StairwellEngine::lowCutOffHz)
        {
            const double r = std::pow (hz / lowCutHz, 2.0);
            g *= r / std::sqrt (1.0 + r * r);
        }
        if (highCutHz < sth::StairwellEngine::highCutOffHz)
        {
            const double r = std::pow (hz / highCutHz, 2.0);
            g /= std::sqrt (1.0 + r * r);
        }
        return (float) g;
    }
}

DecayStairs::DecayStairs (std::function<Snapshot()> src) : source (std::move (src))
{
    timerCallback();
    startTimerHz (20);
}

DecayStairs::~DecayStairs()
{
    stopTimer();
}

void DecayStairs::timerCallback()
{
    if (source == nullptr)
        return;
    const auto snap = source();
    const auto settings = sth::StairwellEngine::tankSettingsFor (snap.params);

    // Repaint only on a visible change (or while frozen: the edge breathes).
    const auto rt60Before = rt60;
    const float midBefore = midRt60, yMaxBefore = yMax;
    const bool frozenBefore = frozen;
    const float lowCutBefore = lowCutHz, highCutBefore = highCutHz;

    frozen = snap.params.freeze;
    lowCutHz = snap.params.lowCutHz;
    highCutHz = snap.params.highCutHz;
    float highest = 0.0f;
    for (int i = 0; i < numSteps; ++i)
    {
        const double t = fxme::TankReverb::rt60At (settings, stepCentreHz (i), snap.sampleRate);
        rt60[(size_t) i] = std::isfinite (t) ? (float) t : std::numeric_limits<float>::infinity();
        if (std::isfinite (t))
            highest = std::max (highest, (float) t);
    }
    const double mid = fxme::TankReverb::rt60At (settings, 1000.0, snap.sampleRate);
    midRt60 = std::isfinite (mid) ? (float) mid : std::numeric_limits<float>::infinity();

    // The scale: a round number of seconds over the highest step, eased so
    // it does not jump with every knob move.
    const float wanted = std::max (1.0f, std::ceil (highest * 1.15f));
    yMax = frozen ? yMax : (wanted > yMax ? wanted : yMax + 0.1f * (wanted - yMax));

    // The light follows the tail: -60 dB dark, 0 dB full.
    const float target = juce::jlimit (0.0f, 1.0f, (snap.tailEnergyDb + 60.0f) / 60.0f);
    glow += (target > glow ? 0.5f : 0.08f) * (target - glow);

    auto differs = [] (float a, float b) { return ! (std::abs (a - b) <= 1.0e-3f * std::max (1.0f, std::abs (a))); };
    bool layerChanged = frozen != frozenBefore || differs (yMax, yMaxBefore) || differs (midRt60, midBefore)
                        || differs (lowCutHz, lowCutBefore) || differs (highCutHz, highCutBefore);
    for (size_t i = 0; i < rt60.size() && ! layerChanged; ++i)
        layerChanged = differs (rt60[i], rt60Before[i]);
    // The steps or the scale moved: everything. Only the light: the plot,
    // in 2 % steps. Only Freeze's breathing: the plot's top edge.
    if (layerChanged || frozen != frozenBefore)
    {
        layerDirty = true;
        glowDrawn = glow;
        repaint();
    }
    else if (std::abs (glow - glowDrawn) > 0.02f)
    {
        glowDrawn = glow;
        repaint (plotArea().getSmallestIntegerContainer());
    }
    else if (frozen)
    {
        repaint (plotArea().withHeight (12.0f).getSmallestIntegerContainer());
    }
}

void DecayStairs::paint (juce::Graphics& g)
{
    using namespace sth;
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (theme::stoneDeep);
    g.fillRoundedRectangle (bounds, 5.0f);

    const auto plot = plotArea();
    if (plot.isEmpty())
        return;

    // The light above the stairs: its gradient at full strength, rendered
    // once, blended at the tail's level.
    {
        const auto lightColour = frozen ? theme::frozen : light;
        const auto plotArea = plot.getSmallestIntegerContainer();
        if (beam.getBounds() != plotArea.withZeroOrigin() || beamColour != lightColour)
        {
            beam = juce::Image (juce::Image::ARGB, plotArea.getWidth(), plotArea.getHeight(), true);
            juce::Graphics bg (beam);
            const auto r = plotArea.withZeroOrigin().toFloat();
            juce::ColourGradient gradient (lightColour, r.getCentreX(), r.getY() - r.getHeight() * 0.2f,
                                           lightColour.withAlpha (0.0f), r.getCentreX(), r.getY() + r.getHeight() * 0.75f,
                                           true);
            bg.setGradientFill (gradient);
            bg.fillRect (r);
            beamColour = lightColour;
        }
        g.setOpacity (frozen ? 0.55f : 0.12f + 0.45f * glowDrawn);
        g.drawImageAt (beam, plotArea.getX(), plotArea.getY());
        g.setOpacity (1.0f);
    }

    // The steps, the grid, the read-out and the frame, from their image.
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int lw = juce::roundToInt ((float) getWidth() * scale), lh = juce::roundToInt ((float) getHeight() * scale);
    if (layerDirty || std::abs (layerScale - scale) > 1.0e-3f || layer.getWidth() != lw || layer.getHeight() != lh)
    {
        layer = juce::Image (juce::Image::ARGB, juce::jmax (1, lw), juce::jmax (1, lh), true);
        juce::Graphics lg (layer);
        lg.addTransform (juce::AffineTransform::scale (scale));
        paintLayer (lg, bounds, plot);
        layerScale = scale;
        layerDirty = false;
    }
    g.drawImage (layer, getLocalBounds().toFloat());

    // Frozen: the flight's top edge glows, where every step now runs out,
    // breathing with the Freeze halo.
    if (frozen)
    {
        const float breath = 0.85f + 0.15f * (0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.0016f));
        for (int i = 5; i >= 1; --i)
        {
            g.setColour (theme::frozen.withAlpha (0.09f * breath));
            g.fillRect (plot.withHeight (2.0f * (float) i + 1.0f));
        }
        g.setColour (theme::frozen.brighter (0.3f).withAlpha (breath));
        g.fillRect (plot.withHeight (2.0f));
    }
}

void DecayStairs::paintCut (juce::Graphics& g, juce::Rectangle<float> plot, float hz, bool on, bool isLow)
{
    using namespace sth;
    if (! on)
        return;
    const float x = juce::jlimit (plot.getX(), plot.getRight(), freqToX (hz, plot));
    const float edge = isLow ? plot.getX() : plot.getRight();
    if (std::abs (x - edge) > 1.0f)
    {
        juce::ColourGradient shade (theme::stoneDeep.withAlpha (0.45f), edge, 0.0f,
                                    theme::stoneDeep.withAlpha (0.0f), x, 0.0f, false);
        g.setGradientFill (shade);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (x, edge), plot.getY(),
                                                                std::max (x, edge), plot.getBottom()));
    }

    const auto colour = (frozen ? theme::frozen : accent).withAlpha (0.85f);
    juce::Path line;
    line.startNewSubPath (x, plot.getY() + 22.0f);
    line.lineTo (x, plot.getBottom());
    juce::Path dashed;
    const float dashes[] = { 4.0f, 3.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dashes, 2);
    g.setColour (colour);
    g.fillPath (dashed);

    g.setFont (juce::FontOptions (10.0f));
    const auto label = (isLow ? "Low cut " : "High cut ") + hertz (hz);
    constexpr float w = 90.0f;
    const auto box = isLow ? juce::Rectangle<float> (x + 3.0f, plot.getY() + 22.0f, w, 12.0f)
                           : juce::Rectangle<float> (x - 3.0f - w, plot.getY() + 22.0f, w, 12.0f);
    g.drawText (label, box, isLow ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
}

void DecayStairs::paintLayer (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Rectangle<float> plot)
{
    using namespace sth;
    // Grid: seconds, and 100 Hz / 1 kHz / 10 kHz.
    g.setFont (juce::FontOptions (10.0f));
    const float stepSeconds = yMax <= 4.0f ? 1.0f : (yMax <= 10.0f ? 2.0f : (yMax <= 25.0f ? 5.0f : 10.0f));
    for (float s = stepSeconds; s < yMax; s += stepSeconds)
    {
        const float y = plot.getBottom() - plot.getHeight() * s / yMax;
        g.setColour (theme::panelLine.withAlpha (0.5f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (theme::dimText);
        g.drawText (juce::String ((int) s) + " s", juce::Rectangle<float> (bounds.getX() + 2.0f, y - 6.0f, 32.0f, 12.0f),
                    juce::Justification::centredLeft, false);
    }
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        const float x = freqToX (f, plot);
        g.setColour (theme::panelLine.withAlpha (0.5f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (theme::dimText);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f),
                    juce::Rectangle<float> (x - 15.0f, plot.getBottom() + 1.0f, 30.0f, 12.0f), juce::Justification::centred, false);
    }

    // The steps: stone at the bottom, light toward the top.
    for (int i = 0; i < numSteps; ++i)
    {
        const double edgeLow = stepCentreHz (i) / std::pow (2.0, 1.0 / 6.0);
        const double edgeHigh = stepCentreHz (i) * std::pow (2.0, 1.0 / 6.0);
        const float x0 = freqToX (std::max (edgeLow, lowHz), plot);
        const float x1 = freqToX (std::min (edgeHigh, highHz), plot);
        const float t = rt60[(size_t) i];
        const float frac = std::isfinite (t) ? juce::jlimit (0.0f, 1.0f, t / yMax) : 1.0f;
        const float top = plot.getBottom() - plot.getHeight() * frac;

        auto step = juce::Rectangle<float> (x0, top, std::max (1.0f, x1 - x0), plot.getBottom() - top);
        const auto topColour = frozen ? theme::frozen : theme::stoneLight.interpolatedWith (accent, 0.35f + 0.65f * frac);
        juce::ColourGradient body (topColour.withAlpha (0.9f), 0.0f, top, theme::stone, 0.0f, plot.getBottom(), false);
        g.setGradientFill (body);
        g.fillRect (step);

        // The tread: a bright edge on top of each step.
        g.setColour ((frozen ? theme::frozen : light).withAlpha (0.55f + 0.45f * frac));
        g.fillRect (step.withHeight (1.5f));
        g.setColour (theme::stoneDeep.withAlpha (0.6f));
        g.drawVerticalLine ((int) x1, top, plot.getBottom());

        // Past a cut, the step fades into the dark: what the tail keeps of
        // it, through the low and high cuts (at the step's centre).
        const float kept = cutGain (stepCentreHz (i), lowCutHz, highCutHz);
        if (kept < 0.99f)
        {
            g.setColour (theme::stoneDeep.withAlpha (0.8f * (1.0f - kept)));
            g.fillRect (step);
        }
    }

    // The cuts: a shade over what they remove, a line at their frequency,
    // and its value under the read-out.
    paintCut (g, plot, lowCutHz, lowCutHz > StairwellEngine::lowCutOffHz, true);
    paintCut (g, plot, highCutHz, highCutHz < StairwellEngine::highCutOffHz, false);

    // The read-out.
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (frozen ? theme::frozen : theme::text);
    const auto readout = frozen ? juce::String (juce::CharPointer_UTF8 ("Frozen \xe2\x88\x9e"))
                                : "RT60 " + seconds (midRt60) + " at 1 kHz";
    g.drawText (readout, plot.reduced (6.0f, 4.0f).removeFromTop (16.0f), juce::Justification::topRight, false);

    g.setColour (theme::panelLine);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
}
