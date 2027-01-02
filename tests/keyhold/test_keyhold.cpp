#include "keyhold.h"
#include <QKeyEvent>
#include <QSignalSpy>
#include <QTest>

static const int HOLD_MS = 200;

class Receiver : public QObject
{
public:
    int keyEvents = 0;
    bool event(QEvent *e) override
    {
        if (e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease)
            keyEvents++;
        return QObject::event(e);
    }
};

class TestKeyHold : public QObject
{
    Q_OBJECT

    Receiver *receiver;
    KeyHold *hold;
    QSignalSpy *spy;

    void send(QEvent::Type type, int key = Qt::Key_Open, bool repeat = false)
    {
        QKeyEvent e(type, key, Qt::NoModifier, QString(), repeat);
        QCoreApplication::sendEvent(receiver, &e);
    }

private slots:
    void init()
    {
        receiver = new Receiver;
        hold = new KeyHold(Qt::Key_Open, HOLD_MS, receiver);
        receiver->installEventFilter(hold);
        spy = new QSignalSpy(hold, &KeyHold::held);
    }

    void cleanup()
    {
        delete spy;
        delete receiver;
    }

    void shortPressDoesNothing()
    {
        send(QEvent::KeyPress);
        QTest::qWait(HOLD_MS / 4);
        send(QEvent::KeyRelease);
        QTest::qWait(HOLD_MS * 2);
        QCOMPARE(spy->count(), 0);
    }

    void longPressTellsOnceBeforeTheRelease()
    {
        send(QEvent::KeyPress);
        QTest::qWait(HOLD_MS * 3);
        QCOMPARE(spy->count(), 1);
        send(QEvent::KeyRelease);
        QTest::qWait(HOLD_MS * 2);
        QCOMPARE(spy->count(), 1);
    }

    void autoRepeatNeitherRestartsNorStopsTheHold()
    {
        send(QEvent::KeyPress);
        for (int i = 0; i < 12; i++) {
            QTest::qWait(HOLD_MS / 4);
            send(QEvent::KeyRelease, Qt::Key_Open, true);
            send(QEvent::KeyPress, Qt::Key_Open, true);
        }
        QCOMPARE(spy->count(), 1);
    }

    void twoShortPressesDoNotAddUp()
    {
        for (int i = 0; i < 4; i++) {
            send(QEvent::KeyPress);
            QTest::qWait(HOLD_MS / 4);
            send(QEvent::KeyRelease);
        }
        QTest::qWait(HOLD_MS * 2);
        QCOMPARE(spy->count(), 0);
    }

    void otherKeyDoesNothing()
    {
        send(QEvent::KeyPress, Qt::Key_PowerOff);
        QTest::qWait(HOLD_MS * 3);
        QCOMPARE(spy->count(), 0);
    }

    void theReceiverStillGetsTheKey()
    {
        send(QEvent::KeyPress);
        send(QEvent::KeyRelease);
        QCOMPARE(receiver->keyEvents, 2);
    }
};

QTEST_GUILESS_MAIN(TestKeyHold)
#include "test_keyhold.moc"
