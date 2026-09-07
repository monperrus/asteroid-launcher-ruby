/*
 * Copyright (C) 2017 - Florent Revest <revestflo@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include <QDBusInterface>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDBusPendingCall>
#include <QDBusVariant>

#include "bluetoothagent.h"

#define AGENT_CAPABILITY        "DisplayYesNo"

// mce drops a blanking pause 60 s after the last request, and immediately when
// the requesting client leaves the bus. Renew well inside that.
static const int BLANKING_PAUSE_RENEW_MS = 30 * 1000;

BluetoothAgent::BluetoothAgent(QObject *parent) : QObject(parent)
{
    m_mceDbus = new QDBusInterface("com.nokia.mce", "/com/nokia/mce/request", "com.nokia.mce.request", QDBusConnection::systemBus());

    m_blankingPauseTimer = new QTimer(this);
    m_blankingPauseTimer->setInterval(BLANKING_PAUSE_RENEW_MS);
    connect(m_blankingPauseTimer, &QTimer::timeout, this, [this]() {
        m_mceDbus->asyncCall("req_display_blanking_pause");
    });
    QDBusConnection bus = QDBusConnection::systemBus();
    mPath = "/org/nemomobile/lipstick/agent";
    bus.registerObject(mPath, this, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllProperties);

    mWatcher = new QDBusServiceWatcher("org.bluez", bus);
    connect(mWatcher, SIGNAL(serviceRegistered(const QString&)), this, SLOT(serviceRegistered(const QString&)));
    connect(mWatcher, SIGNAL(serviceUnregistered(const QString&)), this, SLOT(serviceUnregistered(const QString&)));

    if(bus.interface()->isServiceRegistered("org.bluez").value())
        serviceRegistered("org.bluez");

    state = Idle;
    pinCode = "";
    passkey = 0;
}

BluetoothAgent::~BluetoothAgent()
{
    resumeBlanking();
}

void BluetoothAgent::serviceRegistered(const QString&)
{
    QDBusInterface agentManager("org.bluez", "/org/bluez", "org.bluez.AgentManager1", QDBusConnection::systemBus());
    agentManager.call("RegisterAgent", QVariant::fromValue(getPath()), AGENT_CAPABILITY);
    agentManager.asyncCall("RequestDefaultAgent", QVariant::fromValue(getPath()));
}

void BluetoothAgent::serviceUnregistered(const QString&)
{
    setWindowVisible(false);
    setState(Idle);
}

void BluetoothAgent::setTrusted(QDBusObjectPath path)
{
    QDBusInterface device("org.bluez", path.path(), "org.freedesktop.DBus.Properties", QDBusConnection::systemBus());
    device.asyncCall("Set", "org.bluez.Device1", "Trusted", true);
}

void BluetoothAgent::reject()
{
    QDBusMessage pendingErrorReply = m_latestMessage.createErrorReply("org.bluez.Error.Rejected", "Rejected");
    QDBusConnection::systemBus().send(pendingErrorReply);
}

QDBusObjectPath BluetoothAgent::getPath()
{
    return QDBusObjectPath(mPath);
}

BluetoothAgent::State BluetoothAgent::getState()
{
    return state;
}

void BluetoothAgent::setState(State s)
{
    if(state != s) {
        state = s;
        emit stateChanged();
    }
}

QString BluetoothAgent::getPinCode()
{
    return pinCode;
}

void BluetoothAgent::setPinCode(QString s)
{
    if(pinCode != s) {
        pinCode = s;
        emit pinCodeChanged();
    }
}

quint32 BluetoothAgent::getPasskey()
{
    return passkey;
}

void BluetoothAgent::setPasskey(quint32 pk)
{
    if(passkey != pk) {
        passkey = pk;
        emit passkeyChanged();
    }
}

bool BluetoothAgent::windowVisible() const
{
    return m_visible;
}

void BluetoothAgent::setWindowVisible(bool visible)
{
    if (visible == m_visible)
        return;

    m_visible = visible;
    if (visible) {
        // Keep the screen on and unlocked for the duration of the pairing
        m_mceDbus->asyncCall("req_tklock_mode_change", "unlocked");
        pauseBlanking();
    } else {
        resumeBlanking();
        m_mceDbus->asyncCall("req_tklock_mode_change", "locked");
    }
    emit windowVisibleChanged();
}

// Hold the display on for as long as the pairing dialog is up.
//
// This used to write two *persistent* mce settings -- inhibit_blank_mode=3 and
// tklock_blank_disable=1 -- and clear them again in the else branch above.
// That branch only runs if bluez calls Cancel()/Release() or the QML reaches
// Idle: a launcher killed or restarted while the dialog was up left the watch
// unable to blank its display at all, forever, across reboots, because mce
// saves those settings to /var/lib/mce/builtin-gconf.values. Measured on an
// affected Huawei Watch 2: the panel lit for 58% of the day, 42% of the
// battery -- more than an hour of GPS and heart-rate recording cost.
//
// A blanking pause is the scoped equivalent: mce expires it 60 s after the
// last request and drops it the moment this process leaves the bus, so the
// worst case is a display that stays on for one extra minute.
//
// mce refuses a blanking pause while the touchscreen lock is on, which is why
// this has to follow the tklock change above.
void BluetoothAgent::pauseBlanking()
{
    m_mceDbus->asyncCall("req_display_blanking_pause");
    m_blankingPauseTimer->start();
}

void BluetoothAgent::resumeBlanking()
{
    m_blankingPauseTimer->stop();
    m_mceDbus->asyncCall("req_display_cancel_blanking_pause");
}

void BluetoothAgent::userAccepts()
{
    QDBusMessage pendingReply = m_latestMessage.createReply();
    if(state == ReqPinCode)
        pendingReply << pinCode;
    else if(state == ReqPasskey)
        pendingReply << passkey;
    else if(state == ReqConfirmation)
        setTrusted(device);

    if(state == ReqPinCode || state == ReqPasskey || state == ReqConfirmation
        || state == ReqAuthorization || state == AuthService)
        QDBusConnection::systemBus().send(pendingReply);

    setState(Idle);
}

void BluetoothAgent::userCancels()
{
    reject();
    setState(Idle);
}

/* Exposed slots */
QString BluetoothAgent::RequestPinCode(QDBusObjectPath object, const QDBusMessage &message)
{
    device = object;
    setTrusted(device);
    setWindowVisible(true);
    setState(ReqPinCode);

    message.setDelayedReply(true);

    return "";
}

quint32 BluetoothAgent::RequestPasskey(QDBusObjectPath object, const QDBusMessage &message)
{
    device = object;
    setTrusted(device);
    setWindowVisible(true);
    setState(ReqPasskey);

    message.setDelayedReply(true);

    return 0;
}

void BluetoothAgent::DisplayPinCode(QDBusObjectPath object, QString pc)
{
    device = object;
    setPinCode(pc);
    setWindowVisible(true);
    setState(DispPinCode);
}

void BluetoothAgent::DisplayPasskey(QDBusObjectPath object, quint32 pk, quint16)
{
    device = object;
    setPasskey(pk);
    setWindowVisible(true);
    setState(DispPasskey);
}

void BluetoothAgent::RequestConfirmation(QDBusObjectPath object, quint32 pk, const QDBusMessage &message)
{
    device = object;
    setPasskey(pk);
    setWindowVisible(true);
    setState(ReqConfirmation);

    message.setDelayedReply(true);

    m_latestMessage = message;
}

void BluetoothAgent::RequestAuthorization(QDBusObjectPath object, const QDBusMessage &message)
{
    device = object;
    setWindowVisible(true);
    setState(ReqAuthorization);

    message.setDelayedReply(true);

    m_latestMessage = message;
}

void BluetoothAgent::AuthorizeService(QDBusObjectPath object, QString uuid, const QDBusMessage &message)
{
    device = object;
    setWindowVisible(true);
    setState(AuthService);
    setPinCode(uuid);

    message.setDelayedReply(true);

    m_latestMessage = message;
}

void BluetoothAgent::Cancel()
{
    setWindowVisible(false);
    setState(Idle);
}

void BluetoothAgent::Release()
{
    setWindowVisible(false);
    setState(Idle);
}

