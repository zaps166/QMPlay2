// SPDX-FileCopyrightText: 2010-2026 Błażej Szczygieł
// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <QMPlay2Headers.hpp>
#include <NetworkAccess.hpp>

class CoverFetcher final : public QObject
{
    Q_OBJECT

public:
    CoverFetcher(QObject *parent = nullptr);
    ~CoverFetcher();

    void updatePlaying(
        bool play,
        const QString &title,
        const QString &artist,
        const QString &album,
        int length,
        bool needCover,
        const QString &fileName,
        const QString &url,
        const QString &lyrics
    );

private:
    enum class SearchType { Album, Track, Plain };

    void replyFinished();
    void startSearch(const QString &title, const QString &artist, const QString &album, SearchType searchType);
    void startImageDownload(const QString &url);
    void cancelReply();

private:
    NetworkAccess m_net;
    NetworkReply *m_reply = nullptr;
    QString m_title, m_artist, m_album, m_searchAlbum, m_looseCoverUrl;
    SearchType m_searchType = SearchType::Album;
    bool m_waitingForImage = false;
};
