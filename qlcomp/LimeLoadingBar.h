#ifndef LIMELOADINGBAR_H
#define LIMELOADINGBAR_H

#include "qlcompat34.h"
#include "StyleParams.h"
#ifdef QT3_BUILD
#include <qwidget.h>
#include <qtimer.h>
#else
#include <QWidget>
#include <QTimer>
#endif

class QPainter;
class QRect;
class QPaintEvent;
class QEvent;
class QObject;
class QMouseEvent;
class QWheelEvent;

/* 贴在任意宿主控件顶部/底部的活动条(与顶部状态条同款外观)。
 * 自管理几何(监听宿主 resize/show)、鼠标穿透、空闲不绘制。 */
class LimeLoadingBar : public QWidget {
    Q_OBJECT
public:
    enum Edge { Top = 0x1, Bottom = 0x2, TopAndBottom = 0x3 };

    explicit LimeLoadingBar(QWidget* host, Edge edge = Top, int thickness = 3);
    void setBusy(bool on);
    bool isBusy() const { return m_busy; }
    /* 详细 tooltip 文本(raw, 可多行)。内部按屏幕可用宽度省略后下发。 */
    void setDetailText(const QString& text);

protected:
    void paintEvent(QPaintEvent* e);
    bool eventFilter(QObject* o, QEvent* e);
    void mousePressEvent(QMouseEvent* e);
    void mouseReleaseEvent(QMouseEvent* e);
    void mouseMoveEvent(QMouseEvent* e);
    void wheelEvent(QWheelEvent* e);

private slots:
    void onTick();

private:
    void syncGeometry();
    void updateToolTip();

    QWidget* m_host;
    Edge m_edge;
    int m_thickness;
    QTimer* m_timer;
    int m_pos;
    bool m_busy;
    QString m_detail;
};

/* 供自绘视图复用: 在指定矩形里画一条与 LimeLoadingBar 同款的活动条。
 * phase 为活动条左边缘(调用方按自身宽度循环维护)。 */
void limeDrawLoadingStrip(QPainter& p, const QRect& r, int phase,
                          const StyleParams::Palette& pal);

#endif
