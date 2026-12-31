// SPDX-License-Identifier: MIT
#pragma once

#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QImage>
#include <QVariantList>
#include <QVariantMap>
#include <functional>
#include <qqmlintegration.h>

// A connection's settings, and NetworkManager's objects: path -> interface -> properties.
using NmSettings = QMap<QString, QVariantMap>;
using NmObjects = QMap<QDBusObjectPath, NmSettings>;

// Wi-Fi and network cables, from NetworkManager: what there is, what's connected, and connecting,
// disconnecting, forgetting and sharing them. From Waldrich Island, without its VPNs.
// A password is only ever in memory, on its way between NetworkManager and the window.
class Network : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")

    // NetworkManager is running.
    Q_PROPERTY(bool available READ available NOTIFY changed)
    // This computer has a Wi-Fi adapter; it's on; a switch or key on the computer keeps it off.
    Q_PROPERTY(bool hasWifi READ hasWifi NOTIFY changed)
    Q_PROPERTY(bool wifiOn READ wifiOn NOTIFY changed)
    Q_PROPERTY(bool wifiBlocked READ wifiBlocked NOTIFY changed)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    // The networks, the connected one first, then the saved ones, then by signal: [{name, strength (0-100, -1 out
    // of reach), security ("open", "password" or "other", which needs Plasma's own settings), minimum (of
    // the password), known, connected, busy, failed, address}]
    Q_PROPERTY(QVariantList wifi READ wifi NOTIFY changed)
    // The network ports: [{path, name, plugged, connected, busy, failed, speed (Mb/s), address}]
    Q_PROPERTY(QVariantList wired READ wired NOTIFY changed)
    // The way out to the internet: "wifi", "wired" or "" for neither.
    Q_PROPERTY(QString way READ way NOTIFY changed)
    // What NetworkManager found on trying it: "full", "limited", "portal" (a sign-in page) or "".
    Q_PROPERTY(QString internet READ internet NOTIFY changed)
    // The network whose password is wanted: {name, minimum, wrong (the last one didn't work)}, or empty.
    Q_PROPERTY(QVariantMap prompt READ prompt NOTIFY promptChanged)
    // The network that is being shared, while its sheet is open: {name, password, picture (counts up), plain
    // (it has no password)}, or empty. "waiting" while NetworkManager is asked for it.
    Q_PROPERTY(QVariantMap shared READ shared NOTIFY sharedChanged)

public:
    explicit Network(QObject *parent = nullptr);
    // Only while the page is open.
    void watch(bool on);

    // From an access point's Flags, WpaFlags and RsnFlags: how one gets in, and with what kind of key.
    static QString security(uint flags, uint wpa, uint rsn);
    static QString keyType(uint wpa, uint rsn);
    // What a phone reads from the QR code.
    static QString shareText(const QString &name, const QString &kind, const QString &password, bool hidden);

    bool available() const { return m_available; }
    bool hasWifi() const { return !m_wifiDevice.isEmpty(); }
    bool wifiOn() const { return m_wifiOn; }
    bool wifiBlocked() const { return m_wifiBlocked; }
    bool scanning() const { return m_scanTimer.isActive(); }
    QVariantList wifi() const { return m_wifi; }
    QVariantList wired() const { return m_wired; }
    QString way() const { return m_way; }
    QString internet() const { return m_internet; }
    QVariantMap prompt() const { return m_prompt; }
    QVariantMap shared() const { return m_shared; }
    const QImage &code() const { return m_code; }

    Q_INVOKABLE void setWifiOn(bool on);
    Q_INVOKABLE void scan();
    // Connects to a network, asking for its password first if it needs one, or disconnects from it.
    Q_INVOKABLE void toggleWifi(const QString &name);
    // Answers the prompt.
    Q_INVOKABLE void join(const QString &password);
    Q_INVOKABLE void cancelPrompt();
    Q_INVOKABLE void forgetWifi(const QString &name);
    Q_INVOKABLE void toggleWired(const QString &path);
    // Gets the password of a saved network; the system asks first when it isn't this user's own.
    Q_INVOKABLE void share(const QString &name);
    Q_INVOKABLE void endShare();
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void changed();
    void scanningChanged();
    void promptChanged();
    void sharedChanged();
    void failed(const QString &text);
    // A network with a kind of key that isn't here: the module of Plasma has it.
    void needsMore();

private Q_SLOTS:
    void onPropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &invalidated, const QDBusMessage &message);
    void onObjectsChanged();
    void onDeviceState(uint now, uint before, uint reason, const QDBusMessage &message);
    void onSettingsUpdated(const QDBusMessage &message);

private:
    struct Saved {
        QString id, type, key;
        QByteArray ssid;
        bool hidden = false;
        qulonglong used = 0;
    };
    struct Point {
        QByteArray ssid;
        QString path, security, key;
        int strength = -1;
    };
    // Something we asked to connect: its active connection, once there is one, and the settings
    // made for it, which go away again if it doesn't work.
    struct Attempt {
        QString active, made;
    };
    void read(const NmObjects &objects);
    void readSaved(const QString &path);
    void show();
    void call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments,
              std::function<void(const QDBusMessage &)> done = {});
    void activate(const QString &key, const QString &connection, const QString &device, const QString &point);
    void deactivate(const QString &active);
    void started(const QString &key, const QDBusMessage &reply, bool made);
    void ended(const QString &key, bool failed);
    void ask(const QString &name, bool wrong);
    QString savedFor(const QString &name) const; // the one in use, or the last one used
    void endScan();

    NmObjects m_objects;
    // Saved connections, by path. NetworkManager's object list has their paths alone.
    QMap<QString, Saved> m_saved;
    QSet<QString> m_reading;
    // The networks in reach, by name; the strongest access point of each.
    QMap<QString, Point> m_points;
    // Active connections, by saved connection's path.
    QMap<QString, QString> m_active;
    QString m_wifiDevice;
    bool m_available = false, m_wifiOn = false, m_wifiBlocked = false;
    QVariantList m_wifi, m_wired;
    QString m_way, m_internet;
    QVariantMap m_prompt, m_shared;
    QImage m_code;
    int m_codes = 0;
    bool m_watching = false;
    // By network name or port.
    QMap<QString, Attempt> m_attempts;
    QSet<QString> m_failed;
    QTimer m_scanTimer, m_refreshTimer, m_signalTimer;
    qlonglong m_lastScan = 0;
};
