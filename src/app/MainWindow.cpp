#include "videocomparer/app/MainWindow.h"

#include "videocomparer/controller/SyncController.h"
#include "videocomparer/render/VideoGLWidget.h"

#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

namespace videocomparer
{
MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , controller_(new SyncController(this))
{
    setupUi();
    connectSignals();
}

MainWindow::~MainWindow() = default;

void MainWindow::setupUi()
{
    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    auto* controlsLayout = new QHBoxLayout();

    loadLeftButton_ = new QPushButton(QStringLiteral("加载左视频"), this);
    loadRightButton_ = new QPushButton(QStringLiteral("加载右视频"), this);
    playButton_ = new QPushButton(QStringLiteral("播放"), this);
    stepBackwardButton_ = new QPushButton(QStringLiteral("上一帧"), this);
    stepForwardButton_ = new QPushButton(QStringLiteral("下一帧"), this);
    modeComboBox_ = new QComboBox(this);
    speedComboBox_ = new QComboBox(this);
    modeComboBox_->addItem(QStringLiteral("左右分屏"), 0);
    modeComboBox_->addItem(QStringLiteral("差值对比"), 1);
    speedComboBox_->addItem(QStringLiteral("0.50x"), 0.5);
    speedComboBox_->addItem(QStringLiteral("0.75x"), 0.75);
    speedComboBox_->addItem(QStringLiteral("1.00x"), 1.0);
    speedComboBox_->addItem(QStringLiteral("1.25x"), 1.25);
    speedComboBox_->addItem(QStringLiteral("1.50x"), 1.5);
    speedComboBox_->addItem(QStringLiteral("2.00x"), 2.0);
    speedComboBox_->setCurrentIndex(2);
    statusLabel_ = new QLabel(QStringLiteral("等待加载视频"), this);
    frameSlider_ = new QSlider(Qt::Horizontal, this);
    frameSlider_->setRange(0, 0);

    controlsLayout->addWidget(loadLeftButton_);
    controlsLayout->addWidget(loadRightButton_);
    controlsLayout->addWidget(playButton_);
    controlsLayout->addWidget(stepBackwardButton_);
    controlsLayout->addWidget(stepForwardButton_);
    controlsLayout->addWidget(modeComboBox_);
    controlsLayout->addWidget(new QLabel(QStringLiteral("倍速"), this));
    controlsLayout->addWidget(speedComboBox_);

    videoWidget_ = new VideoGLWidget(this);

    rootLayout->addLayout(controlsLayout);
    rootLayout->addWidget(frameSlider_);
    rootLayout->addWidget(videoWidget_, 1);
    rootLayout->addWidget(statusLabel_);

    setCentralWidget(central);
    resize(1400, 900);
    setWindowTitle(QStringLiteral("VideoComparer"));
}

void MainWindow::connectSignals()
{
    connect(loadLeftButton_, &QPushButton::clicked, this, [this]()
    {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择左视频"));
        if (!path.isEmpty())
        {
            controller_->loadLeftSource(path);
        }
    });

    connect(loadRightButton_, &QPushButton::clicked, this, [this]()
    {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择右视频"));
        if (!path.isEmpty())
        {
            controller_->loadRightSource(path);
        }
    });

    connect(playButton_, &QPushButton::clicked, this, [this]()
    {
        if (playButton_->text() == QStringLiteral("播放"))
        {
            controller_->play();
            playButton_->setText(QStringLiteral("暂停"));
        }
        else
        {
            controller_->pause();
            playButton_->setText(QStringLiteral("播放"));
        }
    });

    connect(stepBackwardButton_, &QPushButton::clicked, this, [this]() { controller_->stepBackward(); });
    connect(stepForwardButton_, &QPushButton::clicked, this, [this]() { controller_->stepForward(); });
    connect(modeComboBox_, &QComboBox::currentIndexChanged, this, [this](const int index)
    {
        videoWidget_->setComparisonMode(modeComboBox_->itemData(index).toInt());
    });
    connect(speedComboBox_, &QComboBox::currentIndexChanged, this, [this](const int index)
    {
        controller_->setPlaybackSpeed(speedComboBox_->itemData(index).toDouble());
    });
    connect(frameSlider_, &QSlider::sliderReleased, this, [this]()
    {
        controller_->seekBoth(frameSlider_->value());
    });

    controller_->setPlaybackSpeed(speedComboBox_->currentData().toDouble());

    controller_->setFramesReadyCallback([this](const VideoFrame& left, const VideoFrame& right)
    {
        videoWidget_->setPrimaryFrame(left);
        videoWidget_->setSecondaryFrame(right);
    });
    controller_->setFramePositionChangedCallback([this](const int64_t frameIndex)
    {
        frameSlider_->blockSignals(true);
        frameSlider_->setValue(static_cast<int>(frameIndex));
        frameSlider_->blockSignals(false);
    });
    controller_->setSourceRangeChangedCallback([this](const int64_t maxFrameIndex)
    {
        frameSlider_->setRange(0, static_cast<int>(maxFrameIndex));
    });
    controller_->setStatusChangedCallback([this](const QString& message)
    {
        statusLabel_->setText(message);
    });
    controller_->setErrorCallback([this](const QString& message)
    {
        statusLabel_->setText(message);
        QMessageBox::warning(this, QStringLiteral("VideoComparer"), message);
    });
}
}
