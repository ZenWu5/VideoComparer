#include "videocomparer/app/MainWindow.h"
#include "videocomparer/common/DecoderError.h"
#include "videocomparer/common/VideoFrame.h"

#include <QApplication>
#include <QMetaType>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    qRegisterMetaType<videocomparer::DecoderError>("videocomparer::DecoderError");
    qRegisterMetaType<videocomparer::VideoFrame>("videocomparer::VideoFrame");

    videocomparer::MainWindow window;
    window.show();
    return app.exec();
}
