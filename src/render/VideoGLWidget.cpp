#include "videocomparer/render/VideoGLWidget.h"

#include "videocomparer/common/Logging.h"

#include <QCoreApplication>
#include <QFile>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QSurfaceFormat>
#include <QWheelEvent>

#include <algorithm>
#include <cstring>

namespace videocomparer
{
namespace
{
constexpr auto kVertexShader = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTexCoord;
out vec2 vTexCoord;
void main()
{
    gl_Position = vec4(aPos, 0.0, 1.0);
    vTexCoord = aTexCoord;
}
)";

float safeAspect(const int width, const int height)
{
    if (width <= 0 || height <= 0)
    {
        return 1.0F;
    }

    return static_cast<float>(width) / static_cast<float>(height);
}
}

VideoGLWidget::VideoGLWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
}

VideoGLWidget::~VideoGLWidget()
{
    makeCurrent();
    destroyFrameSet(frameSets_[0]);
    destroyFrameSet(frameSets_[1]);
    vbo_.destroy();
    vao_.destroy();
    doneCurrent();
}

void VideoGLWidget::setPrimaryFrame(const VideoFrame& frame)
{
    QMutexLocker locker(&frameMutex_);
    primaryFrame_ = frame;
    hasPrimaryFrame_ = frame.isValid();
    update();
}

void VideoGLWidget::setSecondaryFrame(const VideoFrame& frame)
{
    QMutexLocker locker(&frameMutex_);
    secondaryFrame_ = frame;
    hasSecondaryFrame_ = frame.isValid();
    update();
}

void VideoGLWidget::setComparisonMode(const int mode)
{
    comparisonMode_ = std::clamp(mode, 0, 1);
    update();
}

void VideoGLWidget::setZoom(const float zoom)
{
    zoom_ = std::clamp(zoom, 1.0f, 20.0f);
    update();
}

void VideoGLWidget::setPan(const QPointF& pan)
{
    pan_.setX(std::clamp(pan.x(), -1.0, 1.0));
    pan_.setY(std::clamp(pan.y(), -1.0, 1.0));
    update();
}

void VideoGLWidget::initializeGL()
{
    initializeOpenGLFunctions();
    glClearColor(0.05F, 0.05F, 0.05F, 1.0F);
    initializeShaders();
    initializeGeometry();
    initializeFrameSet(frameSets_[0]);
    initializeFrameSet(frameSets_[1]);
}

void VideoGLWidget::resizeGL(const int w, const int h)
{
    glViewport(0, 0, w, h);
}

void VideoGLWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT);

    VideoFrame primary;
    VideoFrame secondary;
    bool hasPrimary = false;
    bool hasSecondary = false;
    {
        QMutexLocker locker(&frameMutex_);
        primary = primaryFrame_;
        secondary = secondaryFrame_;
        hasPrimary = hasPrimaryFrame_;
        hasSecondary = hasSecondaryFrame_;
    }

    if (!hasPrimary)
    {
        return;
    }

    uploadFrame(primary, frameSets_[0], 0);
    if (hasSecondary)
    {
        uploadFrame(secondary, frameSets_[1], 3);
    }
    else
    {
        uploadFrame(primary, frameSets_[1], 3);
    }

    shaderProgram_.bind();
    shaderProgram_.setUniformValue("mode", comparisonMode_);
    shaderProgram_.setUniformValue("zoom", zoom_);
    shaderProgram_.setUniformValue("pan", QVector2D(static_cast<float>(pan_.x()), static_cast<float>(pan_.y())));
    shaderProgram_.setUniformValue("viewportAspect", safeAspect(width(), height()));
    shaderProgram_.setUniformValue("frameAspectA", safeAspect(primary.width, primary.height));
    shaderProgram_.setUniformValue("frameAspectB", safeAspect(secondary.width, secondary.height));

    vao_.bind();
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    vao_.release();
    shaderProgram_.release();
}

void VideoGLWidget::wheelEvent(QWheelEvent* event)
{
    const float step = event->angleDelta().y() > 0 ? 1.1F : 0.9F;
    setZoom(zoom_ * step);
    event->accept();
}

void VideoGLWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        dragging_ = true;
        lastMousePosition_ = event->pos();
    }
}

void VideoGLWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (!dragging_ || width() == 0 || height() == 0)
    {
        return;
    }

    const QPoint delta = event->pos() - lastMousePosition_;
    lastMousePosition_ = event->pos();

    const QPointF nextPan = pan_ + QPointF(-static_cast<double>(delta.x()) / width(), static_cast<double>(delta.y()) / height()) / zoom_;
    setPan(nextPan);
}

void VideoGLWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        dragging_ = false;
    }
}

void VideoGLWidget::initializeShaders()
{
    const QString deployedShaderPath = QCoreApplication::applicationDirPath() + QStringLiteral("/assets/shaders/video_compare.frag");
    QFile fragmentFile(deployedShaderPath);
    if (!fragmentFile.exists())
    {
        fragmentFile.setFileName(QStringLiteral(VIDEOCOMPARER_SHADER_DIR "/video_compare.frag"));
    }

    if (!fragmentFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        throw std::runtime_error("无法加载片元着色器。");
    }

    shaderProgram_.addShaderFromSourceCode(QOpenGLShader::Vertex, kVertexShader);
    shaderProgram_.addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentFile.readAll().constData());
    shaderProgram_.link();
    shaderProgram_.bind();
    shaderProgram_.setUniformValue("yPlaneA", 0);
    shaderProgram_.setUniformValue("uPlaneA", 1);
    shaderProgram_.setUniformValue("vPlaneA", 2);
    shaderProgram_.setUniformValue("yPlaneB", 3);
    shaderProgram_.setUniformValue("uPlaneB", 4);
    shaderProgram_.setUniformValue("vPlaneB", 5);
    shaderProgram_.release();
}

void VideoGLWidget::initializeGeometry()
{
    constexpr float vertices[] = {
        -1.0F, -1.0F, 0.0F, 1.0F,
         1.0F, -1.0F, 1.0F, 1.0F,
        -1.0F,  1.0F, 0.0F, 0.0F,
         1.0F,  1.0F, 1.0F, 0.0F
    };

    vao_.create();
    vao_.bind();

    vbo_.create();
    vbo_.bind();
    vbo_.allocate(vertices, static_cast<int>(sizeof(vertices)));

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

    vbo_.release();
    vao_.release();
}

void VideoGLWidget::initializeFrameSet(GlPlaneSet& frameSet)
{
    if (frameSet.initialized)
    {
        return;
    }

    glGenTextures(3, frameSet.textures.data());
    glGenBuffers(3, frameSet.pbos.data());
    frameSet.initialized = true;
}

void VideoGLWidget::destroyFrameSet(GlPlaneSet& frameSet)
{
    if (!frameSet.initialized)
    {
        return;
    }

    glDeleteTextures(3, frameSet.textures.data());
    glDeleteBuffers(3, frameSet.pbos.data());
    frameSet = GlPlaneSet {};
}

void VideoGLWidget::uploadFrame(const VideoFrame& frame, GlPlaneSet& frameSet, const int textureOffset)
{
    initializeFrameSet(frameSet);

    const std::array<int, 3> planeWidths {frame.width, frame.width / 2, frame.width / 2};
    const std::array<int, 3> planeHeights {frame.height, frame.height / 2, frame.height / 2};

    for (int plane = 0; plane < 3; ++plane)
    {
        glActiveTexture(GL_TEXTURE0 + textureOffset + plane);
        glBindTexture(GL_TEXTURE_2D, frameSet.textures[plane]);

        if (frameSet.width != frame.width || frameSet.height != frame.height)
        {
            configurePlaneTexture(frameSet.textures[plane], planeWidths[plane], planeHeights[plane]);
        }

        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, frameSet.pbos[plane]);
        const auto planeSize = static_cast<GLsizeiptr>(frame.planes[plane].size());
        glBufferData(GL_PIXEL_UNPACK_BUFFER, planeSize, nullptr, GL_STREAM_DRAW);
        void* mappedBuffer = glMapBufferRange(GL_PIXEL_UNPACK_BUFFER, 0, planeSize, GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);
        if (mappedBuffer != nullptr)
        {
            std::memcpy(mappedBuffer, frame.planes[plane].data(), frame.planes[plane].size());
            glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER);
        }

        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, planeWidths[plane], planeHeights[plane], GL_RED, GL_UNSIGNED_BYTE, nullptr);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    }

    frameSet.width = frame.width;
    frameSet.height = frame.height;
}

void VideoGLWidget::configurePlaneTexture(const GLuint textureId, const int width, const int height)
{
    glBindTexture(GL_TEXTURE_2D, textureId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
}
}
