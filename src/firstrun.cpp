/*
 * Copyright (C) 2017 Florent Revest <revestflo@gmail.com>
 * All rights reserved.
 *
 * You may use this file under the terms of BSD license as follows:
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above copyright
 *       notice, this list of conditions and the following disclaimer in the
 *       documentation and/or other materials provided with the distribution.
 *     * Neither the name of the author nor the
 *       names of its contributors may be used to endorse or promote products
 *       derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "firstrun.h"

#include <QDebug>
#include <QDBusPendingCall>
#include <QDBusVariant>

// mce drops a blanking pause 60 s after the last request, and immediately when
// the requesting client leaves the bus. Renew well inside that.
static const int BLANKING_PAUSE_RENEW_MS = 30 * 1000;

FirstRun::FirstRun()
{
    m_mceDbus = new QDBusInterface("com.nokia.mce", "/com/nokia/mce/request", "com.nokia.mce.request", QDBusConnection::systemBus());
    firstRunDone = new MDConfItem("/org/asteroidos/launcher/firstRunDone", this);

    m_blankingPauseTimer = new QTimer(this);
    m_blankingPauseTimer->setInterval(BLANKING_PAUSE_RENEW_MS);
    connect(m_blankingPauseTimer, &QTimer::timeout, this, [this]() {
        m_mceDbus->asyncCall("req_display_blanking_pause");
    });

    // Earlier versions kept the display on by writing two *persistent* mce
    // settings and cleared them only when the tutorial was finished. A
    // launcher killed anywhere in between left the watch unable to blank its
    // display at all -- forever, across reboots, because these are saved to
    // /var/lib/mce/builtin-gconf.values. Clear them once at startup so an
    // already-affected watch heals on upgrade; nothing here sets them now.
    m_mceDbus->asyncCall("set_config", QDBusObjectPath("/system/osso/dsm/display/inhibit_blank_mode").path(), QVariant::fromValue(QDBusVariant(0)));
    m_mceDbus->asyncCall("set_config", QDBusObjectPath("/system/osso/dsm/locks/tklock_blank_disable").path(), QVariant::fromValue(QDBusVariant(0)));
}

FirstRun::~FirstRun()
{
    resumeBlanking();
}

bool FirstRun::isFirstRun()
{
    return !firstRunDone->value(false).toBool();;
}

void FirstRun::startFirstRun()
{
    m_mceDbus->asyncCall("req_tklock_mode_change", "unlocked");
    pauseBlanking();
}

void FirstRun::stopFirstRun()
{
    resumeBlanking();
    m_mceDbus->asyncCall("req_tklock_mode_change", "locked");

    firstRunDone->set(true);
}

// mce refuses a blanking pause while the touchscreen lock is on, which is why
// this has to follow the tklock change above.
void FirstRun::pauseBlanking()
{
    m_mceDbus->asyncCall("req_display_blanking_pause");
    m_blankingPauseTimer->start();
}

void FirstRun::resumeBlanking()
{
    m_blankingPauseTimer->stop();
    m_mceDbus->asyncCall("req_display_cancel_blanking_pause");
}

