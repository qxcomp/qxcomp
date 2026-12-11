#ifndef LIMELOADINGMANAGER_H
#define LIMELOADINGMANAGER_H

#include "qlcompat34.h"
#ifdef QT3_BUILD
#include <qobject.h>
#include <qtimer.h>
#include <qdatetime.h>
#else
#include <QObject>
#include <QTimer>
#include <QTime>
#endif

#include <vector>

class QWidget;
class LimeLoadingBar;

/* 全局“请求进行中”活动条管理器:
 * begin()/end() 计数 + 200ms 延迟显示; 已注册目标(宿主+边)同步显隐。
 * 应用层只需注册位置并成对调用 begin/end, 不必各自维护定时器/状态。 */
class LimeLoadingManager : public QObject {
    Q_OBJECT
public:
    static LimeLoadingManager* instance();

    /* edges = LimeLoadingBar::Top | Bottom */
    void addTarget(QWidget* host, int edges);

    /* label: 请求描述; url: 可选, 追加到 tooltip。返回 token 供 end 成对使用。 */
    int  begin(const QString& label, const QString& url = QString());
    void end(int token);
    void setItemUrl(int token, const QString& url);
    int  pending() const { return (int)m_items.size(); }

private slots:
    void onDelayTimeout();
    void onTipRefresh();
    void onBarDestroyed(QObject* obj);

private:
    LimeLoadingManager();
    ~LimeLoadingManager();

    struct Item {
        int id;
        QString label;
        QString url;
        QTime start;
    };
    void updateTooltips();

    std::vector<LimeLoadingBar*> m_bars;
    std::vector<Item> m_items;
    int m_nextId;
    bool m_active;
    QTimer* m_delay;
    QTimer* m_tipRefresh;
};

#endif
