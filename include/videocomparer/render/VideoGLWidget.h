#pragma once

#include "videocomparer/common/VideoFrame.h"

#include <QMutex>
#include <QOpenGLBuffer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLWidget>
#include <QPoint>
#include <QPointF>

#include <array>

QT_FORWARD_DECLARE_CLASS(QWheelEvent)
QT_FORWARD_DECLARE_CLASS(QMouseEvent)

namespace videocomparer
{
class VideoGLWidget final : public QOpenGLWidget, protected QOpenGLExtraFunctions
{
public:
    explicit VideoGLWidget(QWidget* parent = nullptr);
    ~VideoGLWidget() override;

    void setPrimaryFrame(const VideoFrame& frame);
    void setSecondaryFrame(const VideoFrame& frame);
    void setComparisonMode(int mode);
    void setZoom(float zoom);
    void setPan(const QPointF& pan);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    struct GlPlaneSet
    {
        std::array<GLuint, 3> textures {0, 0, 0};
        std::array<GLuint, 3> pbos {0, 0, 0};
        int width = 0;
        int height = 0;
        bool initialized = false;
    };

    void initializeShaders();
    void initializeGeometry();
    void initializeFrameSet(GlPlaneSet& frameSet);
    void destroyFrameSet(GlPlaneSet& frameSet);
    void uploadFrame(const VideoFrame& frame, GlPlaneSet& frameSet, int textureOffset);
    void configurePlaneTexture(GLuint textureId, int width, int height);

    mutable QMutex frameMutex_;
    VideoFrame primaryFrame_;
    VideoFrame secondaryFrame_;
    bool hasPrimaryFrame_ = false;
    bool hasSecondaryFrame_ = false;
    int comparisonMode_ = 0;
    float zoom_ = 1.0f;
    QPointF pan_ {0.0, 0.0};
    QPoint lastMousePosition_;
    bool dragging_ = false;
    QOpenGLShaderProgram shaderProgram_;
    QOpenGLVertexArrayObject vao_;
    QOpenGLBuffer vbo_ {QOpenGLBuffer::VertexBuffer};
    std::array<GlPlaneSet, 2> frameSets_;
};
}
