// SPDX-License-Identifier: GPL-3.0-only
#ifndef CLOUDY_FAKE_SECRETSTORE_H
#define CLOUDY_FAKE_SECRETSTORE_H

#include <QMap>

#include "secretstore.h"

namespace FakeSecrets {
extern QMap<QString, QByteArray> stored;
}

#endif
