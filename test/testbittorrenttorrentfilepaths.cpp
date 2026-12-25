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

#include <initializer_list>

#include <QObject>
#include <QTest>

#include "base/bittorrent/torrentfilepaths.h"
#include "base/global.h"

using namespace BitTorrent;

namespace
{
    PathList paths(const std::initializer_list<QString> pathStrings)
    {
        PathList result;
        for (const QString &pathString : pathStrings)
            result.append(Path(pathString));
        return result;
    }
}

class TestBittorrentTorrentFilePaths final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TestBittorrentTorrentFilePaths)

public:
    TestBittorrentTorrentFilePaths() = default;

private slots:
    void testCheck() const
    {
        QVERIFY(FilePaths::check({}));
        QVERIFY(FilePaths::check(paths({u"a"_s, u"b/a"_s, u"b/c/a"_s})));
        QVERIFY(FilePaths::check(paths({u"..a"_s, u"a.."_s, u".a"_s})));

        QVERIFY(!FilePaths::check(paths({u""_s})));
        QVERIFY(!FilePaths::check(paths({u"/a"_s})));
        QVERIFY(!FilePaths::check(paths({u".."_s})));
        QVERIFY(!FilePaths::check(paths({u"../a"_s})));
        QVERIFY(!FilePaths::check(paths({u"a/../../b"_s})));

        // duplicates
        QVERIFY(!FilePaths::check(paths({u"a/b"_s, u"c"_s, u"a/b"_s})));
        // both a file and a folder
        QVERIFY(!FilePaths::check(paths({u"a"_s, u"a/b"_s})));
        QVERIFY(!FilePaths::check(paths({u"a/b/c/d"_s, u"a/b"_s})));
    }

    void testMoveEntries() const
    {
        const PathList files = paths({u"A/1"_s, u"A/2"_s, u"AB/1"_s, u"A/C/3"_s});

        QCOMPARE(FilePaths::moveEntries(files, {}), files);
        QCOMPARE(FilePaths::moveEntries(files, {{Path(u"A"_s), Path(u"B"_s)}})
                , paths({u"B/1"_s, u"B/2"_s, u"AB/1"_s, u"B/C/3"_s}));
        QCOMPARE(FilePaths::moveEntries(files, {{Path(u"A"_s), Path(u"B"_s)}, {Path(u"A/1"_s), Path(u"C/1"_s)}})
                , paths({u"C/1"_s, u"B/2"_s, u"AB/1"_s, u"B/C/3"_s}));
        // the order of moves doesn't matter
        QCOMPARE(FilePaths::moveEntries(files, {{Path(u"A/1"_s), Path(u"C/1"_s)}, {Path(u"A"_s), Path(u"B"_s)}})
                , paths({u"C/1"_s, u"B/2"_s, u"AB/1"_s, u"B/C/3"_s}));
        // content of the folder is moved to its parent folder
        QCOMPARE(FilePaths::moveEntries(files, {{Path(u"A/C"_s), Path(u"A"_s)}})
                , paths({u"A/1"_s, u"A/2"_s, u"AB/1"_s, u"A/3"_s}));
        QCOMPARE(FilePaths::moveEntries(files, {{Path(u"A"_s), Path()}})
                , paths({u"1"_s, u"2"_s, u"AB/1"_s, u"C/3"_s}));
    }

    void testEntries() const
    {
        QCOMPARE(FilePaths::topmostEntries(paths({u"A/1"_s, u"A"_s, u"B/1"_s, u"B/1"_s, u"AB"_s}))
                , paths({u"A"_s, u"B/1"_s, u"AB"_s}));

        QVERIFY(!FilePaths::commonParent({}));
        QVERIFY(!FilePaths::commonParent(paths({u"A/1"_s, u"B/1"_s})));
        QVERIFY(!FilePaths::commonParent(paths({u"A"_s, u"A/1"_s})));
        QCOMPARE(FilePaths::commonParent(paths({u"A/1"_s, u"A/2"_s})), Path(u"A"_s));
        QCOMPARE(FilePaths::commonParent(paths({u"A"_s, u"B"_s})), Path());

        const PathList files = paths({u"A/1"_s, u"A/B/2"_s, u"A/3"_s});
        QCOMPARE(FilePaths::moveEntries(files, FilePaths::movesIntoFolder(paths({u"A/1"_s, u"A/B"_s}), Path(u"A/C"_s)))
                , paths({u"A/C/1"_s, u"A/C/B/2"_s, u"A/3"_s}));
        QCOMPARE(FilePaths::moveEntries(files, FilePaths::movesIntoFolder(paths({u"A/1"_s, u"A/B"_s}), Path()))
                , paths({u"1"_s, u"B/2"_s, u"A/3"_s}));
    }

    void testFlattenFolders() const
    {
        const PathList files = paths({u"A/B/1"_s, u"A/B/C/2"_s, u"A/3"_s, u"B/4"_s});

        QCOMPARE(FilePaths::flattenFolders(files, {}), files);
        QCOMPARE(FilePaths::flattenFolders(files, paths({u"A/B"_s}))
                , paths({u"A/1"_s, u"A/C/2"_s, u"A/3"_s, u"B/4"_s}));
        QCOMPARE(FilePaths::flattenFolders(files, paths({u"A"_s, u"A/B/C"_s}))
                , paths({u"B/1"_s, u"B/2"_s, u"3"_s, u"B/4"_s}));
    }

    void testApplyContentLayout() const
    {
        const PathList folder = paths({u"A/1.txt"_s, u"A/2.txt"_s});
        const PathList file = paths({u"1.txt"_s});
        const PathList mixed = paths({u"CD1/1.txt"_s, u"2.txt"_s});

        for (const PathList &filePaths : {folder, file, mixed})
            QCOMPARE(FilePaths::applyContentLayout(filePaths, TorrentContentLayout::Original, u"T"_s), filePaths);

        QCOMPARE(FilePaths::applyContentLayout(folder, TorrentContentLayout::Subfolder, u"T"_s), folder);
        QCOMPARE(FilePaths::applyContentLayout(file, TorrentContentLayout::Subfolder, u"T"_s), paths({u"1/1.txt"_s}));
        QCOMPARE(FilePaths::applyContentLayout(mixed, TorrentContentLayout::Subfolder, u"T"_s)
                , paths({u"T/CD1/1.txt"_s, u"T/2.txt"_s}));

        QCOMPARE(FilePaths::applyContentLayout(folder, TorrentContentLayout::NoSubfolder, u"T"_s), paths({u"1.txt"_s, u"2.txt"_s}));
        QCOMPARE(FilePaths::applyContentLayout(file, TorrentContentLayout::NoSubfolder, u"T"_s), file);
        QCOMPARE(FilePaths::applyContentLayout(mixed, TorrentContentLayout::NoSubfolder, u"T"_s), mixed);
    }

    void testTitle() const
    {
        QCOMPARE(FilePaths::title(paths({u"A/1"_s, u"A/B/2"_s})), u"A"_s);
        QCOMPARE(FilePaths::title(paths({u"Movie.en.mkv"_s})), u"Movie.en"_s);
        QCOMPARE(FilePaths::title(paths({u"A"_s, u"B"_s})), std::nullopt);
        QCOMPARE(FilePaths::title(paths({u"A/1"_s, u"B/2"_s})), std::nullopt);
        QCOMPARE(FilePaths::title({}), std::nullopt);
    }

    void testChangeTitle() const
    {
        // single file
        QCOMPARE(FilePaths::changeTitle(paths({u"Movie.mkv"_s}), u"T"_s).value(), paths({u"T.mkv"_s}));
        // files named after the folder
        QCOMPARE(FilePaths::changeTitle(paths({u"A/A.mkv"_s, u"A/A.en.srt"_s, u"A/AB.txt"_s, u"A/A/A.txt"_s}), u"T"_s).value()
                , paths({u"T/T.mkv"_s, u"T/T.en.srt"_s, u"T/AB.txt"_s, u"T/A/A.txt"_s}));
        // the only file isn't named after the folder
        QCOMPARE(FilePaths::changeTitle(paths({u"A/b.mkv"_s}), u"T"_s).value(), paths({u"T/T.mkv"_s}));
        QCOMPARE(FilePaths::changeTitle(paths({u"A/B/b.mkv"_s}), u"T"_s).value(), paths({u"T/B/b.mkv"_s}));
        QCOMPARE(FilePaths::changeTitle(paths({u"A/b.mkv"_s, u"A/c.txt"_s}), u"T"_s).value(), paths({u"T/b.mkv"_s, u"T/c.txt"_s}));
        // the same title still renames the only file
        QCOMPARE(FilePaths::changeTitle(paths({u"A/b.mkv"_s}), u"A"_s).value(), paths({u"A/A.mkv"_s}));

        QVERIFY(!FilePaths::changeTitle(paths({u"A"_s, u"B"_s}), u"T"_s));
        QVERIFY(!FilePaths::changeTitle(paths({u"A/1"_s}), u""_s));
        QVERIFY(!FilePaths::changeTitle(paths({u"A/1"_s}), u"a/b"_s));
        // clash
        QVERIFY(!FilePaths::changeTitle(paths({u"A/A.mkv"_s, u"A/T.mkv"_s}), u"T"_s));
    }
};

QTEST_APPLESS_MAIN(TestBittorrentTorrentFilePaths)
#include "testbittorrenttorrentfilepaths.moc"
