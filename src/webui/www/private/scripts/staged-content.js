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
 * Content of the torrent whose changes aren't applied until the dialog is accepted
 */
window.qBittorrent ??= {};
window.qBittorrent.StagedContent ??= (() => {
    const exports = () => {
        return {
            getFilePaths: getFilePaths,
            applyName: applyName,
            getChangedName: getChangedName,
            getFilePriorities: getFilePriorities,
            hasNameError: hasNameError,
            init: init,
            resetFilePaths: resetFilePaths,
            setFilePaths: setFilePaths,
            setFiles: setFiles
        };
    };

    let table = null;
    let files = [];
    let nameInput = null;
    let nameErrorElement = null;
    let onNameChanged = () => {};
    // the state that is changed by editing the name
    let base = {
        files: [],
        isNameChanged: false,
        name: null
    };

    /**
     * @param {Object} options
     * @param {HTMLInputElement} options.nameInput - edits name of the single top-level entry
     * @param {HTMLElement} options.nameErrorElement
     * @param {() => void} options.onNameChanged - is called when the name or its validity is changed
     */
    const init = (torrentFilesTable, options) => {
        table = torrentFilesTable;
        ({ nameInput, nameErrorElement, onNameChanged } = options);
        nameInput.addEventListener("input", (event) => { applyName(); });
    };

    const updateFiles = (newFiles) => {
        files = newFiles;
        window.qBittorrent.TorrentContent.updateData(files);
    };

    const setFiles = (newFiles) => {
        updateFiles(newFiles);
        resetName();
    };

    /**
     * Makes the current file paths a starting point for the following changes of the name
     */
    const resetName = () => {
        const name = window.qBittorrent.FilePaths.title(getFilePaths());
        base = {
            files: files,
            // the name that is changed by the user is still in effect if other changes don't affect it
            isNameChanged: (name !== null) && (getChangedName() === name),
            name: name
        };

        nameInput.disabled = (name === null);
        nameInput.title = (name === null) ? "QBT_TR(The torrent has no single top-level file or folder)QBT_TR[CONTEXT=TorrentNameEdit]" : "";
        if (nameInput.value !== (name ?? ""))
            nameInput.value = name ?? "";
        setNameError("");
    };

    const setNameError = (error) => {
        nameErrorElement.textContent = error;
        onNameChanged();
    };

    const hasNameError = () => nameErrorElement.textContent !== "";

    /**
     * Returns `null` if the name isn't changed by the user
     */
    const getChangedName = () => {
        if ((base.name === null) || hasNameError() || (!base.isNameChanged && (nameInput.value === base.name)))
            return null;
        return nameInput.value;
    };

    /**
     * Renames the files according to the entered name
     */
    const applyName = () => {
        if (nameInput.disabled)
            return;

        const { filePaths, error } = window.qBittorrent.FilePaths.changeTitle(base.files.map(file => file.name), nameInput.value);
        const filePriorities = getFilePriorities();
        updateFiles(base.files.map((file, index) => ({
            ...file,
            name: filePaths[index],
            priority: filePriorities[index],
            highlighted: file.highlighted
                || (window.qBittorrent.Filesystem.fileName(filePaths[index]) !== window.qBittorrent.Filesystem.fileName(file.name))
        })));
        setNameError(error);
    };

    const getFilePaths = () => files.map(file => file.name);

    const getFilePriorities = () => {
        return table.getFileTreeArray()
            .filter(node => !node.isFolder)
            .sort((node1, node2) => (node1.fileId - node2.fileId))
            .map(node => node.priority);
    };

    const setFilePaths = (filePaths) => {
        // the table contains the priorities that are changed by the user
        const filePriorities = getFilePriorities();
        setFiles(files.map((file, index) => ({ ...file, name: filePaths[index], priority: filePriorities[index] })));
    };

    /**
     * Sets file paths and forgets about previous changes
     */
    const resetFilePaths = (filePaths) => {
        base.name = null;
        files = files.map(file => ({ ...file, highlighted: false }));
        setFilePaths(filePaths);
    };

    return exports();
})();
Object.freeze(window.qBittorrent.StagedContent);
