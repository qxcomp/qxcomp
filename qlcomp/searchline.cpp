#include "searchline.h"
#include "LimeStyle.h"
#include "StyleParams.h"

#ifdef QT3_BUILD
#include <qpen.h>             // QPen
#include <qpainter.h>         // QPainter
#include <qtimer.h>           // QTimer::singleShot
#else
#include <QPen>               // QPen
#include <QPainter>
#include <QTimer>             // QTimer::singleShot
#endif
#include <time.h>             // clock_gettime

#ifdef QT3_BUILD
#define QP_BG QColorGroup::Background
#define QP_FG QColorGroup::Foreground
#define QP_TX QColorGroup::Text
#else
#define QP_BG QPalette::Base
#define QP_FG QPalette::WindowText
#define QP_TX QPalette::Text
#endif

namespace {
/* 单调毫秒: 用于抑制弹窗回弹的短时间窗口. */
qint64 nowMs()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (qint64)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* 弹窗里的“清空历史”行: 加零宽空格做哨兵,避免与真实搜索词冲突 */
QString historyClearItemText()
{
    return QString(QChar(0x200B)) + qFromUtf8("清空搜索历史");
}
}

// ==================== SearchInputEdit ====================

SearchInputEdit::SearchInputEdit(QWidget* parent)
    : QLineEdit(parent), m_showing(true), m_normalPalette(palette()) {
    setFrame(false);
    showBlurPlaceholder();
}

void SearchInputEdit::setPlaceholders(const QString& blurText, const QString& focusText) {
    m_blurText = blurText;
    m_focusText = focusText;
    if (m_showing) {
        showBlurPlaceholder();
    }
}

void SearchInputEdit::showBlurPlaceholder() {
    m_showing = true;
    updatePlaceholder(m_blurText);
}

void SearchInputEdit::releasePlaceholder() {
    if (!m_showing) {
        return;
    }
    m_showing = false;
    blockSignals(true);
    clear();
    blockSignals(false);
    setGrayed(false);
}

void SearchInputEdit::focusInEvent(QFocusEvent* event) {
    if (m_showing) {
        /* 点击/获得焦点时真正清空占位，进入可输入状态 */
        releasePlaceholder();
    }
    QLineEdit::focusInEvent(event);
}

void SearchInputEdit::focusOutEvent(QFocusEvent* event) {
    QLineEdit::focusOutEvent(event);
    /* 焦点移出且无实际输入时恢复占位 */
    if (!m_showing && text().isEmpty()) {
        showBlurPlaceholder();
    }
}

void SearchInputEdit::keyPressEvent(QKeyEvent* event) {
    if (m_showing) {
        int key = event->key();
        if (key == Qt::Key_Backspace || key == Qt::Key_Delete || !event->text().isEmpty()) {
            releasePlaceholder();
        }
    }
    QLineEdit::keyPressEvent(event);

    /* 规则：首字符禁止为空格（docs/空格键播控规则.md 配套 1）
     * 用 QChar(' ') 兼容 Qt3（QLatin1Char 是 Qt4.7+） */
    if (text().startsWith(QChar(' '))) {
        const int pos = cursorPosition();
        setText(qTrim(text()));
        setCursorPosition(pos > 0 ? pos - 1 : 0);
    }
    /* 回车提交即交还焦点（配套 2：避免输入框长期吃掉空格） */
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        clearFocus();
}

void SearchInputEdit::updatePlaceholder(const QString& text) {
    blockSignals(true);
    setText(text);
    blockSignals(false);
    setGrayed(true);
}

void SearchInputEdit::setGrayed(bool gray) {
    if (gray) {
        if (m_showing) {
            QPalette p = m_normalPalette;
            QColor muted = currentPalette().textMuted;
            p.setColor(QPalette::Active, QP_TX, muted);
            p.setColor(QPalette::Inactive, QP_TX, muted);
            p.setColor(QPalette::Disabled, QP_TX, muted);
            setPalette(p);
        }
    } else {
        setPalette(m_normalPalette);
    }
}

void SearchInputEdit::capturePalette() {
    m_normalPalette = palette();
}

// ==================== SearchLineEdit ====================

SearchLineEdit::SearchLineEdit(QWidget* parent)
    : QFrame(parent), m_lastHideMs(0) {
    setFrameShape(QFrame::NoFrame);
    setFrameShadow(QFrame::Plain);

    QBoxLayout* layout = qNewBoxLayout(this, QBoxLayout::LeftToRight, 0, -1);
    qSetMargins(layout, 0, 0, 0, 0);
    layout->setSpacing(0);

    const StyleParams::Palette& pal = currentPalette();

    m_iconLabel = new QLabel(qFromUtf8("🔍"), this);
    m_iconLabel->setFixedWidth(24);
    m_iconLabel->setAlignment(Qt::AlignCenter);
    {
        QPalette p = m_iconLabel->palette();
        p.setColor(QPalette::Active, QP_FG, pal.textMuted);
        p.setColor(QPalette::Inactive, QP_FG, pal.textMuted);
        p.setColor(QPalette::Disabled, QP_FG, pal.textMuted);
        m_iconLabel->setPalette(p);
    }
    layout->addWidget(m_iconLabel);

    m_edit = new SearchInputEdit(this);
#ifdef QT3_BUILD
    m_edit->setName("SearchLineInnerEdit");
#else
    m_edit->setObjectName("SearchLineInnerEdit");
#endif
    {
        QPalette p = m_edit->palette();
        p.setColor(QPalette::Active, QP_BG, pal.baseBg);
        p.setColor(QPalette::Inactive, QP_BG, pal.baseBg);
        p.setColor(QPalette::Disabled, QP_BG, pal.baseBg);
        p.setColor(QPalette::Active, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Inactive, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Disabled, QP_TX, pal.textDisabled);
        m_edit->setPalette(p);
    }
    m_edit->capturePalette();
    layout->addWidget(m_edit, 1);
    connect(m_edit, SIGNAL(textChanged(const QString&)), this, SLOT(onEditTextChanged(const QString&)));
    m_edit->installEventFilter(this);

    m_clearLabel = new QLabel(qFromUtf8("✕"), this);
    m_clearLabel->setFixedWidth(20);
    m_clearLabel->setAlignment(Qt::AlignCenter);
    m_clearLabel->setCursor(QCursor(Qt::PointingHandCursor));
    m_clearLabel->hide();
    {
        QPalette p = m_clearLabel->palette();
        p.setColor(QPalette::Active, QP_FG, pal.textMuted);
        p.setColor(QPalette::Inactive, QP_FG, pal.textMuted);
        p.setColor(QPalette::Disabled, QP_FG, pal.textMuted);
        m_clearLabel->setPalette(p);
    }
    m_clearLabel->installEventFilter(this);
    layout->addWidget(m_clearLabel);

#ifdef QT3_BUILD
    m_popup = new QFrame(0, 0, Qt::WType_Popup);
#else
    m_popup = new QFrame(0, Qt::Popup);
#endif
    m_popup->setFrameShape(QFrame::StyledPanel);
    m_popup->setFrameShadow(QFrame::Plain);
    m_popup->setLineWidth(1);
    m_popup->hide();
    {
        QPalette p = m_popup->palette();
        p.setColor(QPalette::Active, QP_BG, pal.baseBg);
        p.setColor(QPalette::Inactive, QP_BG, pal.baseBg);
        p.setColor(QPalette::Disabled, QP_BG, pal.baseBg);
        p.setColor(QPalette::Active, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Inactive, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Disabled, QP_TX, pal.textDisabled);
        m_popup->setPalette(p);
    }
    QBoxLayout* popupLayout = qNewBoxLayout(m_popup, QBoxLayout::LeftToRight, 1, -1);
    popupLayout->setSpacing(0);

#ifdef QT3_BUILD
    m_list = new QListBox(m_popup);
    m_list->setFrameShape(QFrame::NoFrame);
    {
        QPalette p = m_list->palette();
        p.setColor(QPalette::Active, QP_BG, pal.baseBg);
        p.setColor(QPalette::Inactive, QP_BG, pal.baseBg);
        p.setColor(QPalette::Disabled, QP_BG, pal.baseBg);
        p.setColor(QPalette::Active, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Inactive, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Disabled, QP_TX, pal.textDisabled);
        m_list->setPalette(p);
    }
    popupLayout->addWidget(m_list);
    connect(m_list, SIGNAL(clicked(QListBoxItem*)), this, SLOT(onSuggestionClicked()));
#else
    m_list = new QListWidget(m_popup);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setUniformItemSizes(true);
    {
        QPalette p = m_list->palette();
        p.setColor(QPalette::Active, QP_BG, pal.baseBg);
        p.setColor(QPalette::Inactive, QP_BG, pal.baseBg);
        p.setColor(QPalette::Disabled, QP_BG, pal.baseBg);
        p.setColor(QPalette::Active, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Inactive, QP_TX, pal.textPrimary);
        p.setColor(QPalette::Disabled, QP_TX, pal.textDisabled);
        m_list->setPalette(p);
    }
    popupLayout->addWidget(m_list);
    connect(m_list, SIGNAL(itemClicked(QListWidgetItem*)), this, SLOT(onSuggestionClicked()));
#endif
    m_popup->installEventFilter(this);
    m_list->installEventFilter(this);
}

void SearchLineEdit::setPlaceholders(const QString& blurText, const QString& focusText) {
    m_edit->setPlaceholders(blurText, focusText);
}

void SearchLineEdit::setSuggestions(const QStringList& items) {
    m_suggestions = items;
    if (isVisible() && m_popup->isVisible()) {
        showPopup();
    }
}

void SearchLineEdit::setHistory(const QStringList& items)
{
    m_history = items;
    while (m_history.size() > 20) {
#ifdef QT3_BUILD
        const QString lastItem = m_history.last();
        m_history.remove(lastItem);
#else
        m_history.removeLast();
#endif
    }
}

void SearchLineEdit::addHistory(const QString& text)
{
    const QString t = qTrim(text);
    if (t.isEmpty()) return;
#ifdef QT3_BUILD
    m_history.remove(t);
#else
    m_history.removeAll(t);
#endif
    m_history.prepend(t);
    while (m_history.size() > 20) {
#ifdef QT3_BUILD
        const QString lastItem = m_history.last();
        m_history.remove(lastItem);
#else
        m_history.removeLast();
#endif
    }
    if (m_popup->isVisible()) showPopup();
}

void SearchLineEdit::clearHistory()
{
    if (m_history.isEmpty()) return;
    m_history.clear();
    hidePopup();
    emit historyCleared();
}

void SearchLineEdit::setText(const QString& text) {
    m_edit->releasePlaceholder();
    m_edit->setText(text);
}

void SearchLineEdit::resetToPlaceholder() {
    m_edit->showBlurPlaceholder();
    m_clearLabel->hide();
    hidePopup();
}

void SearchLineEdit::paintEvent(QPaintEvent* event) {
    QFrame::paintEvent(event);

    const StyleParams::Palette& pal = currentPalette();
    QPainter p(this);
#ifndef QT3_BUILD
    p.setRenderHint(QPainter::Antialiasing);
#endif

#ifdef QT3_BUILD
    QRect body(rect().left() + 1, rect().top() + 1, rect().width() - 2, rect().height() - 2);
#else
    QRect body = rect().adjusted(1, 1, -1, -1);
#endif
    p.setPen(Qt::NoPen);
    p.setBrush(pal.baseBg);
#ifdef QT3_BUILD
    p.drawRoundRect(body, 15, 15);
#else
    p.drawRoundedRect(body, 15, 15);
#endif

    QColor border = m_edit->hasFocus() ? pal.borderFocus : pal.border;
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(border, 1));
#ifdef QT3_BUILD
    p.drawRoundRect(body, 15, 15);
#else
    p.drawRoundedRect(body, 15, 15);
#endif
}

bool SearchLineEdit::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_edit) {
        if (event->type() == QEvent::KeyPress) {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
            int key = keyEvent->key();
            if (key == Qt::Key_Escape) {
                hidePopup();
                return true;
            }
            /* 回车:有联想项 → 选中项;无联想项 → 输入框原文(视频源搜索用) */
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                if (m_popup->isVisible() && !currentSuggestion().isEmpty()) {
                    activateCurrentSuggestion();
                } else {
                    const QString t = m_edit->actualText();
                    if (!t.isEmpty()) {
                        hidePopup();
                        m_edit->clearFocus();
                        emit triggered(t);
                    }
                }
                return true;
            }
            if (m_popup->isVisible()) {
                if (key == Qt::Key_Down) {
                    moveListSelection(1);
                    return true;
                }
                if (key == Qt::Key_Up) {
                    moveListSelection(-1);
                    return true;
                }
            }
        } else if (event->type() == QEvent::FocusOut) {
#ifdef QT3_BUILD
            const bool popupReason =
                (static_cast<QFocusEvent*>(event)->reason() == QFocusEvent::Popup);
#else
            const bool popupReason =
                (static_cast<QFocusEvent*>(event)->reason() == Qt::PopupFocusReason);
#endif
            /* popup 打开引起的失焦不是真正离开, 由弹窗自身的点击/失活逻辑关闭. */
            if (!popupReason)
                QTimer::singleShot(0, this, SLOT(onEditFocusOutDeferred()));
        } else if (event->type() == QEvent::FocusIn) {
            QTimer::singleShot(0, this, SLOT(onEditFocusIn()));
        }
    } else if (watched == m_popup || watched == m_list) {
        /* 外部点击: Qt 的 popup 抓取会把点击送到弹窗内, 普通 QFrame 不像
         * QMenu 那样自己关闭, 这里按全局坐标判断并主动关闭. */
        if (event->type() == QEvent::MouseButtonPress) {
            QMouseEvent* me = static_cast<QMouseEvent*>(event);
            if (!m_popup->rect().contains(m_popup->mapFromGlobal(me->globalPos()))) {
                hidePopup();
                return true;
            }
        }
        /* 窗口失活(点到其它窗口): popup 不会自动消失. */
        if (event->type() == QEvent::WindowDeactivate) {
            hidePopup();
            return false;
        }
#if QT_VERSION >= 0x040000
        if (event->type() == QEvent::ApplicationDeactivate) {
            hidePopup();
            return false;
        }
#endif
        /* Qt::Popup 会抢走键盘焦点: 把按键转回输入框, 弹窗打开时仍可继续输入. */
        if (event->type() == QEvent::KeyPress) {
            QKeyEvent* ke = static_cast<QKeyEvent*>(event);
            const int key = ke->key();
            if (key == Qt::Key_Down) { moveListSelection(1); return true; }
            if (key == Qt::Key_Up) { moveListSelection(-1); return true; }
            if (key == Qt::Key_Escape) { hidePopup(); m_edit->setFocus(); return true; }
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                activateCurrentSuggestion();
                return true;
            }
            QApplication::sendEvent(m_edit, ke);
            return true;
        }
    } else if (watched == m_clearLabel) {
        if (event->type() == QEvent::MouseButtonPress) {
            onClearClicked();
            return true;
        }
    }
    return QFrame::eventFilter(watched, event);
}

void SearchLineEdit::onEditTextChanged(const QString& text) {
    if (m_edit->isPlaceholderVisible()) {
        return;
    }
    emit textChanged(text);
    bool hasText = !text.isEmpty();
#ifdef QT3_BUILD
    m_clearLabel->setShown(hasText);
#else
    m_clearLabel->setVisible(hasText);
#endif
    if (hasText) {
        showPopup();
    } else {
        hidePopup();
    }
}

void SearchLineEdit::onClearClicked() {
    m_edit->showBlurPlaceholder();
    m_clearLabel->hide();
    hidePopup();
    emit textChanged(QString());
    emit cleared();
}

void SearchLineEdit::onSuggestionClicked() {
    activateCurrentSuggestion();
}

void SearchLineEdit::onEditFocusIn()
{
    /* 刚隐藏过(焦点在弹窗与输入框间回弹): 不自动弹出, 断开乒乓循环. */
    if (nowMs() - m_lastHideMs < 250) return;
    if (!popupItems().isEmpty()) showPopup();
}

void SearchLineEdit::onEditFocusOutDeferred()
{
    if (!m_popup->isVisible()) return;
    /* 焦点进入弹窗(点击列表)不算离开. */
    if (m_popup->hasFocus() || m_list->hasFocus()) return;
    hidePopup();
}

void SearchLineEdit::activateCurrentSuggestion() {
    QString t = currentSuggestion();
    if (t.isEmpty()) {
        hidePopup();
        return;
    }
    if (t == historyClearItemText()) {
        clearHistory();
        return;
    }
    m_edit->setText(t);
    hidePopup();
    emit triggered(t);
}

void SearchLineEdit::moveListSelection(int delta) {
    int count = m_list->count();
    if (count <= 0) {
        return;
    }
#ifdef QT3_BUILD
    int cur = m_list->currentItem();
#else
    int cur = m_list->currentRow();
#endif
    int next;
    if (cur < 0) {
        next = (delta > 0) ? 0 : count - 1;
    } else {
        next = cur + delta;
        if (next < 0) next = count - 1;
        if (next >= count) next = 0;
    }
#ifdef QT3_BUILD
    m_list->setCurrentItem(next);
#else
    m_list->setCurrentRow(next);
#endif
}

QString SearchLineEdit::currentSuggestion() const {
#ifdef QT3_BUILD
    int index = m_list->currentItem();
    if (index < 0) {
        return QString();
    }
    return m_list->text(index);
#else
    QListWidgetItem* item = m_list->currentItem();
    if (!item) {
        return QString();
    }
    return item->text();
#endif
}

void SearchLineEdit::showPopup() {
    QStringList items = popupItems();
    const bool showClear = !m_history.isEmpty() && m_edit->actualText().isEmpty();
    if (showClear)
        items.append(historyClearItemText());
    if (items.isEmpty()) {
        hidePopup();
        return;
    }

    int rowHeight = m_list->fontMetrics().height() + 6;
    int count = items.count();
    int popupHeight = count * rowHeight + 6;
    if (popupHeight > 200) {
        popupHeight = 200;
    }
    if (popupHeight < rowHeight + 6) {
        popupHeight = rowHeight + 6;
    }

#ifdef QT3_BUILD
    m_list->clear();
    for (int i = 0; i < count; ++i) {
        m_list->insertItem(items[i], -1);
    }
    m_list->clearSelection();
    if (!m_edit->actualText().isEmpty())
        m_list->setCurrentItem(0);
#else
    m_list->clear();
    for (int i = 0; i < count; ++i) {
        m_list->addItem(new QListWidgetItem(items.at(i)));
    }
    m_list->clearSelection();
    if (!m_edit->actualText().isEmpty())
        m_list->setCurrentRow(0);
#endif

    QPoint g = m_edit->mapToGlobal(QPoint(0, m_edit->height() + 1));
    m_popup->setGeometry(g.x(), g.y(), m_edit->width(), popupHeight);
    m_popup->show();
    m_popup->raise();
}

QStringList SearchLineEdit::popupItems() const
{
    const QString raw = m_edit->actualText();
    const QString t = qToLower(raw);
    const bool empty = t.isEmpty();
    QStringList out;
    const int kMax = 10;
    if (!empty) {
        for (int i = 0; i < m_suggestions.size() && out.size() < kMax; ++i) {
            if (qIndexOf(qToLower(m_suggestions[i]), t) >= 0
                && !out.contains(m_suggestions[i]))
                out.append(m_suggestions[i]);
        }
    }
    for (int i = 0; i < m_history.size() && out.size() < kMax; ++i) {
        const QString& h = m_history[i];
        if ((empty || qIndexOf(qToLower(h), t) >= 0) && !out.contains(h))
            out.append(h);
    }
    if (empty) {
        for (int i = 0; i < m_suggestions.size() && out.size() < kMax; ++i) {
            if (!out.contains(m_suggestions[i]))
                out.append(m_suggestions[i]);
        }
    }
    return out;
}

void SearchLineEdit::hidePopup() {
    m_lastHideMs = nowMs();
    const bool hadFocus = m_popup->hasFocus() || m_list->hasFocus();
    m_popup->hide();
    /* 键盘交还输入框; 250ms 抑制窗口避免 FocusIn 立即又弹出. */
    if (hadFocus) m_edit->setFocus();
}

void SearchLineEdit::hideEvent(QHideEvent* event)
{
    hidePopup();
    QFrame::hideEvent(event);
}

#ifdef QT3_BUILD
#undef QP_BG
#undef QP_FG
#undef QP_TX
#else
#undef QP_BG
#undef QP_FG
#undef QP_TX
#endif