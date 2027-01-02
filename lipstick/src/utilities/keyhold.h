#ifndef KEYHOLD_H
#define KEYHOLD_H

#include <QObject>
#include <QTimer>

/*!
 * An event filter that tells when a key has been held down for a while. The key
 * events still go to their receiver: an application sees every press and release.
 */
class KeyHold : public QObject
{
    Q_OBJECT

public:
    KeyHold(int key, int holdMs, QObject *parent = nullptr);

signals:
    //! Once per press, while the key is still down.
    void held();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    int m_key;
    QTimer m_timer;
};

#endif // KEYHOLD_H
