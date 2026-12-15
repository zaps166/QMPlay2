// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#include <CoverFetcher.hpp>

#include <QMPlay2Core.hpp>
#include <Settings.hpp>

constexpr const char *g_deezerSearchURL = "https://api.deezer.com/search";
constexpr const char *g_deezerAlbumSearchURL = "https://api.deezer.com/search/album";

static QString stripQualifiers(QString name)
{
    static const QRegularExpression parenthesized(R"(\([^()]*\)|\[[^\[\]]*\])");
    return name.remove(parenthesized).trimmed();
}

CoverFetcher::CoverFetcher(QObject *parent) :
    QObject(parent)
{
    m_net.setMaxDownloadSize(1024 * 1024);
}
CoverFetcher::~CoverFetcher()
{
}

void CoverFetcher::updatePlaying(
        bool play,
        const QString &title,
        const QString &artist,
        const QString &album,
        int length,
        bool needCover,
        const QString &fileName,
        const QString &url,
        const QString &lyrics)
{
    Q_UNUSED(length)
    Q_UNUSED(fileName)
    Q_UNUSED(url)
    Q_UNUSED(lyrics)

    cancelReply();
    if (!play || !needCover || !QMPlay2Core.getSettings().getBool("DownloadCovers"))
        return;

    QString track = title.trimmed();
    QString artistName = artist.trimmed();
    const QString albumName = album.trimmed();
    if (!track.isEmpty() && artistName.isEmpty())
    {
        const int idx = track.indexOf(QStringLiteral(" - "));
        if (idx > 0)
        {
            artistName = track.left(idx).trimmed();
            track = track.mid(idx + 3).trimmed();
        }
    }
    // The album tag can contain the artist prefix ("Artist - Album"), which Deezer doesn't include
    QString searchAlbum = albumName;
    if (!artistName.isEmpty())
    {
        const QString artistPrefix = artistName + QStringLiteral(" - ");
        if (searchAlbum.startsWith(artistPrefix, Qt::CaseInsensitive))
            searchAlbum = searchAlbum.mid(artistPrefix.length()).trimmed();
    }
    searchAlbum = stripQualifiers(searchAlbum);
    if (artistName.isEmpty() || (track.isEmpty() && searchAlbum.isEmpty()))
        return;

    m_title = track;
    m_artist = artistName;
    m_album = albumName;
    m_looseCoverUrl.clear();
    startSearch(track, artistName, searchAlbum, searchAlbum.isEmpty() ? SearchType::Track : SearchType::Album);
}

void CoverFetcher::startSearch(const QString &title, const QString &artist, const QString &album, SearchType searchType)
{
    cancelReply();

    QUrlQuery query;
    switch (searchType)
    {
        case SearchType::Album:
            query.addQueryItem("q", QStringLiteral("%1 %2").arg(artist, album));
            break;
        case SearchType::Track:
            query.addQueryItem("q", QStringLiteral(R"(artist:"%1" track:"%2")").arg(artist, title));
            break;
        case SearchType::Plain:
            query.addQueryItem("q", QStringLiteral("%1 %2").arg(artist, title));
            break;
    }
    query.addQueryItem("limit", searchType == SearchType::Plain ? QStringLiteral("20") : QStringLiteral("10"));

    m_searchType = searchType;
    m_searchAlbum = album;
    m_waitingForImage = false;
    const char *searchURL = searchType == SearchType::Album ? g_deezerAlbumSearchURL : g_deezerSearchURL;
    m_reply = m_net.start(QStringLiteral("%1?%2").arg(searchURL, query.toString(QUrl::EncodeDelimiters)));
    connect(m_reply, &NetworkReply::finished, this, &CoverFetcher::replyFinished);
}

void CoverFetcher::startImageDownload(const QString &url)
{
    cancelReply();
    m_waitingForImage = true;
    m_reply = m_net.start(url);
    connect(m_reply, &NetworkReply::finished, this, &CoverFetcher::replyFinished);
}

void CoverFetcher::cancelReply()
{
    if (m_reply)
    {
        disconnect(m_reply, &NetworkReply::finished, this, &CoverFetcher::replyFinished);
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void CoverFetcher::replyFinished()
{
    auto *finishedReply = qobject_cast<NetworkReply *>(sender());
    if (!finishedReply || finishedReply != m_reply)
        return;

    if (m_waitingForImage)
    {
        if (!finishedReply->hasError())
        {
            // Only an album found for this artist is cached under the album key
            const QString coverAlbum = m_searchType == SearchType::Album ? m_album : QString();
            emit QMPlay2Core.updateCover(m_title, m_artist, coverAlbum, finishedReply->readAll());
        }
        cancelReply();
        return;
    }

    const auto normalizeName = [](QString name) {
        static const QRegularExpression combiningMarks(R"(\p{M}+)");
        static const QRegularExpression separators(R"([^\p{L}\p{N}]+)");
        name = name.normalized(QString::NormalizationForm_KD);
        name.remove(combiningMarks);
        name.replace(separators, QStringLiteral(" "));
        return name.trimmed().toLower();
    };
    const auto baseName = [&normalizeName](const QString &name) {
        QString cleaned = normalizeName(stripQualifiers(name));
        // Tags often omit a leading article
        for (const QString &article : {QStringLiteral("the "), QStringLiteral("a "), QStringLiteral("an ")})
        {
            if (cleaned.startsWith(article))
                return cleaned.mid(article.length());
        }
        return cleaned;
    };
    const auto sameName = [&normalizeName](const QString &a, const QString &b) {
        const QString nameA = normalizeName(a), nameB = normalizeName(b);
        if (nameA.isEmpty() || nameB.isEmpty())
            return false;
        return nameA == nameB || nameA.contains(nameB) || nameB.contains(nameA);
    };
    const auto exactName = [&baseName](const QString &a, const QString &b) {
        // Names can be bilingual, so compare "/" separated parts too
        const auto partsA = stripQualifiers(a).split('/', Qt::SkipEmptyParts);
        const auto partsB = stripQualifiers(b).split('/', Qt::SkipEmptyParts);
        for (const QString &partA : partsA)
            for (const QString &partB : partsB)
                if (!baseName(partB).isEmpty() && baseName(partA) == baseName(partB))
                    return true;
        return false;
    };

    const QByteArray data = finishedReply->hasError() ? QByteArray() : finishedReply->readAll();
    const auto json = QJsonDocument::fromJson(data);
    QString coverUrl;
    if (json.isObject())
    {
        const auto obj = json.object();
        if (!obj.contains("error"))
        {
            const bool allowBig = QMPlay2Core.getSettings().getBool("AllowBigCovers");
            const bool albumSearch = m_searchType == SearchType::Album;
            QVector<QJsonValue> results;
            const auto dataArray = obj.value("data").toArray();
            for (const auto &value : dataArray)
                results.push_back(value);
            if (!albumSearch)
                std::stable_sort(results.begin(), results.end(), [](const QJsonValue &a, const QJsonValue &b) {
                    return a.toObject().value("rank").toInt() > b.toObject().value("rank").toInt();
                });

            for (const auto &value : results)
            {
                const auto resultObj = value.toObject();
                // The album search returns album objects, the track search returns track objects
                const auto albumObj = albumSearch ? resultObj : resultObj.value("album").toObject();
                const QString artistName = resultObj.value("artist").toObject().value("name").toString();
                const QString foundAlbum = albumObj.value("title").toString();
                const QString foundTitle = resultObj.value("title").toString();

                if (!sameName(artistName, m_artist))
                    continue;
                if (albumSearch)
                {
                    if (!sameName(foundAlbum, m_searchAlbum))
                        continue;
                }
                else if (!sameName(foundTitle, m_title))
                {
                    continue;
                }

                QString url = albumObj.value(allowBig ? "cover_xl" : "cover_big").toString();
                if (url.isEmpty())
                    url = albumObj.value("cover_medium").toString();
                if (url.isEmpty())
                    continue;

                const bool exactFields = albumSearch
                    ? exactName(foundAlbum, m_searchAlbum)
                    : exactName(foundTitle, m_title);
                if (exactName(artistName, m_artist) && exactFields)
                {
                    coverUrl = url;
                    break;
                }
                // Remember a fuzzy match, but only use it after every query has been tried
                if (m_searchType == SearchType::Track && m_looseCoverUrl.isEmpty())
                    m_looseCoverUrl = url;
            }
        }
    }

    // Only the last query may fall back to a fuzzy match
    if (coverUrl.isEmpty() && m_searchType == SearchType::Plain)
        coverUrl = m_looseCoverUrl;

    if (!coverUrl.isEmpty())
    {
        startImageDownload(coverUrl);
    }
    else if (!m_title.isEmpty())
    {
        // Try less precise queries before giving up
        if (m_searchType == SearchType::Album)
            startSearch(m_title, m_artist, m_searchAlbum, SearchType::Track);
        else if (m_searchType == SearchType::Track)
            startSearch(m_title, m_artist, m_searchAlbum, SearchType::Plain);
        else
            cancelReply();
    }
    else
    {
        cancelReply();
    }
}
