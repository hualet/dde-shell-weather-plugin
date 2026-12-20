// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldcitydb.h"

#include <QTest>
#include <QVariantList>
#include <QVariantMap>

namespace
{
QVariantMap
firstResult (const QString &query, const QString &languageTag)
{
  const QVariantList results = WorldCityDb::search (query, 8, languageTag);
  return results.isEmpty () ? QVariantMap () : results.constFirst ().toMap ();
}
} // namespace

class WorldCityDbTest : public QObject
{
  Q_OBJECT

private slots:
  void localizedSearch_data ();
  void localizedSearch ();
  void traditionalQueryMatches ();
  void fallbackIsReported ();
  void findByTag ();
};

void
WorldCityDbTest::localizedSearch_data ()
{
  QTest::addColumn<QString> ("query");
  QTest::addColumn<QString> ("language");
  QTest::addColumn<QString> ("expectedTag");
  QTest::addColumn<QString> ("expectedName");
  QTest::addColumn<QString> ("expectedDisplayName");

  QTest::newRow ("tokyo-zh-hans")
      << QStringLiteral ("tokyo") << QStringLiteral ("zh-Hans")
      << QStringLiteral ("geonames:1850147") << QStringLiteral ("东京")
      << QStringLiteral ("东京, 东京都, 日本");
  QTest::newRow ("london-zh-hans")
      << QStringLiteral ("london") << QStringLiteral ("zh-Hans")
      << QStringLiteral ("geonames:2643743") << QStringLiteral ("伦敦")
      << QStringLiteral ("伦敦, 英格兰, 英国");
  QTest::newRow ("london-zh-hant")
      << QStringLiteral ("london") << QStringLiteral ("zh-Hant")
      << QStringLiteral ("geonames:2643743") << QStringLiteral ("倫敦")
      << QStringLiteral ("倫敦, 英格蘭, 英國");
  QTest::newRow ("moscow-ru-query")
      << QStringLiteral ("Москва") << QStringLiteral ("zh-Hans")
      << QStringLiteral ("geonames:524901") << QStringLiteral ("莫斯科")
      << QStringLiteral ("莫斯科, 俄罗斯联邦");
  QTest::newRow ("seoul-ja")
      << QStringLiteral ("서울") << QStringLiteral ("ja")
      << QStringLiteral ("geonames:1835848")
      << QStringLiteral ("ソウル特別市")
      << QStringLiteral ("ソウル特別市, 韓国");
}

void
WorldCityDbTest::localizedSearch ()
{
  QFETCH (QString, query);
  QFETCH (QString, language);
  QFETCH (QString, expectedTag);
  QFETCH (QString, expectedName);
  QFETCH (QString, expectedDisplayName);

  const QVariantMap result = firstResult (query, language);
  QVERIFY (!result.isEmpty ());
  QCOMPARE (result.value (QStringLiteral ("tag")).toString (), expectedTag);
  QCOMPARE (result.value (QStringLiteral ("name")).toString (), expectedName);
  QCOMPARE (result.value (QStringLiteral ("shortName")).toString (),
            expectedName);
  QCOMPARE (result.value (QStringLiteral ("language")).toString (), language);
  QCOMPARE (result.value (QStringLiteral ("translationFallback")).toBool (),
            false);
  QCOMPARE (result.value (QStringLiteral ("displayName")).toString (),
            expectedDisplayName);
}

void
WorldCityDbTest::traditionalQueryMatches ()
{
  const QVariantMap result = firstResult (QStringLiteral ("倫敦"),
                                          QStringLiteral ("zh-Hans"));
  QCOMPARE (result.value (QStringLiteral ("tag")).toString (),
            QStringLiteral ("geonames:2643743"));
  QCOMPARE (result.value (QStringLiteral ("name")).toString (),
            QStringLiteral ("伦敦"));
}

void
WorldCityDbTest::fallbackIsReported ()
{
  const QVariantMap result
      = firstResult (QStringLiteral ("Vatukoula"), QStringLiteral ("bo"));
  QVERIFY (!result.isEmpty ());
  QCOMPARE (result.value (QStringLiteral ("translationFallback")).toBool (),
            true);
  QCOMPARE (result.value (QStringLiteral ("name")).toString (),
            QStringLiteral ("Vatukoula"));
  QCOMPARE (result.value (QStringLiteral ("language")).toString (),
            QStringLiteral ("bo"));
}

void
WorldCityDbTest::findByTag ()
{
  const QVariantMap localized = WorldCityDb::findByTag (
      QStringLiteral ("geonames:1850147"), QStringLiteral ("zh-Hans"));
  QVERIFY (!localized.isEmpty ());
  QCOMPARE (localized.value (QStringLiteral ("name")).toString (),
            QStringLiteral ("东京"));
  QVERIFY (WorldCityDb::findByTag (QStringLiteral ("geonames:1"),
                                   QStringLiteral ("zh-Hans"))
               .isEmpty ());
}

QTEST_MAIN (WorldCityDbTest)

#include "worldcitydb_test.moc"
