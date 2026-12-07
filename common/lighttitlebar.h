#ifndef LIGHTTITLEBAR_H
#define LIGHTTITLEBAR_H

// 本机 Windows 处于深色模式，Qt 6 会把标题栏也画成深色。
// 程序整体是浅色界面，这里把标题栏强制改回浅色，截图和演示时观感才统一。

#include <QWidget>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <dwmapi.h>

inline void applyLightTitleBar(QWidget *widget, bool light = true)
{
    if (!widget)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(widget->winId());
    BOOL dark = light ? FALSE : TRUE;
    // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE（Windows 10 1903 之后）
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
}
#else
inline void applyLightTitleBar(QWidget *, bool = true) {}
#endif

#endif // LIGHTTITLEBAR_H
