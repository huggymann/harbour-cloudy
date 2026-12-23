// SPDX-License-Identifier: GPL-3.0-only
// Online or not, and whether the connection is mobile data (quality cap, Wi-Fi-only downloads).
#ifndef CLOUDY_NETWORK_H
#define CLOUDY_NETWORK_H

#include <QObject>

class QNetworkConfigurationManager;

class Network : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool online READ online NOTIFY changed)
    Q_PROPERTY(bool mobile READ mobile NOTIFY changed)
public:
    explicit Network(QObject *parent = nullptr);

    bool online() const { return m_online; }
    bool mobile() const { return m_mobile; }

signals:
    void changed();

private slots:
    void update();

private:
    QNetworkConfigurationManager *m_manager;
    bool m_online = true;
    bool m_mobile = false;
};

#endif
