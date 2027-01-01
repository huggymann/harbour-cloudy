// SPDX-License-Identifier: GPL-3.0-only
#include "network.h"

#include <QNetworkConfiguration>
#include <QNetworkConfigurationManager>

Network::Network(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkConfigurationManager(this))
{
    connect(m_manager, &QNetworkConfigurationManager::onlineStateChanged, this, &Network::update);
    connect(m_manager, &QNetworkConfigurationManager::configurationChanged, this, &Network::update);
    connect(m_manager, &QNetworkConfigurationManager::configurationAdded, this, &Network::update);
    connect(m_manager, &QNetworkConfigurationManager::configurationRemoved, this, &Network::update);
    update();
}

void Network::update()
{
    bool wifi = false;
    bool other = false;
    const auto active = m_manager->allConfigurations(QNetworkConfiguration::Active);
    for (const QNetworkConfiguration &c : active) {
        const auto type = c.bearerTypeFamily();
        if (type == QNetworkConfiguration::BearerWLAN || type == QNetworkConfiguration::BearerEthernet)
            wifi = true;
        else
            other = true; // 2G to 4G, and what this Qt doesn't know, such as 5G
    }
    const bool online = m_manager->isOnline();
    // Wi-Fi wins when both are up: Sailfish routes through Wi-Fi then.
    const bool mobile = online && other && !wifi;
    if (online != m_online || mobile != m_mobile) {
        m_online = online;
        m_mobile = mobile;
        emit changed();
    }
}
