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

/**
 * Torrent that is marked as the source of merging,
 * so it can be merged into a torrent that isn't shown at the same time
 */
window.qBittorrent ??= {};
window.qBittorrent.MergeSource ??= (() => {
    const exports = () => {
        return {
            getHash: getHash,
            getName: getName,
            setHash: setHash,
            update: update
        };
    };

    let sourceHash = "";

    const getHash = () => sourceHash;

    const getName = () => torrentsTable.getRow(sourceHash)?.full_data.name ?? "";

    /**
     * @param {string} hash - empty if there is no marked torrent
     */
    const setHash = (hash) => {
        sourceHash = hash;
        update();
    };

    /**
     * Must be called when torrents are changed
     */
    const update = () => {
        if (torrentsTable.getRow(sourceHash) === undefined)
            sourceHash = "";

        const element = document.getElementById("mergeSource");
        const name = getName();
        element.classList.toggle("invisible", (sourceHash === ""));
        element.textContent = "QBT_TR(Merge source: %1)QBT_TR[CONTEXT=StatusBar]".replace("%1", () => name);
        element.title = name;
    };

    return exports();
})();
Object.freeze(window.qBittorrent.MergeSource);
