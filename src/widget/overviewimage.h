#pragma once

#include <QColor>
#include <QImage>
#include <memory>

#include "waveform/waveform.h"

class QPainter;
class WaveformSignalColors;

/// The picture of a whole track that WOverview scales into its strip: one
/// column per visual sample, 2 * 255 rows, transparent where there is no
/// signal.
///
/// A skin can have many overviews of the same deck. The RX3 skin has six, one
/// for every page with a strip of decks. Each picture takes 4 MB and drawing it
/// is most of the work of showing a new track, so overviews that show the same
/// waveform in the same colors share one. It lives as long as one of them uses
/// it. Only for the GUI thread.
class OverviewImage {
  public:
    enum class Style {
        Filtered,
        HSV,
        RGB,
    };

    /// Finds the picture another overview already has, or starts an empty one.
    static std::shared_ptr<OverviewImage> get(
            const ConstWaveformPointer& pWaveform,
            Style style,
            const WaveformSignalColors& colors,
            int width);

    /// Draws the part of the waveform up to `completion` that is not in the
    /// picture yet.
    void advanceTo(int completion);

    const QImage& image() const {
        return m_image;
    }

    /// The height of the loudest part so far, up to 255. Negative without any.
    float peak() const {
        return m_peak;
    }

  private:
    struct Colors {
        QColor low, mid, high;
        QColor rgbLow, rgbMid, rgbHigh;
        bool operator==(const Colors& other) const = default;
    };

    OverviewImage(const ConstWaveformPointer& pWaveform,
            Style style,
            const Colors& colors,
            int width);

    void drawHSV(QPainter* pPainter, int from, int to) const;
    void drawLMH(QPainter* pPainter, int from, int to) const;
    void drawRGB(int from, int to);

    const ConstWaveformPointer m_pWaveform;
    const Style m_style;
    const Colors m_colors;
    QImage m_image;
    int m_completion;
    float m_peak;
};
