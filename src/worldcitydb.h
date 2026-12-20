// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

/**
 * @brief Built-in database of important and translated world cities.
 *
 * Data is generated from GeoNames (cities500 + alternateNamesV2) by
 * scripts/generate_world_cities.py.  Chinese domestic divisions are served
 * separately by ChinaCityDb.
 */
class WorldCityDb
{
public:
  static QVariantList search (const QString &query, int limit = 8,
                              const QString &languageTag = QString ());
  static QVariantMap findByTag (const QString &tag,
                                const QString &languageTag = QString ());

private:
  static QString normalizeLanguageTag (const QString &languageTag);
};
