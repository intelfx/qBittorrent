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

import { expect, test } from "vitest";

import "../../private/scripts/file-paths.js";

const FilePaths = window.qBittorrent.FilePaths;

test("Test check()", () => {
    const isValid = (filePaths) => FilePaths.check(filePaths) === "";

    expect(isValid([])).toBe(true);
    expect(isValid(["a", "b/a", "b/c/a"])).toBe(true);
    expect(isValid(["..a", "a..", ".a"])).toBe(true);

    expect(isValid([""])).toBe(false);
    expect(isValid(["/a"])).toBe(false);
    expect(isValid([".."])).toBe(false);
    expect(isValid(["../a"])).toBe(false);
    expect(isValid(["a/../../b"])).toBe(false);
    expect(isValid(["a\tb"])).toBe(false);
    expect(isValid(["a".repeat(255)])).toBe(true);
    expect(isValid(["a".repeat(256)])).toBe(false);
    expect(isValid(["\u00E9".repeat(128)])).toBe(false);

    // duplicates
    expect(isValid(["a/b", "c", "a/b"])).toBe(false);
    // both a file and a folder
    expect(isValid(["a", "a/b"])).toBe(false);
    expect(isValid(["a/b/c/d", "a/b"])).toBe(false);

    expect(FilePaths.check(["$&/a", "$&/a"])).toContain("'$&/a'");
});

test("Test normalize()", () => {
    expect(FilePaths.normalize("")).toBe("");
    expect(FilePaths.normalize("a//b/./c/")).toBe("a/b/c");
    expect(FilePaths.normalize("a/../b")).toBe("b");
    expect(FilePaths.normalize("../a")).toBe("../a");
    expect(FilePaths.normalize("/a/")).toBe("/a");
});

test("Test extension()", () => {
    expect(FilePaths.extension("a.b/c")).toBe("");
    expect(FilePaths.extension("a/c.en.srt")).toBe(".srt");
    expect(FilePaths.extension("c.tar.gz")).toBe(".tar.gz");
    expect(FilePaths.extension("c.")).toBe("");
});

test("Test moveEntries()", () => {
    const files = ["A/1", "A/2", "AB/1", "A/C/3"];

    expect(FilePaths.moveEntries(files, [])).toStrictEqual(files);
    expect(FilePaths.moveEntries(files, [{ from: "A", to: "B" }])).toStrictEqual(["B/1", "B/2", "AB/1", "B/C/3"]);
    expect(FilePaths.moveEntries(files, [{ from: "A", to: "B" }, { from: "A/1", to: "C/1" }])).toStrictEqual(["C/1", "B/2", "AB/1", "B/C/3"]);
    // the order of moves doesn't matter
    expect(FilePaths.moveEntries(files, [{ from: "A/1", to: "C/1" }, { from: "A", to: "B" }])).toStrictEqual(["C/1", "B/2", "AB/1", "B/C/3"]);
    // content of the folder is moved to its parent folder
    expect(FilePaths.moveEntries(files, [{ from: "A/C", to: "A" }])).toStrictEqual(["A/1", "A/2", "AB/1", "A/3"]);
    expect(FilePaths.moveEntries(files, [{ from: "A", to: "" }])).toStrictEqual(["1", "2", "AB/1", "C/3"]);
});

test("Test topmostEntries(), commonParent() and movesIntoFolder()", () => {
    expect(FilePaths.topmostEntries(["A/1", "A", "B/1", "B/1", "AB"])).toStrictEqual(["A", "B/1", "AB"]);

    expect(FilePaths.commonParent([])).toBe(null);
    expect(FilePaths.commonParent(["A/1", "B/1"])).toBe(null);
    expect(FilePaths.commonParent(["A", "A/1"])).toBe(null);
    expect(FilePaths.commonParent(["A/1", "A/2"])).toBe("A");
    expect(FilePaths.commonParent(["A", "B"])).toBe("");

    const files = ["A/1", "A/B/2", "A/3"];
    expect(FilePaths.moveEntries(files, FilePaths.movesIntoFolder(["A/1", "A/B"], "A/C"))).toStrictEqual(["A/C/1", "A/C/B/2", "A/3"]);
    expect(FilePaths.moveEntries(files, FilePaths.movesIntoFolder(["A/1", "A/B"], ""))).toStrictEqual(["1", "B/2", "A/3"]);
});

test("Test flattenFolders()", () => {
    const files = ["A/B/1", "A/B/C/2", "A/3", "B/4"];

    expect(FilePaths.flattenFolders(files, [])).toStrictEqual(files);
    expect(FilePaths.flattenFolders(files, ["A/B"])).toStrictEqual(["A/1", "A/C/2", "A/3", "B/4"]);
    expect(FilePaths.flattenFolders(files, ["A", "A/B/C"])).toStrictEqual(["B/1", "B/2", "3", "B/4"]);
});

test("Test applyContentLayout()", () => {
    const folder = ["A/1.txt", "A/2.txt"];
    const file = ["1.txt"];
    const mixed = ["CD1/1.txt", "2.txt"];

    for (const filePaths of [folder, file, mixed])
        expect(FilePaths.applyContentLayout(filePaths, "Original", "T")).toStrictEqual(filePaths);

    expect(FilePaths.applyContentLayout(folder, "Subfolder", "T")).toStrictEqual(folder);
    expect(FilePaths.applyContentLayout(file, "Subfolder", "T")).toStrictEqual(["1/1.txt"]);
    expect(FilePaths.applyContentLayout(mixed, "Subfolder", "T")).toStrictEqual(["T/CD1/1.txt", "T/2.txt"]);
    expect(FilePaths.applyContentLayout(mixed, "Subfolder", "a/\tb")).toStrictEqual(["a_b/CD1/1.txt", "a_b/2.txt"]);

    expect(FilePaths.applyContentLayout(folder, "NoSubfolder", "T")).toStrictEqual(["1.txt", "2.txt"]);
    expect(FilePaths.applyContentLayout(file, "NoSubfolder", "T")).toStrictEqual(file);
    expect(FilePaths.applyContentLayout(mixed, "NoSubfolder", "T")).toStrictEqual(mixed);
});

test("Test title()", () => {
    expect(FilePaths.title(["A/1", "A/B/2"])).toBe("A");
    expect(FilePaths.title(["Movie.en.mkv"])).toBe("Movie.en");
    expect(FilePaths.title(["A", "B"])).toBe(null);
    expect(FilePaths.title(["A/1", "B/2"])).toBe(null);
    expect(FilePaths.title([])).toBe(null);
});

test("Test changeTitle()", () => {
    const changeTitle = (filePaths, newTitle) => {
        const result = FilePaths.changeTitle(filePaths, newTitle);
        return (result.error === "") ? result.filePaths : null;
    };

    // single file
    expect(changeTitle(["Movie.mkv"], "T")).toStrictEqual(["T.mkv"]);
    // files named after the folder
    expect(changeTitle(["A/A.mkv", "A/A.en.srt", "A/AB.txt", "A/A/A.txt"], "T")).toStrictEqual(["T/T.mkv", "T/T.en.srt", "T/AB.txt", "T/A/A.txt"]);
    // the only file isn't named after the folder
    expect(changeTitle(["A/b.mkv"], "T")).toStrictEqual(["T/T.mkv"]);
    expect(changeTitle(["A/B/b.mkv"], "T")).toStrictEqual(["T/B/b.mkv"]);
    expect(changeTitle(["A/b.mkv", "A/c.txt"], "T")).toStrictEqual(["T/b.mkv", "T/c.txt"]);
    // the same title still renames the only file
    expect(changeTitle(["A/b.mkv"], "A")).toStrictEqual(["A/A.mkv"]);

    expect(changeTitle(["A", "B"], "T")).toBe(null);
    expect(changeTitle(["A/1"], "")).toBe(null);
    expect(changeTitle(["A/1"], "a/b")).toBe(null);
    // clash
    expect(changeTitle(["A/A.mkv", "A/T.mkv"], "T")).toBe(null);
});
