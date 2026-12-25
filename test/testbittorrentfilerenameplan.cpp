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

#include <QDir>
#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>

#include "base/bittorrent/filerenameplan.h"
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

    void createFile(const Path &path)
    {
        QVERIFY(QDir().mkpath(path.parentPath().data()));
        QFile file {path.data()};
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
}

class TestBittorrentFileRenamePlan final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TestBittorrentFileRenamePlan)

public:
    TestBittorrentFileRenamePlan() = default;

private slots:
    void testPlan() const
    {
        QVERIFY(planFileRenames(paths({u"a"_s, u"b"_s}), paths({u"a"_s, u"b"_s})).isEmpty());

        const FileRenameSteps simple = planFileRenames(paths({u"a"_s, u"b"_s}), paths({u"a"_s, u"c/b"_s}));
        QCOMPARE(simple, FileRenameSteps({{{1, Path(u"b"_s), Path(u"c/b"_s)}}}));
        QCOMPARE(reversedFileRenames(simple), FileRenameSteps({{{1, Path(u"c/b"_s), Path(u"b"_s)}}}));

        // files are swapped
        const FileRenameSteps swap = planFileRenames(paths({u"d/a"_s, u"d/b"_s}), paths({u"d/b"_s, u"d/a"_s}));
        const Path temp0 {u"d/.qbt-rename-0"_s};
        const Path temp1 {u"d/.qbt-rename-1"_s};
        QCOMPARE(swap, FileRenameSteps({
            {{0, Path(u"d/a"_s), temp0}, {1, Path(u"d/b"_s), temp1}},
            {{0, temp0, Path(u"d/b"_s)}, {1, temp1, Path(u"d/a"_s)}}
        }));
        QCOMPARE(reversedFileRenames(swap), FileRenameSteps({
            {{0, Path(u"d/b"_s), temp0}, {1, Path(u"d/a"_s), temp1}},
            {{0, temp0, Path(u"d/a"_s)}, {1, temp1, Path(u"d/b"_s)}}
        }));

        // file is replaced with a folder
        QCOMPARE(planFileRenames(paths({u"a"_s}), paths({u"a/a"_s})), FileRenameSteps({
            {{0, Path(u"a"_s), Path(u".qbt-rename-0"_s)}},
            {{0, Path(u".qbt-rename-0"_s), Path(u"a/a"_s)}}
        }));
        // folder is replaced with a file
        QCOMPARE(planFileRenames(paths({u"a/a"_s}), paths({u"a"_s})), FileRenameSteps({
            {{0, Path(u"a/a"_s), Path(u".qbt-rename-0"_s)}},
            {{0, Path(u".qbt-rename-0"_s), Path(u"a"_s)}}
        }));
    }

    void testCheck() const
    {
        const QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const Path location {tempDir.path()};
        for (const Path &path : paths({u"T/a"_s, u"T/b"_s, u"X/X"_s, u"foreign"_s, u"Y/Y"_s, u"Y/foreign"_s}))
            createFile(location / path);

        const auto check = [&location](const PathList &from, const PathList &to)
        {
            return checkFileRenames(location, planFileRenames(from, to)).has_value();
        };

        QVERIFY(check(paths({u"T/a"_s, u"T/b"_s}), paths({u"T/c"_s, u"T/b"_s})));
        QVERIFY(check(paths({u"T/a"_s, u"T/b"_s}), paths({u"T/b"_s, u"T/a"_s})));
        QVERIFY(!check(paths({u"T/a"_s, u"T/b"_s}), paths({u"foreign"_s, u"T/b"_s})));
        // only one of the files belongs to the torrent
        QVERIFY(!check(paths({u"T/a"_s}), paths({u"T/b"_s})));
        // missing file can be matched to the existing one
        QVERIFY(check(paths({u"T/missing"_s}), paths({u"foreign"_s})));
        // folder is replaced with a file
        QVERIFY(check(paths({u"X/X"_s}), paths({u"X"_s})));
        QVERIFY(!check(paths({u"Y/Y"_s}), paths({u"Y"_s})));
    }
};

QTEST_APPLESS_MAIN(TestBittorrentFileRenamePlan)
#include "testbittorrentfilerenameplan.moc"
