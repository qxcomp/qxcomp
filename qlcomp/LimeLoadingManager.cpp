#include "LimeLoadingManager.h"
#include "LimeLoadingBar.h"
#include <qwidget.h>

LimeLoadingManager* LimeLoadingManager::instance()
{
    static LimeLoadingManager* s_instance = 0;
    if (s_instance == 0)
        s_instance = new LimeLoadingManager();
    return s_instance;
}

LimeLoadingManager::LimeLoadingManager()
    : QObject(0), m_nextId(0), m_active(false)
{
    m_delay = new QTimer(this);
#ifdef QT3_BUILD
    m_delay->start(200, true);
    m_delay->stop();
#else
    m_delay->setSingleShot(true);
    m_delay->setInterval(200);
#endif
    connect(m_delay, SIGNAL(timeout()), this, SLOT(onDelayTimeout()));

    m_tipRefresh = new QTimer(this);
#ifndef QT3_BUILD
    m_tipRefresh->setInterval(500);
#endif
    connect(m_tipRefresh, SIGNAL(timeout()), this, SLOT(onTipRefresh()));
}

LimeLoadingManager::~LimeLoadingManager()
{
}

void LimeLoadingManager::addTarget(QWidget* host, int edges)
{
    if (!host) return;
    if (edges & LimeLoadingBar::Top) {
        LimeLoadingBar* bar = new LimeLoadingBar(host, LimeLoadingBar::Top);
        connect(bar, SIGNAL(destroyed(QObject*)),
                this, SLOT(onBarDestroyed(QObject*)));
        if (m_active) bar->setBusy(true);
        m_bars.push_back(bar);
    }
    if (edges & LimeLoadingBar::Bottom) {
        LimeLoadingBar* bar = new LimeLoadingBar(host, LimeLoadingBar::Bottom);
        connect(bar, SIGNAL(destroyed(QObject*)),
                this, SLOT(onBarDestroyed(QObject*)));
        if (m_active) bar->setBusy(true);
        m_bars.push_back(bar);
    }
    if (m_active) updateTooltips();
}

void LimeLoadingManager::onBarDestroyed(QObject* obj)
{
    for (std::vector<LimeLoadingBar*>::iterator it = m_bars.begin();
         it != m_bars.end(); ++it) {
        if ((QObject*)(*it) == obj) {
            m_bars.erase(it);
            break;
        }
    }
}

int LimeLoadingManager::begin(const QString& label, const QString& url)
{
    Item it;
    it.id = ++m_nextId;
    it.label = label;
    it.url = url;
    it.start.start();
    m_items.push_back(it);
    if (!m_active && !m_delay->isActive()) {
#ifdef QT3_BUILD
        m_delay->start(200, true);
#else
        m_delay->start(200);
#endif
    }
    if (m_active) updateTooltips();
    return it.id;
}

void LimeLoadingManager::end(int token)
{
    for (std::vector<Item>::iterator it = m_items.begin();
         it != m_items.end(); ++it) {
        if (it->id == token) { m_items.erase(it); break; }
    }
    if (m_items.empty()) {
        if (m_delay->isActive()) m_delay->stop();
        if (m_tipRefresh->isActive()) m_tipRefresh->stop();
        if (m_active) {
            m_active = false;
            for (size_t i = 0; i < m_bars.size(); ++i) {
                m_bars[i]->setBusy(false);
                m_bars[i]->setDetailText(QString());
            }
        }
    } else if (m_active) {
        updateTooltips();
    }
}

void LimeLoadingManager::setItemUrl(int token, const QString& url)
{
    for (std::vector<Item>::iterator it = m_items.begin();
         it != m_items.end(); ++it) {
        if (it->id == token) { it->url = url; break; }
    }
    if (m_active) updateTooltips();
}

void LimeLoadingManager::onDelayTimeout()
{
    if (m_items.empty()) return;
    m_active = true;
    for (size_t i = 0; i < m_bars.size(); ++i)
        m_bars[i]->setBusy(true);
#ifdef QT3_BUILD
    m_tipRefresh->start(500);
#else
    m_tipRefresh->start(500);
#endif
    updateTooltips();
}

void LimeLoadingManager::onTipRefresh()
{
    if (m_active) updateTooltips();
}

void LimeLoadingManager::updateTooltips()
{
    if (m_items.empty()) return;
    QString text = QString::fromUtf8("网络请求中（%1）")
                       .arg((int)m_items.size());
    const int maxShow = 5;
    for (int i = 0; i < (int)m_items.size(); ++i) {
        if (i >= maxShow) {
            text += QString::fromUtf8("\n· 等 %1 项")
                        .arg((int)m_items.size() - maxShow);
            break;
        }
        const Item& it = m_items[i];
        text += QString::fromUtf8("\n· ") + it.label;
        const double sec = it.start.elapsed() / 1000.0;
        text += QString::fromUtf8("  %1s").arg(QString::number(sec, 'f', 1));
        if (!it.url.isEmpty())
            text += QString::fromUtf8("\n  ") + it.url;
    }
    for (size_t i = 0; i < m_bars.size(); ++i)
        m_bars[i]->setDetailText(text);
}
