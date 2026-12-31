#include "widget/overviewimage.h"

#include <QPainter>
#include <QPen>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "util/colorcomponents.h"
#include "util/math.h"
#include "util/timer.h"
#include "waveform/renderers/waveformsignalcolors.h"

namespace {

/// The row where the left channel (up) meets the right one (down).
constexpr int kCenterRow = 255;

std::vector<std::weak_ptr<OverviewImage>> s_images;

/// The height to draw for a level of the overview, both up to 255. Loud music
/// is near the top nearly all the time, which made the overview a solid block.
/// The curve keeps the loudest parts and lowers the others, so that breaks and
/// drops can be told apart. Only the picture changes, never the sound. Being a
/// power, it does not depend on how loud the track is as a whole.
int overviewHeight(unsigned char level) {
    static const auto s_heights = [] {
        std::array<int, 256> heights;
        for (int i = 0; i < 256; ++i) {
            heights[i] = static_cast<int>(std::lround(255.0 * std::pow(i / 255.0, 1.5)));
        }
        return heights;
    }();
    return s_heights[level];
}

} // namespace

// static
std::shared_ptr<OverviewImage> OverviewImage::get(
        const ConstWaveformPointer& pWaveform,
        Style style,
        const WaveformSignalColors& signalColors,
        int width) {
    const Colors colors{signalColors.getLowColor(),
            signalColors.getMidColor(),
            signalColors.getHighColor(),
            signalColors.getRgbLowColor(),
            signalColors.getRgbMidColor(),
            signalColors.getRgbHighColor()};
    std::erase_if(s_images, [](const auto& pWeak) { return pWeak.expired(); });
    for (const auto& pWeak : s_images) {
        const auto pImage = pWeak.lock();
        if (pImage && pImage->m_pWaveform == pWaveform && pImage->m_style == style &&
                pImage->m_image.width() == width && pImage->m_colors == colors) {
            return pImage;
        }
    }
    const auto pImage = std::shared_ptr<OverviewImage>(
            new OverviewImage(pWaveform, style, colors, width));
    s_images.push_back(pImage);
    return pImage;
}

OverviewImage::OverviewImage(const ConstWaveformPointer& pWaveform,
        Style style,
        const Colors& colors,
        int width)
        : m_pWaveform(pWaveform),
          m_style(style),
          m_colors(colors),
          m_image(width, 2 * kCenterRow, QImage::Format_ARGB32_Premultiplied),
          m_completion(0),
          m_peak(-1.0f) {
    m_image.fill(Qt::transparent);
}

void OverviewImage::advanceTo(int completion) {
    if (completion <= m_completion) {
        return;
    }
    ScopedTimer t(QStringLiteral("OverviewImage::advanceTo"));

    if (m_style == Style::RGB) {
        drawRGB(m_completion, completion);
    } else {
        QPainter painter(&m_image);
        painter.translate(0.0, kCenterRow);
        if (m_style == Style::Filtered) {
            drawLMH(&painter, m_completion, completion);
        } else {
            drawHSV(&painter, m_completion, completion);
        }
    }

    for (int i = m_completion; i < completion; i += 2) {
        m_peak = math_max3(m_peak,
                static_cast<float>(overviewHeight(m_pWaveform->getAll(i))),
                static_cast<float>(overviewHeight(m_pWaveform->getAll(i + 1))));
    }
    m_completion = completion;
}

void OverviewImage::drawHSV(QPainter* pPainter, int from, int to) const {
    // Get HSV of low color.
    float h, s, v;
    getHsvF(m_colors.low, &h, &s, &v);

    QColor color;
    float lo, hi, total;

    unsigned char maxLow[2] = {0, 0};
    unsigned char maxHigh[2] = {0, 0};
    unsigned char maxMid[2] = {0, 0};
    unsigned char maxAll[2] = {0, 0};

    for (int currentCompletion = from;
            currentCompletion < to;
            currentCompletion += 2) {
        maxAll[0] = m_pWaveform->getAll(currentCompletion);
        maxAll[1] = m_pWaveform->getAll(currentCompletion + 1);
        if (maxAll[0] || maxAll[1]) {
            maxLow[0] = m_pWaveform->getLow(currentCompletion);
            maxLow[1] = m_pWaveform->getLow(currentCompletion + 1);
            maxMid[0] = m_pWaveform->getMid(currentCompletion);
            maxMid[1] = m_pWaveform->getMid(currentCompletion + 1);
            maxHigh[0] = m_pWaveform->getHigh(currentCompletion);
            maxHigh[1] = m_pWaveform->getHigh(currentCompletion + 1);

            total = (maxLow[0] + maxLow[1] + maxMid[0] + maxMid[1] +
                            maxHigh[0] + maxHigh[1]) *
                    1.2f;

            // Prevent division by zero
            if (total > 0) {
                // Normalize low and high
                // (mid not need, because it not change the color)
                lo = (maxLow[0] + maxLow[1]) / total;
                hi = (maxHigh[0] + maxHigh[1]) / total;
            } else {
                lo = hi = 0.0;
            }

            // Set color
            color.setHsvF(h, 1.0f - hi, 1.0f - lo);

            pPainter->setPen(color);
            pPainter->drawLine(QPoint(currentCompletion / 2, -overviewHeight(maxAll[0])),
                    QPoint(currentCompletion / 2, overviewHeight(maxAll[1])));
        }
    }
}

void OverviewImage::drawLMH(QPainter* pPainter, int from, int to) const {
    QColor lowColor = m_colors.low;
    QPen lowColorPen(QBrush(lowColor), 1);

    QColor midColor = m_colors.mid;
    QPen midColorPen(QBrush(midColor), 1);

    QColor highColor = m_colors.high;
    QPen highColorPen(QBrush(highColor), 1);

    int currentCompletion = 0;
    for (currentCompletion = from;
            currentCompletion < to;
            currentCompletion += 2) {
        const int lowNeg = overviewHeight(m_pWaveform->getLow(currentCompletion));
        const int lowPos = overviewHeight(m_pWaveform->getLow(currentCompletion + 1));
        if (lowPos || lowNeg) {
            pPainter->setPen(lowColorPen);
            pPainter->drawLine(QPoint(currentCompletion / 2, -lowNeg),
                    QPoint(currentCompletion / 2, lowPos));
        }
    }

    for (currentCompletion = from;
            currentCompletion < to;
            currentCompletion += 2) {
        pPainter->setPen(midColorPen);
        pPainter->drawLine(QPoint(currentCompletion / 2,
                                   -overviewHeight(m_pWaveform->getMid(currentCompletion))),
                QPoint(currentCompletion / 2,
                        overviewHeight(m_pWaveform->getMid(currentCompletion + 1))));
    }

    for (currentCompletion = from;
            currentCompletion < to;
            currentCompletion += 2) {
        pPainter->setPen(highColorPen);
        pPainter->drawLine(QPoint(currentCompletion / 2,
                                   -overviewHeight(m_pWaveform->getHigh(currentCompletion))),
                QPoint(currentCompletion / 2,
                        overviewHeight(m_pWaveform->getHigh(currentCompletion + 1))));
    }
}

void OverviewImage::drawRGB(int from, int to) {
    float lowR, lowG, lowB;
    getRgbF(m_colors.rgbLow, &lowR, &lowG, &lowB);
    float midR, midG, midB;
    getRgbF(m_colors.rgbMid, &midR, &midG, &midB);
    float highR, highG, highB;
    getRgbF(m_colors.rgbHigh, &highR, &highG, &highB);

    // A line of one color for each channel, from the center row outwards.
    // Negative length: no line.
    struct Line {
        int length;
        QRgb color;
    };
    const auto lineAt = [&](int i) {
        const float low = m_pWaveform->getLow(i);
        const float mid = m_pWaveform->getMid(i);
        const float high = m_pWaveform->getHigh(i);
        const float red = low * lowR + mid * midR + high * highR;
        const float green = low * lowG + mid * midG + high * highG;
        const float blue = low * lowB + mid * midB + high * highB;
        const float max = math_max3(red, green, blue);
        if (max <= 0.0f) {
            return Line{-1, 0};
        }
        return Line{overviewHeight(m_pWaveform->getAll(i)),
                QColor::fromRgbF(red / max, green / max, blue / max)
                        .rgba64()
                        .toArgb32()};
    };

    const int firstColumn = from / 2;
    const int columns = std::min((to + 1) / 2, m_image.width()) - firstColumn;
    if (columns <= 0) {
        return;
    }
    std::vector<Line> left(columns);
    std::vector<Line> right(columns);
    for (int x = 0; x < columns; ++x) {
        left[x] = lineAt(2 * (firstColumn + x));
        right[x] = lineAt(2 * (firstColumn + x) + 1);
    }

    // Row by row, the way the picture is in memory. Drawing the lines one by
    // one with QPainter gives the same picture, but took over a second of the
    // GUI thread on a Raspberry Pi 3B while a track was loading.
    const auto drawRow = [&](int row, int distance, const std::vector<Line>& lines) {
        QRgb* pPixels = reinterpret_cast<QRgb*>(m_image.scanLine(row)) + firstColumn;
        for (int x = 0; x < columns; ++x) {
            pPixels[x] = lines[x].length >= distance ? lines[x].color : pPixels[x];
        }
    };
    for (int row = 0; row <= kCenterRow; ++row) {
        drawRow(row, kCenterRow - row, left);
    }
    // The right channel is on top in the center row
    for (int row = kCenterRow; row < m_image.height(); ++row) {
        drawRow(row, row - kCenterRow, right);
    }
}
