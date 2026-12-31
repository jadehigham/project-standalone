#include "widget/overviewimage.h"

#include <gtest/gtest.h>

#include <QDomDocument>
#include <QPainter>
#include <cmath>

#include "skin/legacy/skincontext.h"
#include "test/mixxxtest.h"
#include "util/colorcomponents.h"
#include "util/math.h"
#include "waveform/renderers/waveformsignalcolors.h"

namespace {

constexpr int kColumns = 400;

WaveformPointer makeWaveform() {
    auto pWaveform = WaveformPointer::create(44100, 44100 * 60, 441, kColumns);
    unsigned int seed = 12345;
    const auto next = [&seed] {
        seed = seed * 1103515245 + 12345;
        return static_cast<unsigned char>(seed >> 16);
    };
    for (int i = 0; i < pWaveform->getDataSize(); ++i) {
        const bool silent = (i / 2) % 17 == 0;
        pWaveform->data()[i].filtered.low = silent ? 0 : next();
        pWaveform->data()[i].filtered.mid = silent ? 0 : next();
        pWaveform->data()[i].filtered.high = silent ? 0 : next();
        // Also colored, but too quiet for a line, and as loud as it gets
        pWaveform->data()[i].filtered.all = i % 23 == 0 ? 0 : (i % 29 == 0 ? 255 : next());
    }
    return pWaveform;
}

int height(unsigned char level) {
    return static_cast<int>(std::lround(255.0 * std::pow(level / 255.0, 1.5)));
}

/// The picture as it was drawn before OverviewImage, line by line.
QImage paintRGB(const Waveform& waveform, const WaveformSignalColors& colors, int width) {
    QImage image(width, 2 * 255, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.translate(0.0, 255.0);
    float lr, lg, lb, mr, mg, mb, hr, hg, hb;
    getRgbF(colors.getRgbLowColor(), &lr, &lg, &lb);
    getRgbF(colors.getRgbMidColor(), &mr, &mg, &mb);
    getRgbF(colors.getRgbHighColor(), &hr, &hg, &hb);
    for (int i = 0; i < waveform.getDataSize(); ++i) {
        const float low = waveform.getLow(i);
        const float mid = waveform.getMid(i);
        const float high = waveform.getHigh(i);
        const float red = low * lr + mid * mr + high * hr;
        const float green = low * lg + mid * mg + high * hg;
        const float blue = low * lb + mid * mb + high * hb;
        const float max = math_max3(red, green, blue);
        if (max > 0.0) {
            QColor color;
            color.setRgbF(red / max, green / max, blue / max);
            painter.setPen(color);
            const int length = height(waveform.getAll(i));
            painter.drawLine(QPointF(i / 2, i % 2 ? 0 : -length),
                    QPointF(i / 2, i % 2 ? length : 0));
        }
    }
    return image;
}

class OverviewImageTest : public MixxxTest {
  protected:
    void SetUp() override {
        QDomDocument document;
        ASSERT_TRUE(document.setContent(QStringLiteral(
                "<Overview>"
                "<SignalColor>#ffffff</SignalColor>"
                "<SignalLowColor>#ff3300</SignalLowColor>"
                "<SignalMidColor>#33cc11</SignalMidColor>"
                "<SignalHighColor>#1155ee</SignalHighColor>"
                "<SignalRGBLowColor>#ff3300</SignalRGBLowColor>"
                "<SignalRGBMidColor>#33cc11</SignalRGBMidColor>"
                "<SignalRGBHighColor>#1155ee</SignalRGBHighColor>"
                "</Overview>")));
        colors.setup(document.documentElement(), SkinContext(config(), QString()));
    }

    WaveformSignalColors colors;
};

TEST_F(OverviewImageTest, SameAsPaintedLineByLine) {
    const auto pWaveform = makeWaveform();
    const int size = pWaveform->getDataSize();
    ASSERT_GT(size, 100);
    // One column more than there is data, as in WOverview
    const int width = size / 2 + 1;
    const QImage expected = paintRGB(*pWaveform, colors, width);
    // Something was painted: the first column with sound, in the center
    ASSERT_EQ(qAlpha(expected.pixel(1, 255)), 255);

    const auto pImage = OverviewImage::get(
            pWaveform, OverviewImage::Style::RGB, colors, width);
    pImage->advanceTo(size);
    EXPECT_EQ(pImage->image(), expected);
    EXPECT_FLOAT_EQ(pImage->peak(), 255.0f);
}

TEST_F(OverviewImageTest, DrawnInPartsAndNarrowerThanTheData) {
    const auto pWaveform = makeWaveform();
    const int size = pWaveform->getDataSize();
    const int width = size / 2 - 5;
    const auto pImage = OverviewImage::get(
            pWaveform, OverviewImage::Style::RGB, colors, width);
    for (int completion = 0; completion < size; completion += 38) {
        pImage->advanceTo(completion);
    }
    pImage->advanceTo(size);
    // Going back does nothing
    pImage->advanceTo(10);
    EXPECT_EQ(pImage->image(), paintRGB(*pWaveform, colors, width));
}

TEST_F(OverviewImageTest, SharedWhileInUse) {
    const auto pWaveform = makeWaveform();
    const auto pOther = makeWaveform();
    const auto get = [&](const WaveformPointer& pSource, OverviewImage::Style style) {
        return OverviewImage::get(pSource, style, colors, kColumns);
    };
    auto pImage = get(pWaveform, OverviewImage::Style::RGB);
    EXPECT_EQ(get(pWaveform, OverviewImage::Style::RGB), pImage);
    EXPECT_NE(get(pWaveform, OverviewImage::Style::HSV), pImage);
    EXPECT_NE(get(pOther, OverviewImage::Style::RGB), pImage);
    pImage->advanceTo(20);
    EXPECT_GE(pImage->peak(), 0.0f);
    // Not kept once nobody shows it
    pImage.reset();
    EXPECT_LT(get(pWaveform, OverviewImage::Style::RGB)->peak(), 0.0f);
}

} // namespace
