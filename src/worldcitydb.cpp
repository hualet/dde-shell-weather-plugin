// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldcitydb.h"

#include <QByteArray>
#include <QDebug>
#include <QFile>
#include <QHash>
#include <QStringList>
#include <QVector>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
constexpr int kNameEntryBytes = 7;
constexpr int kSearchEntryBytes = 6;

struct StrRef
{
  quint32 offset = 0;
  quint16 length = 0;
};

struct RegionRecord
{
  StrRef defaultName;
  quint32 namesOffset = 0;
  quint16 namesCount = 0;
};

struct CityRecord
{
  quint32 id = 0;
  qint32 latitudeE5 = 0;
  qint32 longitudeE5 = 0;
  quint32 population = 0;
  quint16 countryIndex = 0;
  qint16 admin1Index = -1;
  StrRef name;
  StrRef asciiName;
  quint32 namesOffset = 0;
  quint16 namesCount = 0;
  quint32 searchOffset = 0;
  quint16 searchCount = 0;
};

struct Database
{
  QByteArray data;
  quint32 stringPoolStart = 0;
  quint32 normalizedPoolStart = 0;
  QVector<QString> languages;
  QHash<QString, quint8> languageIndex;
  quint8 englishIndex = 0;
  QVector<QString> countryCodes;
  QVector<RegionRecord> countries;
  QHash<QString, quint16> countryIndex;
  QVector<QString> admin1Keys;
  QVector<RegionRecord> admin1;
  QHash<QString, quint16> admin1Index;
  QVector<CityRecord> cities;
};

class ByteReader
{
public:
  explicit ByteReader (const QByteArray &data)
      : m_data (data), m_position (0), m_ok (true)
  {
  }

  template <typename T>
  T read ()
  {
    T value{};
    if (!ensure (sizeof (T)))
      {
        return value;
      }
    std::memcpy (&value, m_data.constData () + m_position, sizeof (T));
    m_position += sizeof (T);
    return qFromLittleEndian (value);
  }

  bool readRaw (char *output, quint32 length)
  {
    if (!ensure (length))
      {
        return false;
      }
    std::memcpy (output, m_data.constData () + m_position, length);
    m_position += length;
    return true;
  }

  bool skip (quint32 length)
  {
    if (!ensure (length))
      {
        return false;
      }
    m_position += length;
    return true;
  }

  bool ok () const
  {
    return m_ok;
  }

  quint32 position () const
  {
    return m_position;
  }

private:
  bool ensure (quint32 length)
  {
    if (!m_ok || m_position > static_cast<quint32> (m_data.size ())
                       || length > static_cast<quint32> (m_data.size ())
                                      - m_position)
      {
        m_ok = false;
        return false;
      }
    return true;
  }

  const QByteArray &m_data;
  quint32 m_position;
  bool m_ok;
};

QString
normalizeSearchText (const QString &text)
{
  const QString decomposed
      = text.trimmed ().normalized (QString::NormalizationForm_KD).toLower ();
  QString result;
  result.reserve (decomposed.size ());
  for (const QChar ch : decomposed)
    {
      const QChar::Category category = ch.category ();
      if (category == QChar::Mark_NonSpacing
          || category == QChar::Mark_SpacingCombining
          || category == QChar::Mark_Enclosing)
        {
          continue;
        }
      result.append (ch);
    }
  return result.simplified ();
}

QString
displayString (const Database &db, const StrRef &ref)
{
  const quint32 dataSize = static_cast<quint32> (db.data.size ());
  if (ref.length == 0 || db.stringPoolStart > dataSize
      || ref.offset > dataSize - db.stringPoolStart
      || ref.length > dataSize - db.stringPoolStart - ref.offset)
    {
      return QString ();
    }
  return QString::fromUtf8 (db.data.constData () + db.stringPoolStart
                                + ref.offset,
                            ref.length);
}

quint8
languageIndexOf (const Database &db, const QString &languageTag)
{
  const auto it = db.languageIndex.constFind (languageTag);
  if (it != db.languageIndex.constEnd ())
    {
      return it.value ();
    }
  return db.englishIndex;
}

QString
entryName (const Database &db, quint32 entriesOffset, quint16 count,
           quint8 preferredLanguage, const StrRef &fallback, bool *usedFallback)
{
  const char *base = db.data.constData ();
  const auto findLanguage = [&] (quint8 language) -> QString {
    for (quint16 i = 0; i < count; ++i)
      {
        const char *entry = base + entriesOffset
                            + static_cast<quint32> (i) * kNameEntryBytes;
        if (static_cast<quint8> (entry[0]) != language)
          {
            continue;
          }
        quint32 offset = 0;
        quint16 length = 0;
        std::memcpy (&offset, entry + 1, sizeof (offset));
        std::memcpy (&length, entry + 5, sizeof (length));
        StrRef ref;
        ref.offset = qFromLittleEndian (offset);
        ref.length = qFromLittleEndian (length);
        return displayString (db, ref);
      }
    return QString ();
  };

  const QString preferred = findLanguage (preferredLanguage);
  if (!preferred.isEmpty ())
    {
      if (usedFallback)
        {
          *usedFallback = false;
        }
      return preferred;
    }
  if (preferredLanguage != db.englishIndex)
    {
      const QString english = findLanguage (db.englishIndex);
      if (!english.isEmpty ())
        {
          if (usedFallback)
            {
              *usedFallback = true;
            }
          return english;
        }
    }
  if (usedFallback)
    {
      *usedFallback = true;
    }
  return displayString (db, fallback);
}

QString
regionName (const Database &db, const RegionRecord &region,
            quint8 preferredLanguage)
{
  return entryName (db, region.namesOffset, region.namesCount,
                    preferredLanguage, region.defaultName, nullptr);
}

Database
loadDatabase ()
{
  Database db;
  QFile file (
      QStringLiteral (":/org/deepin/ds/weather/worldcities.bin.z"));
  if (!file.open (QIODevice::ReadOnly))
    {
      qWarning () << "World city database resource is unavailable";
      return db;
    }
  db.data = qUncompress (file.readAll ());
  if (db.data.size () < 36)
    {
      qWarning () << "World city database is truncated or failed to decompress";
      return db;
    }

  ByteReader reader (db.data);
  char magic[8] = {};
  if (!reader.readRaw (magic, 8)
      || std::memcmp (magic, "WCDB1\0\0\0", 8) != 0)
    {
      qWarning () << "World city database has an invalid header";
      return db;
    }
  const quint32 version = reader.read<quint32> ();
  const quint32 languageCount = reader.read<quint32> ();
  const quint32 countryCount = reader.read<quint32> ();
  const quint32 adminCount = reader.read<quint32> ();
  const quint32 cityCount = reader.read<quint32> ();
  const quint32 stringPoolLength = reader.read<quint32> ();
  const quint32 normalizedPoolLength = reader.read<quint32> ();
  if (!reader.ok () || version != 1 || languageCount == 0
      || languageCount > 256 || countryCount > 10000 || adminCount > 100000
      || cityCount > 1000000)
    {
      qWarning () << "World city database header is invalid";
      return db;
    }

  db.languages.reserve (languageCount);
  for (quint32 i = 0; i < languageCount; ++i)
    {
      const quint8 length = reader.read<quint8> ();
      QByteArray tag (length, Qt::Uninitialized);
      if (!reader.readRaw (tag.data (), length))
        {
          break;
        }
      const QString tagString = QString::fromLatin1 (tag);
      db.languages.append (tagString);
      db.languageIndex.insert (tagString, static_cast<quint8> (i));
      if (tagString == QLatin1String ("en"))
        {
          db.englishIndex = static_cast<quint8> (i);
        }
    }
  if (!reader.ok ())
    {
      return db;
    }
  db.stringPoolStart = reader.position ();
  reader.skip (stringPoolLength);
  db.normalizedPoolStart = reader.position ();
  reader.skip (normalizedPoolLength);
  if (!reader.ok ())
    {
      return db;
    }

  db.countryCodes.reserve (countryCount);
  db.countries.reserve (countryCount);
  for (quint32 i = 0; i < countryCount; ++i)
    {
      char codeBytes[2] = {};
      if (!reader.readRaw (codeBytes, 2))
        {
          break;
        }
      const QString code
          = QString::fromLatin1 (codeBytes, 2).trimmed ().toUpper ();
      RegionRecord record;
      record.defaultName.offset = reader.read<quint32> ();
      record.defaultName.length = reader.read<quint16> ();
      record.namesCount = reader.read<quint16> ();
      record.namesOffset = reader.position ();
      if (!reader.skip (static_cast<quint32> (record.namesCount)
                        * kNameEntryBytes))
        {
          break;
        }
      db.countryIndex.insert (code, static_cast<quint16> (i));
      db.countryCodes.append (code);
      db.countries.append (record);
    }

  db.admin1Keys.reserve (adminCount);
  db.admin1.reserve (adminCount);
  for (quint32 i = 0; i < adminCount; ++i)
    {
      const quint16 keyLength = reader.read<quint16> ();
      QByteArray keyBytes (keyLength, Qt::Uninitialized);
      if (!reader.readRaw (keyBytes.data (), keyLength))
        {
          break;
        }
      const QString key = QString::fromUtf8 (keyBytes);
      RegionRecord record;
      record.defaultName.offset = reader.read<quint32> ();
      record.defaultName.length = reader.read<quint16> ();
      record.namesCount = reader.read<quint16> ();
      record.namesOffset = reader.position ();
      if (!reader.skip (static_cast<quint32> (record.namesCount)
                        * kNameEntryBytes))
        {
          break;
        }
      db.admin1Index.insert (key, static_cast<quint16> (i));
      db.admin1Keys.append (key);
      db.admin1.append (record);
    }

  db.cities.reserve (cityCount);
  for (quint32 i = 0; i < cityCount; ++i)
    {
      CityRecord city;
      city.id = reader.read<quint32> ();
      city.latitudeE5 = reader.read<qint32> ();
      city.longitudeE5 = reader.read<qint32> ();
      city.population = reader.read<quint32> ();
      city.countryIndex = reader.read<quint16> ();
      city.admin1Index = reader.read<qint16> ();
      city.name.offset = reader.read<quint32> ();
      city.name.length = reader.read<quint16> ();
      city.asciiName.offset = reader.read<quint32> ();
      city.asciiName.length = reader.read<quint16> ();
      city.namesCount = reader.read<quint16> ();
      city.searchCount = reader.read<quint16> ();
      city.namesOffset = reader.position ();
      if (!reader.skip (static_cast<quint32> (city.namesCount)
                        * kNameEntryBytes))
        {
          break;
        }
      city.searchOffset = reader.position ();
      if (!reader.skip (static_cast<quint32> (city.searchCount)
                        * kSearchEntryBytes))
        {
          break;
        }
      db.cities.append (city);
    }
  if (!reader.ok () || db.cities.size () != static_cast<int> (cityCount))
    {
      qWarning () << "World city database ended unexpectedly";
      db.cities.clear ();
      return db;
    }

  qInfo () << "World city database loaded"
           << "cities=" << db.cities.size ()
           << "countries=" << db.countries.size ()
           << "admin1=" << db.admin1.size ();
  return db;
}

const Database &
database ()
{
  static const Database instance = loadDatabase ();
  return instance;
}

int
matchScore (const char *key, int keyLength, const char *query, int queryLength)
{
  if (keyLength < queryLength || queryLength <= 0)
    {
      return -1;
    }
  if (keyLength == queryLength
      && std::memcmp (key, query, queryLength) == 0)
    {
      return 0;
    }
  if (std::memcmp (key, query, queryLength) == 0)
    {
      return 1;
    }
  for (int i = 1; i + queryLength <= keyLength; ++i)
    {
      if (key[i - 1] == ' '
          && std::memcmp (key + i, query, queryLength) == 0)
        {
          return 2;
        }
    }
  return -1;
}

QVariantMap
buildSuggestion (const Database &db, const CityRecord &city,
                 const QString &normalizedLanguage)
{
  const quint8 languageIndex = languageIndexOf (db, normalizedLanguage);
  bool fallback = false;
  const QString name = entryName (db, city.namesOffset, city.namesCount,
                                  languageIndex, city.name, &fallback);

  QString admin1;
  if (city.admin1Index >= 0 && city.admin1Index < db.admin1.size ())
    {
      admin1
          = regionName (db, db.admin1.at (city.admin1Index), languageIndex);
    }
  const QString originalName = displayString (db, city.name);
  const QString asciiName = displayString (db, city.asciiName);
  if (!admin1.isEmpty ()
      && (admin1 == name
          || admin1.compare (originalName, Qt::CaseInsensitive) == 0
          || admin1.compare (asciiName, Qt::CaseInsensitive) == 0))
    {
      admin1.clear ();
    }

  const QString country
      = city.countryIndex < db.countries.size ()
            ? regionName (db, db.countries.at (city.countryIndex),
                          languageIndex)
            : QString ();
  QString displayName = name;
  if (!admin1.isEmpty () && admin1 != name)
    {
      displayName += QStringLiteral (", ") + admin1;
    }
  if (!country.isEmpty () && country != name && country != admin1)
    {
      displayName += QStringLiteral (", ") + country;
    }

  return QVariantMap{
    { QStringLiteral ("name"), name },
    { QStringLiteral ("shortName"), name },
    { QStringLiteral ("displayName"), displayName },
    { QStringLiteral ("latitude"),
      static_cast<double> (city.latitudeE5) / 100000.0 },
    { QStringLiteral ("longitude"),
      static_cast<double> (city.longitudeE5) / 100000.0 },
    { QStringLiteral ("country"), country },
    { QStringLiteral ("admin1"), admin1 },
    { QStringLiteral ("tag"), QStringLiteral ("geonames:%1").arg (city.id) },
    { QStringLiteral ("language"), normalizedLanguage },
    { QStringLiteral ("translationFallback"), fallback },
  };
}
} // namespace

QString
WorldCityDb::normalizeLanguageTag (const QString &languageTag)
{
  const QString normalized
      = languageTag.trimmed ().replace ('_', '-').toLower ();
  if (normalized == QLatin1String ("zh-hans")
      || normalized == QLatin1String ("zh-cn")
      || normalized == QLatin1String ("zh-sg")
      || normalized == QLatin1String ("zh"))
    {
      return QStringLiteral ("zh-Hans");
    }
  if (normalized == QLatin1String ("zh-hant")
      || normalized == QLatin1String ("zh-tw")
      || normalized == QLatin1String ("zh-hk")
      || normalized == QLatin1String ("zh-mo"))
    {
      return QStringLiteral ("zh-Hant");
    }
  if (normalized.startsWith (QLatin1String ("pt")))
    {
      return QStringLiteral ("pt");
    }
  if (normalized == QLatin1String ("nb")
      || normalized == QLatin1String ("no")
      || normalized == QLatin1String ("nb-no"))
    {
      return QStringLiteral ("nb");
    }
  return normalized.section (QLatin1Char ('-'), 0, 0);
}

QVariantList
WorldCityDb::search (const QString &query, int limit,
                     const QString &languageTag)
{
  if (limit <= 0)
    {
      return {};
    }
  const QByteArray normalizedQuery = normalizeSearchText (query).toUtf8 ();
  if (normalizedQuery.isEmpty ())
    {
      return {};
    }

  const QString normalizedLanguage
      = languageTag.trimmed ().isEmpty ()
            ? QStringLiteral ("en")
            : normalizeLanguageTag (languageTag);
  const Database &db = database ();
  if (db.cities.isEmpty ())
    {
      return {};
    }

  struct Match
  {
    int score;
    quint32 population;
    int index;
  };
  QVector<Match> matches;
  const char *base = db.data.constData ();
  const char *queryData = normalizedQuery.constData ();
  const int queryLength = normalizedQuery.size ();
  const quint32 dataSize = static_cast<quint32> (db.data.size ());
  for (int i = 0; i < db.cities.size (); ++i)
    {
      const CityRecord &city = db.cities.at (i);
      int bestScore = -1;
      for (quint16 j = 0; j < city.searchCount; ++j)
        {
          const char *entry = base + city.searchOffset
                              + static_cast<quint32> (j) * kSearchEntryBytes;
          quint32 offset = 0;
          quint16 length = 0;
          std::memcpy (&offset, entry, sizeof (offset));
          std::memcpy (&length, entry + 4, sizeof (length));
          offset = qFromLittleEndian (offset);
          length = qFromLittleEndian (length);
          if (db.normalizedPoolStart > dataSize
              || offset > dataSize - db.normalizedPoolStart
              || length > dataSize - db.normalizedPoolStart - offset)
            {
              continue;
            }
          const char *key = base + db.normalizedPoolStart + offset;
          const int score
              = matchScore (key, length, queryData, queryLength);
          if (score >= 0)
            {
              bestScore
                  = bestScore < 0 ? score : std::min (bestScore, score);
              if (bestScore == 0)
                {
                  break;
                }
            }
        }
      if (bestScore >= 0)
        {
          matches.append (Match{ bestScore, city.population, i });
        }
    }

  std::sort (matches.begin (), matches.end (),
             [] (const Match &left, const Match &right) {
               if (left.score != right.score)
                 {
                   return left.score < right.score;
                 }
               if (left.population != right.population)
                 {
                   return left.population > right.population;
                 }
               return left.index < right.index;
             });

  QVariantList results;
  const int resultCount
      = std::min (limit, static_cast<int> (matches.size ()));
  results.reserve (resultCount);
  for (int i = 0; i < resultCount; ++i)
    {
      results.append (buildSuggestion (
          db, db.cities.at (matches.at (i).index), normalizedLanguage));
    }
  return results;
}

QVariantMap
WorldCityDb::findByTag (const QString &tag, const QString &languageTag)
{
  const QString normalizedTag = tag.trimmed ();
  const QString prefix = QStringLiteral ("geonames:");
  if (!normalizedTag.startsWith (prefix))
    {
      return {};
    }
  bool ok = false;
  const quint32 id = normalizedTag.mid (prefix.size ()).toUInt (&ok);
  if (!ok)
    {
      return {};
    }
  const Database &db = database ();
  const auto it = std::lower_bound (
      db.cities.cbegin (), db.cities.cend (), id,
      [] (const CityRecord &city, quint32 value) { return city.id < value; });
  if (it == db.cities.cend () || it->id != id)
    {
      return {};
    }
  const QString normalizedLanguage
      = languageTag.trimmed ().isEmpty ()
            ? QStringLiteral ("en")
            : normalizeLanguageTag (languageTag);
  return buildSuggestion (db, *it, normalizedLanguage);
}
