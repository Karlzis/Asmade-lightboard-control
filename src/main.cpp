/**
 * @file src/main.cpp
 * @brief 功能：启动 Windows 灯光控制台。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"

#include <QApplication>
#include <QScreen>

int main(int argc, char *argv[])
{
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

    QApplication app(argc, argv);
    QFont font("Microsoft YaHei UI");

    font.setPixelSize(14);
    app.setFont(font);
    app.setOrganizationName("Asmade");
    app.setApplicationName("LightboardControl");

    ControlPanel panel;
    const auto screen = app.primaryScreen()->availableGeometry().size();

    panel.resize(QSize(1366, 768).boundedTo(screen - QSize(24, 56)));
    panel.show();
    return app.exec();
}
