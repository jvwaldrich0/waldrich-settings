// SPDX-License-Identifier: MIT
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <qqmlintegration.h>

// BlueZ's GetManagedObjects reply: object path -> interface -> properties.
using BluezInterfaces = QMap<QString, QVariantMap>;
using BluezObjects = QMap<QDBusObjectPath, BluezInterfaces>;

// Bluetooth, from BlueZ: on and off, visible or not, the paired devices with their battery, and pairing a new one.
// From Waldrich Island, without what its panel shows.
class Bluetooth : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")

    // Paired devices, the connected ones first: [{path, name, icon, battery (-1 when unknown), connected, busy (on
    // its way in or out), failed (the last try didn't work)}]
    Q_PROPERTY(QVariantList paired READ paired NOTIFY pairedChanged)
    // Whether this computer has Bluetooth, and whether it's switched on.
    Q_PROPERTY(bool known READ known NOTIFY pairedChanged) // BlueZ was asked
    Q_PROPERTY(bool available READ available NOTIFY pairedChanged)
    Q_PROPERTY(bool powered READ powered NOTIFY pairedChanged)
    // Whether other devices can find this computer, and the name they see.
    Q_PROPERTY(bool discoverable READ discoverable NOTIFY pairedChanged)
    Q_PROPERTY(QString hostName READ hostName NOTIFY pairedChanged)
    // Looking for devices around. Only our own search: others may be searching too.
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    // Devices found by the search and not paired, in the order they turned up: the same as the paired ones.
    Q_PROPERTY(QVariantList nearby READ nearby NOTIFY nearbyChanged)
    // What pairing needs from the user, or empty: {path, name, kind, code}. The kind is confirm (is it
    // the same code on both?), show (type this code on the device), pin (letters and digits) or passkey (digits).
    Q_PROPERTY(QVariantMap prompt READ prompt NOTIFY promptChanged)

public:
    explicit Bluetooth(QObject *parent = nullptr);
    ~Bluetooth() override;
    // Only while the page is open.
    void watch(bool on);

    // {name, icon, connected, battery (-1 when unknown)} from org.bluez.Device1 and Battery1 properties.
    static QVariantMap describe(const QVariantMap &device, const QVariantMap &battery, bool connected);
    // The paired devices among BlueZ's objects, the connected ones first and then by name.
    static QVariantList pairedDevices(const BluezObjects &objects);

    QVariantList paired() const { return m_shown; }
    bool available() const { return !m_adapters.isEmpty(); }
    bool known() const { return m_known; }
    bool powered() const { return m_powered; }
    // The found devices among BlueZ's objects that aren't paired and have a name. Without one there is
    // only an address, which tells nobody what it is.
    static QVariantList nearbyDevices(const BluezObjects &objects, const QSet<QString> &heard);
    bool discoverable() const { return m_discoverable; }
    QString hostName() const { return m_hostName; }
    bool scanning() const { return m_scanTimer.isActive(); }
    QVariantList nearby() const { return m_shownNearby; }
    QVariantMap prompt() const { return m_prompt; }
    // Searches for half a minute: it takes radio time from the sound of connected headphones.
    Q_INVOKABLE void scan();
    Q_INVOKABLE void stopScan();
    // Pairs a found device, trusts it, so it can come back on its own, and connects it.
    Q_INVOKABLE void pairDevice(const QString &path);
    Q_INVOKABLE void cancelPairing();
    // Answers the prompt; the text is the PIN or passkey it asked for.
    Q_INVOKABLE void answer(bool yes, const QString &text = QString());
    // Unpairs a device.
    Q_INVOKABLE void forget(const QString &path);
    // BlueZ switches it off again after three minutes.
    Q_INVOKABLE void setDiscoverable(bool on);
    // Connects a paired device, or disconnects it.
    Q_INVOKABLE void toggle(const QString &path);
    Q_INVOKABLE void setPowered(bool on);
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void failed(const QString &text);
    void pairedChanged();
    void scanningChanged();
    void nearbyChanged();
    void promptChanged();

private Q_SLOTS:
    void onPropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &invalidated, const QDBusMessage &message);

    void onObjectsChanged();

private:
    void show();
    void connectDevice(const QString &path);
    void setAdapters(const QString &property, bool on);
    void ask(const QVariantMap &prompt, const QDBusMessage &request);
    void endPairing();
    friend class PairingAgent;
    // As BlueZ gives them, and with busy and failed.
    QVariantList m_paired, m_shown;
    QStringList m_adapters;
    bool m_powered = false, m_discoverable = false, m_watching = false, m_known = false;
    QString m_hostName;
    QVariantList m_nearby, m_shownNearby;
    // Devices this search has heard: BlueZ also remembers some that are long gone.
    QSet<QString> m_heard;
    QStringList m_order;
    QTimer m_scanTimer, m_refreshTimer;
    // The device being paired, and BlueZ's question waiting for an answer.
    QString m_pairing;
    QVariantMap m_prompt;
    QDBusMessage m_request;
    QObject *m_agent = nullptr;
    QSet<QString> m_busy, m_failed;
};

// Answers BlueZ's questions while we pair a device. BlueZ uses it only for pairings we start;
// Plasma's stays in charge of the ones that come from outside.
class PairingAgent : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    PairingAgent(QObject *parent, Bluetooth *watcher) : QDBusAbstractAdaptor(parent), m_watcher(watcher) {}

public Q_SLOTS:
    void Release();
    void Cancel();
    QString RequestPinCode(const QDBusObjectPath &device, const QDBusMessage &message);
    uint RequestPasskey(const QDBusObjectPath &device, const QDBusMessage &message);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &code, const QDBusMessage &message);
    void DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort entered, const QDBusMessage &message);
    void RequestConfirmation(const QDBusObjectPath &device, uint passkey, const QDBusMessage &message);
    void RequestAuthorization(const QDBusObjectPath &device, const QDBusMessage &message);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid, const QDBusMessage &message);

private:
    // Refuses questions about any device but the one being paired.
    bool ours(const QDBusObjectPath &device, const QDBusMessage &message) const;
    void ask(const QString &kind, const QString &code, const QDBusMessage &message);
    Bluetooth *m_watcher;
};
