/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2026  Ivan Shapovalov <intelfx@intelfx.name>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * In addition, as a special exception, the copyright holders give permission to
 * link this program with the OpenSSL project's "OpenSSL" library (or with
 * modified versions of it that use the same license as the "OpenSSL" library),
 * and distribute the linked executables. You must obey the GNU General Public
 * License in all respects for all of the code used other than "OpenSSL".  If you
 * modify file(s), you may extend this exception to your version of the file(s),
 * but you are not obligated to do so. If you do not wish to do so, delete this
 * exception statement from your version.
 */

#include <QObject>
#include <QTest>

#include "base/bittorrent/torrentnaming.h"
#include "base/global.h"
#include "base/path.h"

using namespace BitTorrent;

class TestBittorrentTorrentNaming final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TestBittorrentTorrentNaming)

public:
    TestBittorrentTorrentNaming() = default;

private slots:
    void testAutomaticName() const
    {
        const PathList folder {Path(u"A/1"_s), Path(u"A/2"_s)};
        const PathList renamedFolder {Path(u"B/1"_s), Path(u"B/2"_s)};
        const PathList noFolder {Path(u"1"_s), Path(u"2"_s)};
        const PathList file {Path(u"a.txt"_s)};
        const PathList fileInFolder {Path(u"a/a.txt"_s)};

        QCOMPARE(TorrentNaming::automaticName(u"T"_s, folder, folder), u"T"_s);
        QCOMPARE(TorrentNaming::automaticName(u"T"_s, folder, renamedFolder), u"B"_s);
        QCOMPARE(TorrentNaming::automaticName(u"T"_s, folder, noFolder), u"T"_s);
        QCOMPARE(TorrentNaming::automaticName(u"T"_s, noFolder, folder), u"A"_s);
        QCOMPARE(TorrentNaming::automaticName(u"a.txt"_s, file, fileInFolder), u"a"_s);
        QCOMPARE(TorrentNaming::automaticName(u"a.txt"_s, file, {Path(u"b.txt"_s)}), u"b.txt"_s);
    }

    void testOwnName() const
    {
        QCOMPARE(TorrentNaming::ownName({}, {}, u"A"_s, u"A"_s), QString());
        QCOMPARE(TorrentNaming::ownName(u"A"_s, {}, u"A"_s, u"A"_s), QString());
        QCOMPARE(TorrentNaming::ownName(u"B"_s, {}, u"A"_s, u"A"_s), u"B"_s);
        // the name is kept even if files are renamed the same way
        QCOMPARE(TorrentNaming::ownName(u"B"_s, {}, u"A"_s, u"B"_s), u"B"_s);
        QCOMPARE(TorrentNaming::ownName(u"A"_s, {}, u"A"_s, u"B"_s), u"A"_s);
        // it stays the own name even if it matches the automatic one
        QCOMPARE(TorrentNaming::ownName(u"A"_s, u"B"_s, u"A"_s, u"A"_s), u"A"_s);
    }
};

QTEST_APPLESS_MAIN(TestBittorrentTorrentNaming)
#include "testbittorrenttorrentnaming.moc"
