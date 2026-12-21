// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chinacitydb.h"

#include <QSet>
#include <QTest>
#include <QVariantList>
#include <QVariantMap>

class ChinaCityDbTest : public QObject
{
  Q_OBJECT

private slots:
  void districtLevelYongzhouEntriesAreSearchable_data ();
  void districtLevelYongzhouEntriesAreSearchable ();
  void duplicateDistrictNamesRemainSearchable ();
  void currentAdministrativeDivisionNames_data ();
  void currentAdministrativeDivisionNames ();
  void traditionalChineseNames ();
  void findByTag ();
  void abolishedDivisionNamesAreNotSuggested ();
};

void
ChinaCityDbTest::districtLevelYongzhouEntriesAreSearchable_data ()
{
  QTest::addColumn<QString> ("query");
  QTest::addColumn<QString> ("expectedName");
  QTest::addColumn<QString> ("expectedDisplayName");

  QTest::newRow ("lingling")
      << QStringLiteral ("零陵") << QStringLiteral ("零陵区")
      << QStringLiteral ("零陵区, 永州市, 湖南省");
  QTest::newRow ("lengshuitan")
      << QStringLiteral ("冷水滩") << QStringLiteral ("冷水滩区")
      << QStringLiteral ("冷水滩区, 永州市, 湖南省");
}

void
ChinaCityDbTest::districtLevelYongzhouEntriesAreSearchable ()
{
  QFETCH (QString, query);
  QFETCH (QString, expectedName);
  QFETCH (QString, expectedDisplayName);

  const QVariantList results = ChinaCityDb::search (query, 8);

  for (const QVariant &resultValue : results)
    {
      const QVariantMap result = resultValue.toMap ();
      if (result.value (QStringLiteral ("shortName")).toString ()
          != expectedName)
        {
          continue;
        }

      QCOMPARE (result.value (QStringLiteral ("displayName")).toString (),
                expectedDisplayName);
      QVERIFY (result.value (QStringLiteral ("tag"))
                   .toString ()
                   .startsWith (QStringLiteral ("cn:")));
      QVERIFY (result.value (QStringLiteral ("latitude")).toDouble () != 0.0);
      QVERIFY (result.value (QStringLiteral ("longitude")).toDouble () != 0.0);
      return;
    }

  QFAIL (
      qPrintable (QStringLiteral ("Missing expected result for query '%1': %2")
                      .arg (query, expectedName)));
}

void
ChinaCityDbTest::duplicateDistrictNamesRemainSearchable ()
{
  const QVariantList results
      = ChinaCityDb::search (QStringLiteral ("长安区"), 8);

  QSet<QString> matches;
  for (const QVariant &resultValue : results)
    {
      const QVariantMap result = resultValue.toMap ();
      if (result.value (QStringLiteral ("shortName")).toString ()
          == QStringLiteral ("长安区"))
        {
          matches.insert (
              result.value (QStringLiteral ("displayName")).toString ());
        }
    }

  QVERIFY (matches.contains (QStringLiteral ("长安区, 西安市, 陕西省")));
  QVERIFY (matches.contains (QStringLiteral ("长安区, 石家庄市, 河北省")));
}

void
ChinaCityDbTest::currentAdministrativeDivisionNames_data ()
{
  QTest::addColumn<QString> ("query");
  QTest::addColumn<QString> ("expectedName");
  QTest::addColumn<QString> ("expectedDisplayName");

  for (const char *query : { "qinglongmanzuzizhixian", "qlmzzzx" })
    QTest::newRow (query) << QString::fromLatin1 (query)
                          << QStringLiteral ("青龙满族自治县")
                          << QStringLiteral (
                                 "青龙满族自治县, 秦皇岛市, 河北省");
  QTest::newRow ("kenli") << QStringLiteral ("垦利")
                          << QStringLiteral ("垦利区")
                          << QStringLiteral ("垦利区, 东营市, 山东省");
  QTest::newRow ("kenli-pinyin")
      << QStringLiteral ("kenli") << QStringLiteral ("垦利区")
      << QStringLiteral ("垦利区, 东营市, 山东省");
  QTest::newRow ("wendeng")
      << QStringLiteral ("文登") << QStringLiteral ("文登区")
      << QStringLiteral ("文登区, 威海市, 山东省");
  QTest::newRow ("penglai")
      << QStringLiteral ("蓬莱") << QStringLiteral ("蓬莱区")
      << QStringLiteral ("蓬莱区, 烟台市, 山东省");
  QTest::newRow ("municipality-district")
      << QStringLiteral ("渝中") << QStringLiteral ("渝中区")
      << QStringLiteral ("渝中区, 重庆市");
  QTest::newRow ("taiwan") << QStringLiteral ("台北")
                           << QStringLiteral ("台北市")
                           << QStringLiteral ("台北市, 台湾省");
}

void
ChinaCityDbTest::currentAdministrativeDivisionNames ()
{
  QFETCH (QString, query);
  QFETCH (QString, expectedName);
  QFETCH (QString, expectedDisplayName);

  const QVariantList results = ChinaCityDb::search (query, 8);

  for (const QVariant &resultValue : results)
    {
      const QVariantMap result = resultValue.toMap ();
      if (result.value (QStringLiteral ("shortName")).toString ()
          != expectedName)
        {
          continue;
        }

      QCOMPARE (result.value (QStringLiteral ("displayName")).toString (),
                expectedDisplayName);
      QVERIFY (result.value (QStringLiteral ("latitude")).toDouble () != 0.0);
      QVERIFY (result.value (QStringLiteral ("longitude")).toDouble () != 0.0);
      return;
    }

  QFAIL (
      qPrintable (QStringLiteral ("Missing expected result for query '%1': %2")
                      .arg (query, expectedName)));
}

void
ChinaCityDbTest::traditionalChineseNames ()
{
  const QVariantList results
      = ChinaCityDb::search (QStringLiteral ("垦利"), 8,
                             QStringLiteral ("zh-Hant"));
  bool found = false;
  for (const QVariant &value : results)
    {
      const QVariantMap result = value.toMap ();
      if (result.value (QStringLiteral ("tag")).toString ()
          != QStringLiteral ("cn:370505"))
        {
          continue;
        }
      QCOMPARE (result.value (QStringLiteral ("name")).toString (),
                QStringLiteral ("墾利區"));
      QCOMPARE (result.value (QStringLiteral ("displayName")).toString (),
                QStringLiteral ("墾利區, 東營市, 山東省"));
      QCOMPARE (result.value (QStringLiteral ("country")).toString (),
                QStringLiteral ("中國"));
      found = true;
    }
  QVERIFY (found);
}

void
ChinaCityDbTest::findByTag ()
{
  const QVariantMap simplified
      = ChinaCityDb::findByTag (QStringLiteral ("cn:370505"),
                                QStringLiteral ("zh-Hans"));
  QCOMPARE (simplified.value (QStringLiteral ("shortName")).toString (),
            QStringLiteral ("垦利区"));
  const QVariantMap traditional
      = ChinaCityDb::findByTag (QStringLiteral ("cn:370505"),
                                QStringLiteral ("zh-Hant"));
  QCOMPARE (traditional.value (QStringLiteral ("shortName")).toString (),
            QStringLiteral ("墾利區"));
  QVERIFY (ChinaCityDb::findByTag (QStringLiteral ("cn:0")).isEmpty ());
}

void
ChinaCityDbTest::abolishedDivisionNamesAreNotSuggested ()
{
  const QStringList obsoleteNames = {
    QStringLiteral ("垦利县"),
    QStringLiteral ("文登市"),
    QStringLiteral ("长岛县"),
    QStringLiteral ("蓬莱市"),
  };
  const QStringList queries = {
    QStringLiteral ("垦利"),   QStringLiteral ("文登"),
    QStringLiteral ("长岛"),   QStringLiteral ("蓬莱"),
    QStringLiteral ("垦利县"), QStringLiteral ("文登市"),
    QStringLiteral ("长岛县"), QStringLiteral ("蓬莱市"),
  };

  for (const QString &query : queries)
    {
      const QVariantList results = ChinaCityDb::search (query, 8);
      for (const QVariant &resultValue : results)
        {
          const QString shortName = resultValue.toMap ()
                                        .value (QStringLiteral ("shortName"))
                                        .toString ();
          QVERIFY2 (!obsoleteNames.contains (shortName),
                    qPrintable (QStringLiteral ("Obsolete division '%1' "
                                                "returned for query '%2'")
                                    .arg (shortName, query)));
        }
    }

  // 长岛县 was abolished and merged into 蓬莱区; 长岛 must not resolve to an
  // obsolete county entry.
  QVERIFY (ChinaCityDb::search (QStringLiteral ("长岛"), 8).isEmpty ());
}

QTEST_MAIN (ChinaCityDbTest)

#include "chinacitydb_test.moc"
