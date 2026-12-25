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

"use strict";

// This file is the JavaScript implementation of base/bittorrent/torrentfilepaths.cpp

window.qBittorrent ??= {};
window.qBittorrent.FilePaths ??= (() => {
    const exports = () => {
        return {
            applyContentLayout: applyContentLayout,
            changeTitle: changeTitle,
            check: check,
            commonParent: commonParent,
            extension: extension,
            flattenFolders: flattenFolders,
            moveEntries: moveEntries,
            movesIntoFolder: movesIntoFolder,
            normalize: normalize,
            title: title,
            topmostEntries: topmostEntries
        };
    };

    const serverPlatform = () => {
        const cache = window.qBittorrent.Cache ?? window.parent?.qBittorrent?.Cache;
        return cache?.buildInfo.get()?.platform ?? "";
    };

    const parentPath = (path) => path.substring(0, Math.max(path.lastIndexOf("/"), 0));

    const fileName = (path) => path.substring(path.lastIndexOf("/") + 1);

    const joinPath = (folder, path) => ((folder === "") || (path === "")) ? (folder + path) : `${folder}/${path}`;

    const hasAncestor = (path, ancestor) => (ancestor !== "") && path.startsWith(`${ancestor}/`);

    const isReservedCharacter = (char) => {
        if ((char < " ") || (char === "\x7F") || (char === "/"))
            return true;

        switch (serverPlatform()) {
            case "windows":
                return "\\<>:\"|?*".includes(char);
            case "macos":
                return char === ":";
            default:
                return false;
        }
    };

    const isValidFileName = (name) => {
        if ((name === "") || (name === ".") || (name === ".."))
            return false;

        if (serverPlatform() === "windows") {
            if ((name.length > 255) || name.endsWith(".") || name.endsWith(" "))
                return false;
        }
        else if (new TextEncoder().encode(name).length > 255) {
            return false;
        }

        return !Array.prototype.some.call(name, isReservedCharacter);
    };

    const toValidFileName = (name) => {
        name = name.trim();
        if ((name === "") || (name === ".") || (name === ".."))
            return "_";

        let validName = "";
        for (const char of name) {
            if (!isReservedCharacter(char))
                validName += char;
            else if (!validName.endsWith("_"))
                validName += "_";
        }
        return validName.trim();
    };

    /**
     * Returns the canonical form of the path that is entered by the user
     */
    const normalize = (path) => {
        if (serverPlatform() === "windows")
            path = path.replaceAll("\\", "/");

        const isAbsolute = path.startsWith("/");
        const components = [];
        for (const component of path.split("/")) {
            if ((component === "") || (component === "."))
                continue;
            if ((component === "..") && (components.length > 0) && (components.at(-1) !== ".."))
                components.pop();
            else
                components.push(component);
        }
        return (isAbsolute ? "/" : "") + components.join("/");
    };

    /**
     * Returns the extension including the leading dot
     */
    const extension = (path) => {
        const name = fileName(path);
        const archiveExtension = name.match(/\.tar\.\w+$/i);
        if (archiveExtension !== null)
            return archiveExtension[0];

        const dotIndex = name.substring(0, name.length - 1).lastIndexOf(".");
        return (dotIndex === -1) ? "" : name.substring(dotIndex);
    };

    const removeExtension = (path) => path.substring(0, path.length - extension(path).length);

    /**
     * Returns the reason why the paths can't be used, or empty string if there is no problem
     */
    const check = (filePaths) => {
        const isCaseInsensitive = ["windows", "macos"].includes(serverPlatform());
        const pathKey = (path) => isCaseInsensitive ? path.toLowerCase() : path;

        const files = new Set();
        for (const path of filePaths) {
            if (!path.split("/").every(isValidFileName))
                return "QBT_TR(The path is invalid: '%1'.)QBT_TR[CONTEXT=FilePaths]".replace("%1", () => path);

            const key = pathKey(path);
            if (files.has(key))
                return "QBT_TR(Several files have the same path: '%1'.)QBT_TR[CONTEXT=FilePaths]".replace("%1", () => path);

            files.add(key);
        }

        for (const path of filePaths) {
            for (let folder = parentPath(path); folder !== ""; folder = parentPath(folder)) {
                if (files.has(pathKey(folder)))
                    return "QBT_TR(The path belongs to both a file and a folder: '%1'.)QBT_TR[CONTEXT=FilePaths]".replace("%1", () => folder);
            }
        }

        return "";
    };

    /**
     * If a file is affected by several moves then the one with the longest `from` is applied
     * @param {string[]} filePaths
     * @param {{from: string, to: string}[]} moves - empty `to` means that content of the folder is moved to the top level
     */
    const moveEntries = (filePaths, moves) => {
        return filePaths.map((path) => {
            let bestMove = null;
            for (const move of moves) {
                const isAffected = (path === move.from) || hasAncestor(path, move.from);
                if (isAffected && ((bestMove === null) || (move.from.length > bestMove.from.length)))
                    bestMove = move;
            }

            if (bestMove === null)
                return path;
            return joinPath(bestMove.to, path.substring(bestMove.from.length + 1));
        });
    };

    /**
     * Returns entries that aren't inside of other entries, without duplicates
     */
    const topmostEntries = (entries) => {
        return [...new Set(entries)].filter(entry => !entries.some(other => hasAncestor(entry, other)));
    };

    /**
     * Returns `null` if entries are in different folders
     */
    const commonParent = (entries) => {
        if (entries.length === 0)
            return null;

        const parent = parentPath(entries[0]);
        return entries.every(entry => parentPath(entry) === parent) ? parent : null;
    };

    /**
     * Empty folder path means the top level
     */
    const movesIntoFolder = (entries, folder) => {
        return entries.map(entry => ({ from: entry, to: joinPath(folder, fileName(entry)) }));
    };

    /**
     * Moves content of the folders to their parent folders
     */
    const flattenFolders = (filePaths, folders) => {
        return filePaths.map((path) => {
            let newPath = fileName(path);
            for (let folder = parentPath(path); folder !== ""; folder = parentPath(folder)) {
                if (!folders.includes(folder))
                    newPath = joinPath(fileName(folder), newPath);
            }
            return newPath;
        });
    };

    const findRootFolder = (filePaths) => {
        if ((filePaths.length === 0) || !filePaths[0].includes("/"))
            return "";

        const rootFolder = filePaths[0].substring(0, filePaths[0].indexOf("/"));
        return filePaths.every(path => hasAncestor(path, rootFolder)) ? rootFolder : "";
    };

    const applyContentLayout = (originalFilePaths, contentLayout, torrentName) => {
        const rootFolder = findRootFolder(originalFilePaths);
        switch (contentLayout) {
            case "Subfolder": {
                if ((originalFilePaths.length === 0) || (rootFolder !== ""))
                    break;

                const newRootFolder = (originalFilePaths.length > 1) ? toValidFileName(torrentName) : removeExtension(originalFilePaths[0]);
                return originalFilePaths.map(path => joinPath(newRootFolder, path));
            }
            case "NoSubfolder":
                if (rootFolder !== "")
                    return originalFilePaths.map(path => path.substring(rootFolder.length + 1));
                break;
        }

        return [...originalFilePaths];
    };

    /**
     * Returns name of the single top-level folder, or name of the single file without its extension,
     * or `null` if there are several top-level entries
     */
    const title = (filePaths) => {
        const rootFolder = findRootFolder(filePaths);
        if (rootFolder !== "")
            return rootFolder;

        return (filePaths.length === 1) ? removeExtension(filePaths[0]) : null;
    };

    /**
     * Renames the single top-level entry along with the files directly in it that are named after it
     * @returns {{filePaths: string[], error: string}} the paths are unchanged in case of error
     */
    const changeTitle = (filePaths, newTitle) => {
        const oldTitle = title(filePaths);
        if (oldTitle === null)
            return { filePaths: filePaths, error: "QBT_TR(There is no single top-level file or folder.)QBT_TR[CONTEXT=FilePaths]" };

        if (!isValidFileName(newTitle))
            return { filePaths: filePaths, error: "QBT_TR(The name is invalid: '%1'.)QBT_TR[CONTEXT=FilePaths]".replace("%1", () => newTitle) };

        const rootFolder = findRootFolder(filePaths);
        let newFilePaths = [];
        if (rootFolder === "") {
            newFilePaths = [newTitle + extension(filePaths[0])];
        }
        else {
            let hasMatchingFiles = false;
            newFilePaths = filePaths.map((path) => {
                let subpath = path.substring(rootFolder.length + 1);
                if (!subpath.includes("/") && ((subpath === oldTitle) || subpath.startsWith(`${oldTitle}.`))) {
                    hasMatchingFiles = true;
                    subpath = newTitle + subpath.substring(oldTitle.length);
                }
                return joinPath(newTitle, subpath);
            });

            if (!hasMatchingFiles && (filePaths.length === 1) && (parentPath(filePaths[0]) === rootFolder))
                newFilePaths = [joinPath(newTitle, newTitle + extension(filePaths[0]))];
        }

        const error = check(newFilePaths);
        return { filePaths: (error === "") ? newFilePaths : filePaths, error: error };
    };

    return exports();
})();
Object.freeze(window.qBittorrent.FilePaths);
