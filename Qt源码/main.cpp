#include "widget.h"
#include "questionsyncer.h"
#include <QApplication>


int main(int argc, char *argv[])
{
    qputenv("GST_DEBUG", "3"); // 启用 GStreamer 详细日志
    // 设置 GStreamer 插件路径（根据你的系统路径调整）
    qputenv("GST_PLUGIN_PATH", "/usr/lib/gstreamer-1.0");

    QuestionSyncer syncer;
    syncer.startSyncQuestion(10);

    QApplication a(argc, argv);
    Widget w;
    w.show();
    return a.exec();
}
