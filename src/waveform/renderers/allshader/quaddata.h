#pragma once

#include <QOpenGLFunctions>
#include <algorithm>
#include <vector>

namespace allshader {
class QuadData;
}

/// Rectangles of one color each, for a shader with a position and an RGBA color
/// attribute. Takes 56 bytes a rectangle instead of the 144 of VertexData with
/// RGBAData: four corners rather than six, and colors in bytes. This matters
/// where thousands are sent to the GPU in every frame.
class allshader::QuadData {
    struct Vertex {
        GLfloat x, y;
        GLubyte color[4];
    };
    // As many as 16 bit indices can address
    static constexpr int kMaxQuadsPerDraw = 65536 / 4;

    std::vector<Vertex> m_vertices;
    std::vector<GLushort> m_indices;

    static GLubyte toByte(float value) {
        return static_cast<GLubyte>(std::clamp(value, 0.f, 1.f) * 255.f + 0.5f);
    }

  public:
    void addRectangle(float x1,
            float y1,
            float x2,
            float y2,
            float r,
            float g,
            float b,
            float a) {
        const GLubyte red = toByte(r);
        const GLubyte green = toByte(g);
        const GLubyte blue = toByte(b);
        const GLubyte alpha = toByte(a);
        m_vertices.push_back({x1, y1, {red, green, blue, alpha}});
        m_vertices.push_back({x2, y1, {red, green, blue, alpha}});
        m_vertices.push_back({x1, y2, {red, green, blue, alpha}});
        m_vertices.push_back({x2, y2, {red, green, blue, alpha}});
    }
    void clear() {
        m_vertices.clear();
    }
    void reserve(int quads) {
        m_vertices.reserve(4 * quads);
    }
    /// The number of rectangles
    int size() const {
        return static_cast<int>(m_vertices.size() / 4);
    }

    /// The shader must be bound and both attribute arrays enabled.
    void draw(QOpenGLFunctions* pGl, int positionLocation, int colorLocation) {
        const int indexedQuads = std::min(size(), kMaxQuadsPerDraw);
        for (int quad = static_cast<int>(m_indices.size() / 6); quad < indexedQuads; ++quad) {
            for (const int corner : {0, 1, 2, 2, 3, 1}) {
                m_indices.push_back(static_cast<GLushort>(4 * quad + corner));
            }
        }
        for (int first = 0; first < size(); first += kMaxQuadsPerDraw) {
            const int quads = std::min(size() - first, kMaxQuadsPerDraw);
            const Vertex* pFirst = m_vertices.data() + 4 * first;
            pGl->glVertexAttribPointer(positionLocation,
                    2,
                    GL_FLOAT,
                    GL_FALSE,
                    sizeof(Vertex),
                    &pFirst->x);
            pGl->glVertexAttribPointer(colorLocation,
                    4,
                    GL_UNSIGNED_BYTE,
                    GL_TRUE,
                    sizeof(Vertex),
                    pFirst->color);
            pGl->glDrawElements(GL_TRIANGLES,
                    6 * quads,
                    GL_UNSIGNED_SHORT,
                    m_indices.data());
        }
    }
};
