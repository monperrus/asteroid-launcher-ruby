#include "keyhold.h"
#include <QKeyEvent>

KeyHold::KeyHold(int key, int holdMs, QObject *parent)
    : QObject(parent)
    , m_key(key)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(holdMs);
    connect(&m_timer, &QTimer::timeout, this, &KeyHold::held);
}

bool KeyHold::eventFilter(QObject *, QEvent *event)
{
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == m_key && !ke->isAutoRepeat()) {
            if (event->type() == QEvent::KeyPress)
                m_timer.start();
            else
                m_timer.stop();
        }
    }
    return false;
}
