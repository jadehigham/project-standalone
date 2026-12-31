#pragma once

#include <vector>

#include "shaders/rgbashader.h"
#include "util/class.h"
#include "waveform/renderers/allshader/quaddata.h"
#include "waveform/renderers/allshader/waveformrenderersignalbase.h"

namespace allshader {
class WaveformRendererRGB;
}

class allshader::WaveformRendererRGB final : public allshader::WaveformRendererSignalBase {
  public:
    explicit WaveformRendererRGB(WaveformWidgetRenderer* waveformWidget,
            ::WaveformRendererAbstract::PositionSource type =
                    ::WaveformRendererAbstract::Play);

    // override ::WaveformRendererSignalBase
    void onSetup(const QDomNode& node) override;

    void initializeGL() override;
    void paintGL() override;

  private:
    mixxx::RGBAShader m_shader;
    QuadData m_quads;

    struct Column {
        float top;
        float bottom;
        float red;
        float green;
        float blue;
    };
    std::vector<Column> m_columns;

    bool m_isSlipRenderer;

    DISALLOW_COPY_AND_ASSIGN(WaveformRendererRGB);
};
