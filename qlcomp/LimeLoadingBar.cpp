#include "LimeLoadingBar.h"
#include "LimeStyle.h"
#include <qglobal.h>

#ifdef QT3_BUILD
#include <qpainter.h>
#include <qevent.h>
#include <qapplication.h>
#include <qdesktopwidget.h>
#include <qfontmetrics.h>
#include <qtooltip.h>
#else
#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QApplication>
#include <QDesktopWidget>
#include <QFontMetrics>
#endif

namespace {
/* 按像素宽省略: URL 用中间省略(保域名首尾), 普通行尾部省略。
 * Qt3 无 QFontMetrics::elidedText, 这里二分长度自己算。 */
QString limeElide(const QFontMetrics& fm, const QString& text, int maxPx,
                  bool middle)
{
    if (maxPx <= 0 || qFontWidth(fm, text) <= maxPx) return text;
    const QString ell = QString(QChar(0x2026));
    const int ew = qFontWidth(fm, ell);
    const int budget = maxPx - ew;
    if (budget <= 0) return ell;
    int lo = 0, hi = text.length();
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        QString cand;
        if (middle) {
            const int head = mid / 2;
            cand = text.left(head) + text.right(mid - head);
        } else {
            cand = text.left(mid);
        }
        if (qFontWidth(fm, cand) <= budget) lo = mid;
        else hi = mid - 1;
    }
    if (!middle) return text.left(lo) + ell;
    const int head = lo / 2;
    return text.left(head) + ell + text.right(lo - head);
}
}

void limeDrawLoadingStrip(QPainter& p, const QRect& r, int phase,
                          const StyleParams::Palette& pal)
{
    if (!r.isValid() || r.height() <= 0) return;
    p.fillRect(r, pal.hoverBg);
    QColor c = pal.accent.isValid() ? pal.accent : pal.textPrimary;
#ifndef QT3_BUILD
    c.setAlpha(160);
#endif
    p.fillRect(QRect(r.x() + phase, r.y(), 90, r.height()), c);
}

LimeLoadingBar::LimeLoadingBar(QWidget* host, Edge edge, int thickness)
    : QWidget(host), m_host(host), m_edge(edge), m_thickness(thickness),
      m_timer(new QTimer(this)), m_pos(-80), m_busy(false)
{
    setFixedHeight(m_thickness);
    if (m_host)
        m_host->installEventFilter(this);
    connect(m_timer, SIGNAL(timeout()), this, SLOT(onTick()));
    syncGeometry();
    hide();
}

void LimeLoadingBar::setBusy(bool on)
{
    if (on == m_busy) return;
    m_busy = on;
    if (on) {
        m_pos = -80;
        if (!m_timer->isActive())
            m_timer->start(30);
        show();
        raise();
    } else {
        m_timer->stop();
        hide();
    }
    update();
}

void LimeLoadingBar::setDetailText(const QString& text)
{
    m_detail = text;
    updateToolTip();
}

void LimeLoadingBar::updateToolTip()
{
    if (m_detail.isEmpty()) {
#ifdef QT3_BUILD
        QToolTip::remove(this);
#else
        setToolTip(QString());
#endif
        return;
    }
    const QFontMetrics fm = fontMetrics();
    int maxPx = 640;
    if (QApplication::desktop() != 0) {
        const QRect ag = QApplication::desktop()->availableGeometry(this);
        maxPx = ag.width() - 80;          /* 不超过一屏幕宽度 */
    }
    if (maxPx < 240) maxPx = 240;
    QString out;
    const QStringList lines = qSplit(m_detail, QString(QChar('\n')));
    for (int i = 0; i < lines.size(); ++i) {
        if (i > 0) out += QChar('\n');
        const QString& ln = lines[i];
        const bool isUrl = (qIndexOf(ln, qFromUtf8("://")) >= 0);
        out += limeElide(fm, ln, maxPx, isUrl);
    }
#ifdef QT3_BUILD
    QToolTip::add(this, out);
#else
    setToolTip(out);
#endif
}

void LimeLoadingBar::syncGeometry()
{
    if (!m_host) return;
    const int w = m_host->width();
    if (m_edge == Bottom) {
        const int y = m_host->height() - m_thickness;
        setGeometry(0, y < 0 ? 0 : y, w, m_thickness);
    } else {
        setGeometry(0, 0, w, m_thickness);
    }
    raise();
}

bool LimeLoadingBar::eventFilter(QObject* o, QEvent* e)
{
    if (o == m_host
        && (e->type() == QEvent::Resize || e->type() == QEvent::Show))
        syncGeometry();
    return QWidget::eventFilter(o, e);
}

void LimeLoadingBar::mousePressEvent(QMouseEvent* e) { e->ignore(); }
void LimeLoadingBar::mouseReleaseEvent(QMouseEvent* e) { e->ignore(); }
void LimeLoadingBar::mouseMoveEvent(QMouseEvent* e) { e->ignore(); }
void LimeLoadingBar::wheelEvent(QWheelEvent* e) { e->ignore(); }

void LimeLoadingBar::onTick()
{
    const int w = width();
    m_pos += 8;
    if (m_pos > w + 80)
        m_pos = -80;
    update();
}

void LimeLoadingBar::paintEvent(QPaintEvent*)
{
    if (!m_busy)
        return;
    QPainter p(this);
    limeDrawLoadingStrip(p, rect(), m_pos, currentPalette());
    p.end();
}
