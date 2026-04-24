#pragma once

#include <QMainWindow>

QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QSlider)

namespace videocomparer
{
class SyncController;
class VideoGLWidget;

class MainWindow final : public QMainWindow
{
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void setupUi();
    void connectSignals();

    SyncController* controller_ = nullptr;
    VideoGLWidget* videoWidget_ = nullptr;
    QPushButton* loadLeftButton_ = nullptr;
    QPushButton* loadRightButton_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* stepBackwardButton_ = nullptr;
    QPushButton* stepForwardButton_ = nullptr;
    QSlider* frameSlider_ = nullptr;
    QComboBox* modeComboBox_ = nullptr;
    QComboBox* speedComboBox_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};
}
