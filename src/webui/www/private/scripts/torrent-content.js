/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2025 Thomas Piccirello <thomas@piccirello.com>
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

window.qBittorrent ??= {};
window.qBittorrent.TorrentContent ??= (() => {
    const exports = () => {
        return {
            init: init,
            normalizePriority: normalizePriority,
            isFolder: isFolder,
            createDownloadCheckbox: createDownloadCheckbox,
            updateDownloadCheckbox: updateDownloadCheckbox,
            createPriorityCombo: createPriorityCombo,
            updatePriorityCombo: updatePriorityCombo,
            getFilePaths: getFilePaths,
            updateData: updateData,
            clearFilterInputTimer: clearFilterInputTimer
        };
    };

    let torrentFilesTable;
    const FilePriority = window.qBittorrent.FileTree.FilePriority;
    const TriState = window.qBittorrent.FileTree.TriState;
    let torrentFilesFilterInputTimer = -1;
    let onFilePriorityChanged = null;
    let changeFilePaths = null;
    let filePaths = [];

    const normalizePriority = (priority) => {
        priority = Number(priority);

        switch (priority) {
            case FilePriority.Ignored:
            case FilePriority.Normal:
            case FilePriority.High:
            case FilePriority.Maximum:
            case FilePriority.Mixed:
                return priority;
            default:
                return FilePriority.Normal;
        }
    };

    const triStateFromPriority = (priority) => {
        switch (normalizePriority(priority)) {
            case FilePriority.Ignored:
                return TriState.Unchecked;
            case FilePriority.Normal:
            case FilePriority.High:
            case FilePriority.Maximum:
                return TriState.Checked;
            case FilePriority.Mixed:
                return TriState.Partial;
        }
    };

    const isFolder = (fileId) => {
        return fileId === -1;
    };

    const getAllChildren = (id, fileId) => {
        const node = torrentFilesTable.getNode(id);
        const rowIds = [node.rowId];
        const fileIds = [node.fileId];

        const getChildFiles = (node) => {
            rowIds.push(node.rowId);
            fileIds.push(node.fileId);

            if (node.isFolder) {
                for (const child of node.children)
                    getChildFiles(child);
            }
        };

        for (const child of node.children)
            getChildFiles(child);

        return {
            rowIds: rowIds,
            fileIds: fileIds
        };
    };

    const fileCheckboxClicked = (e) => {
        e.stopPropagation();

        const checkbox = e.target;
        const priority = checkbox.checked ? FilePriority.Normal : FilePriority.Ignored;
        const id = checkbox.getAttribute("data-id");
        const fileId = Number(checkbox.getAttribute("data-file-id"));

        const rows = getAllChildren(id, fileId);

        setFilePriority(rows.rowIds, rows.fileIds, priority);
        updateParentFolder(id);
    };

    const fileComboboxChanged = (e) => {
        const combobox = e.target;
        const priority = combobox.value;
        const id = combobox.getAttribute("data-id");
        const fileId = Number(combobox.getAttribute("data-file-id"));

        const rows = getAllChildren(id, fileId);

        setFilePriority(rows.rowIds, rows.fileIds, priority);
        updateParentFolder(id);
    };

    const createDownloadCheckbox = (id, fileId, checked) => {
        const checkbox = document.createElement("input");
        checkbox.type = "checkbox";
        checkbox.setAttribute("data-id", id);
        checkbox.setAttribute("data-file-id", fileId);
        checkbox.addEventListener("click", (event) => fileCheckboxClicked(event));

        updateCheckbox(checkbox, checked);
        return checkbox;
    };

    const updateDownloadCheckbox = (checkbox, id, fileId, checked) => {
        checkbox.setAttribute("data-id", id);
        checkbox.setAttribute("data-file-id", fileId);
        updateCheckbox(checkbox, checked);
    };

    const updateCheckbox = (checkbox, checked) => {
        switch (checked) {
            case TriState.Checked:
                setCheckboxChecked(checkbox);
                break;
            case TriState.Unchecked:
                setCheckboxUnchecked(checkbox);
                break;
            case TriState.Partial:
                setCheckboxPartial(checkbox);
                break;
        }
    };

    const createPriorityCombo = (id, fileId, selectedPriority) => {
        const createOption = (priority, isSelected, text) => {
            const option = document.createElement("option");
            option.value = priority.toString();
            option.selected = isSelected;
            option.textContent = text;
            return option;
        };

        const select = document.createElement("select");
        select.setAttribute("data-id", id);
        select.setAttribute("data-file-id", fileId);
        select.classList.add("combo_priority");
        select.addEventListener("change", (event) => fileComboboxChanged(event));

        select.appendChild(createOption(FilePriority.Ignored, (FilePriority.Ignored === selectedPriority), "QBT_TR(Do not download)QBT_TR[CONTEXT=PropListDelegate]"));
        select.appendChild(createOption(FilePriority.Normal, (FilePriority.Normal === selectedPriority), "QBT_TR(Normal)QBT_TR[CONTEXT=PropListDelegate]"));
        select.appendChild(createOption(FilePriority.High, (FilePriority.High === selectedPriority), "QBT_TR(High)QBT_TR[CONTEXT=PropListDelegate]"));
        select.appendChild(createOption(FilePriority.Maximum, (FilePriority.Maximum === selectedPriority), "QBT_TR(Maximum)QBT_TR[CONTEXT=PropListDelegate]"));

        // "Mixed" priority is for display only; it shouldn't be selectable
        const mixedPriorityOption = createOption(FilePriority.Mixed, (FilePriority.Mixed === selectedPriority), "QBT_TR(Mixed)QBT_TR[CONTEXT=PropListDelegate]");
        mixedPriorityOption.disabled = true;
        select.appendChild(mixedPriorityOption);

        return select;
    };

    const updatePriorityCombo = (combobox, id, fileId, selectedPriority) => {
        combobox.setAttribute("data-id", id);
        combobox.setAttribute("data-file-id", fileId);
        if (normalizePriority(combobox.value) !== selectedPriority)
            selectComboboxPriority(combobox, normalizePriority(selectedPriority));
    };

    const selectComboboxPriority = (combobox, priority) => {
        const options = combobox.options;
        for (const option of options) {
            if (normalizePriority(option.value) === priority)
                option.selected = true;
            else
                option.selected = false;
        }

        combobox.value = priority;
    };

    const getComboboxPriority = (id) => {
        const node = torrentFilesTable.getNode(id.toString());
        return normalizePriority(node.priority);
    };

    const switchGlobalCheckboxState = (e) => {
        e.stopPropagation();

        const checkbox = e.target;
        const checked = (checkbox.state === TriState.Checked) ? TriState.Unchecked : TriState.Checked;
        if (checked === TriState.Unchecked)
            setCheckboxUnchecked(checkbox);
        else
            setCheckboxChecked(checkbox);

        const fileIds = [];
        const priority = (checkbox.state === TriState.Checked) ? FilePriority.Normal : FilePriority.Ignored;
        for (const row of torrentFilesTable.rows.values()) {
            const node = torrentFilesTable.getNode(row.rowId);
            if (onFilePriorityChanged && (node.priority !== priority))
                fileIds.push(node.fileId);
            node.priority = priority;
            node.checked = checked;
        }
        torrentFilesTable.updateTable(true);

        if (onFilePriorityChanged)
            onFilePriorityChanged(fileIds, priority);
    };

    const setCheckboxChecked = (checkbox) => {
        checkbox.state = TriState.Checked;
        checkbox.indeterminate = false;
        checkbox.checked = true;
    };

    const setCheckboxUnchecked = (checkbox) => {
        checkbox.state = TriState.Unchecked;
        checkbox.indeterminate = false;
        checkbox.checked = false;
    };

    const setCheckboxPartial = (checkbox) => {
        checkbox.state = TriState.Partial;
        checkbox.indeterminate = true;
    };

    const setFilePriority = (ids, fileIds, priority) => {
        priority = normalizePriority(priority);

        if (onFilePriorityChanged)
            onFilePriorityChanged(fileIds, priority);

        const nodes = ids.map((id) => {
            const node = torrentFilesTable.getNode(id.toString());
            node.priority = priority;
            node.checked = triStateFromPriority(priority);
            return node;
        });

        // must update all nodes above before recalculating
        for (const node of nodes)
            node.calculateRemaining();
    };

    const updateData = (files) => {
        filePaths = files.map(file => file.name);

        const rows = files.map((file, index) => {
            const ignore = (file.priority === FilePriority.Ignored);
            const row = {
                fileId: index,
                checked: (ignore ? TriState.Unchecked : TriState.Checked),
                fileName: file.name,
                name: window.qBittorrent.Filesystem.fileName(file.name),
                size: file.size,
                progress: window.qBittorrent.Misc.toFixedPointString((file.progress * 100), 1),
                priority: normalizePriority(file.priority),
                availability: file.availability,
                highlighted: file.highlighted ?? false
            };

            return row;
        });

        addRowsToTable(rows);
        torrentFilesTable.updateHeaderCheckbox();
    };

    // files are identified by their index and folders are identified by their path
    const folderKey = (path) => `${path}${window.qBittorrent.Filesystem.PathSeparator}`;

    /**
     * Returns the innermost folder first
     */
    const getParentFolders = (path) => {
        const folders = [];
        for (let folder = window.qBittorrent.Filesystem.folderName(path); folder !== ""; folder = window.qBittorrent.Filesystem.folderName(folder))
            folders.push(folder);
        return folders;
    };

    /**
     * Makes renamed folders keep their rows
     */
    const updateFolderKeys = (rows) => {
        const oldPaths = new Map(torrentFilesTable.getFileTreeArray().filter(node => !node.isFolder).map(node => [node.fileId, node.path]));
        const folders = new Set(rows.flatMap(row => getParentFolders(row.fileName)));

        for (const row of rows) {
            const oldPath = oldPaths.get(row.fileId);
            if ((oldPath === undefined) || (oldPath === row.fileName))
                continue;

            const newFolders = getParentFolders(row.fileName);
            for (const [i, oldFolder] of getParentFolders(oldPath).entries()) {
                if ((i < newFolders.length) && !folders.has(oldFolder))
                    torrentFilesTable.changeRowKey(folderKey(oldFolder), folderKey(newFolders[i]));
            }
        }
    };

    const addRowsToTable = (rows) => {
        const selectedFiles = torrentFilesTable.selectedRowsIds();
        updateFolderKeys(rows);

        const rootNode = new window.qBittorrent.FileTree.FolderNode();

        for (const row of rows) {
            const pathItems = row.fileName.split(window.qBittorrent.Filesystem.PathSeparator);

            pathItems.pop(); // remove last item (i.e. file name)
            let parent = rootNode;
            for (const folderName of pathItems) {
                if (folderName === ".unwanted")
                    continue;

                let folderNode = null;
                if (parent.children !== null) {
                    for (let i = 0; i < parent.children.length; ++i) {
                        const childFolder = parent.children[i];
                        if (childFolder.name === folderName) {
                            folderNode = childFolder;
                            break;
                        }
                    }
                }

                if (folderNode === null) {
                    folderNode = new window.qBittorrent.FileTree.FolderNode();
                    folderNode.path = (parent.path === "")
                        ? folderName
                        : [parent.path, folderName].join(window.qBittorrent.Filesystem.PathSeparator);
                    folderNode.name = folderName;
                    folderNode.rowId = torrentFilesTable.getRowIdByKey(folderKey(folderNode.path));
                    folderNode.root = parent;
                    parent.addChild(folderNode);
                }

                parent = folderNode;
            }

            const isChecked = row.checked ? TriState.Checked : TriState.Unchecked;
            const childNode = new window.qBittorrent.FileTree.FileNode();
            childNode.name = row.name;
            childNode.path = row.fileName;
            childNode.rowId = torrentFilesTable.getRowIdByKey(row.fileId);
            childNode.fileId = row.fileId;
            childNode.size = row.size;
            childNode.checked = isChecked;
            childNode.progress = row.progress;
            childNode.priority = row.priority;
            childNode.availability = row.availability;
            childNode.highlighted = row.highlighted;
            childNode.root = parent;
            parent.addChild(childNode);
        }

        torrentFilesTable.populateTable(rootNode);
        torrentFilesTable.updateTable();

        const remainingSelectedFiles = selectedFiles.filter(rowId => torrentFilesTable.getNode(rowId) !== null);
        if (remainingSelectedFiles.length > 0)
            torrentFilesTable.reselectRows(remainingSelectedFiles);
    };

    const getFilePaths = () => [...filePaths];

    const getSelectedEntries = () => {
        const nodes = torrentFilesTable.selectedRowsIds().map(rowId => torrentFilesTable.getNode(rowId));
        return window.qBittorrent.FilePaths.topmostEntries(nodes.map(node => node.path));
    };

    /**
     * @param {(text: string) => {from: string, to: string}[]} getMoves - returns changes that correspond to the entered text
     */
    const openMoveDialog = (options, getMoves) => {
        window.qBittorrent.InputDialog.open({
            ...options,
            check: (text) => {
                const newFilePaths = window.qBittorrent.FilePaths.moveEntries(filePaths, getMoves(text));
                const changedFilesCount = newFilePaths.filter((path, index) => path !== filePaths[index]).length;
                if (changedFilesCount === 0)
                    return { isAcceptable: false, message: "" };

                const error = window.qBittorrent.FilePaths.check(newFilePaths);
                if (error !== "")
                    return { isAcceptable: false, message: error };

                return {
                    isAcceptable: true,
                    message: "QBT_TR(%1 file(s) will be moved.)QBT_TR[CONTEXT=TorrentContentWidget]".replace("%1", changedFilesCount)
                };
            },
            onAccepted: (text) => {
                changeFilePaths(window.qBittorrent.FilePaths.moveEntries(filePaths, getMoves(text)));
            }
        });
    };

    const moveSelectedEntries = () => {
        const FilePaths = window.qBittorrent.FilePaths;
        const entries = getSelectedEntries();
        if (entries.length === 0)
            return;

        // single entry gets the path that is entered by the user, several ones are moved into the entered folder
        const isSingleEntry = (entries.length === 1);
        const value = isSingleEntry ? entries[0] : (FilePaths.commonParent(entries) ?? "");
        openMoveDialog({
            title: "QBT_TR(Move)QBT_TR[CONTEXT=TorrentContentWidget]",
            label: isSingleEntry
                ? "QBT_TR(New path:)QBT_TR[CONTEXT=TorrentContentWidget]"
                : "QBT_TR(Move into folder (empty for the top level):)QBT_TR[CONTEXT=TorrentContentWidget]",
            value: value,
            selectionStart: isSingleEntry ? (value.length - window.qBittorrent.Filesystem.fileName(value).length) : 0,
            completions: [...new Set(filePaths.flatMap(path => getParentFolders(path)))].map(folderKey).sort()
        }, (text) => {
            const path = FilePaths.normalize(text);
            if (!isSingleEntry || text.endsWith(window.qBittorrent.Filesystem.PathSeparator))
                return FilePaths.movesIntoFolder(entries, path);
            return [{ from: entries[0], to: path }];
        });
    };

    const flattenSelectedFolders = () => {
        const folders = torrentFilesTable.selectedRowsIds().map(rowId => torrentFilesTable.getNode(rowId).path);
        const newFilePaths = window.qBittorrent.FilePaths.flattenFolders(filePaths, folders);
        const error = window.qBittorrent.FilePaths.check(newFilePaths);
        if (error === "")
            changeFilePaths(newFilePaths);
        else
            alert(error);
    };

    const extractSelectedEntries = () => {
        const FilePaths = window.qBittorrent.FilePaths;
        const entries = getSelectedEntries();
        const parentPath = FilePaths.commonParent(entries);
        if (parentPath === null)
            return;

        const isSingleFile = (entries.length === 1) && filePaths.includes(entries[0]);
        const fileName = window.qBittorrent.Filesystem.fileName(entries[0]);
        openMoveDialog({
            title: "QBT_TR(Extract into subfolder)QBT_TR[CONTEXT=TorrentContentWidget]",
            label: "QBT_TR(Subfolder name:)QBT_TR[CONTEXT=TorrentContentWidget]",
            value: isSingleFile ? fileName.substring(0, fileName.length - FilePaths.extension(fileName).length) : ""
        }, (text) => {
            const folder = FilePaths.normalize(text);
            if ((folder === "") || folder.startsWith(window.qBittorrent.Filesystem.PathSeparator))
                return [];
            return FilePaths.movesIntoFolder(entries, ((parentPath === "") ? folder : (folderKey(parentPath) + folder)));
        });
    };

    const filesPriorityMenuClicked = (priority) => {
        const selectedRows = torrentFilesTable.selectedRowsIds();
        if (selectedRows.length === 0)
            return;

        const rowIds = [];
        const fileIds = [];
        for (const rowId of selectedRows) {
            rowIds.push(rowId);
            fileIds.push(Number(torrentFilesTable.getRowFileId(rowId)));
        }

        const uniqueRowIds = new Set();
        const uniqueFileIds = new Set();
        for (const [i, rowId] of rowIds.entries()) {
            const rows = getAllChildren(rowId, fileIds[i]);
            for (const rowId of rows.rowIds)
                uniqueRowIds.add(rowId);
            for (const fileId of rows.fileIds)
                uniqueFileIds.add(fileId);
        }

        setFilePriority([...uniqueRowIds.keys()], [...uniqueFileIds.keys()], priority);
        for (const id of rowIds)
            updateParentFolder(id);
    };

    const updateParentFolder = (id) => {
        const updateComplete = () => {
            // we've finished recursing
            torrentFilesTable.updateHeaderCheckbox();
            torrentFilesTable.calculateRemaining();
            torrentFilesTable.updateTable(true);
        };

        const node = torrentFilesTable.getNode(id);
        const parent = node.parent;
        if (parent === torrentFilesTable.getRoot()) {
            updateComplete();
            return;
        }

        const siblings = parent.children;

        let checkedCount = 0;
        let uncheckedCount = 0;
        let indeterminateCount = 0;
        let desiredComboboxPriority = null;
        for (const sibling of siblings) {
            switch (sibling.checked) {
                case TriState.Checked:
                    ++checkedCount;
                    break;
                case TriState.Unchecked:
                    ++uncheckedCount;
                    break;
                case TriState.Partial:
                    ++indeterminateCount;
                    break;
            }

            if (desiredComboboxPriority === null)
                desiredComboboxPriority = getComboboxPriority(sibling.rowId);
            else if (desiredComboboxPriority !== getComboboxPriority(sibling.rowId))
                desiredComboboxPriority = FilePriority.Mixed;
        }

        const currentCheckboxState = parent.checked;
        let desiredCheckboxState = TriState.Unchecked;
        if ((indeterminateCount > 0) || ((checkedCount > 0) && (uncheckedCount > 0)))
            desiredCheckboxState = TriState.Partial;
        else if (checkedCount > 0)
            desiredCheckboxState = TriState.Checked;

        const currentComboboxPriority = getComboboxPriority(parent.rowId);
        if ((currentCheckboxState !== desiredCheckboxState) || (currentComboboxPriority !== desiredComboboxPriority)) {
            const node = torrentFilesTable.getNode(parent.rowId.toString());
            node.priority = desiredComboboxPriority;
            node.checked = desiredCheckboxState;

            updateParentFolder(parent.rowId);
        }
        else {
            updateComplete();
        }
    };

    const init = (tableId, tableClass, onFilePriorityChangedHandler = undefined, onFileRenameHandler = undefined, changeFilePathsHandler = undefined) => {
        if (onFilePriorityChangedHandler !== undefined)
            onFilePriorityChanged = onFilePriorityChangedHandler;
        if (changeFilePathsHandler !== undefined)
            changeFilePaths = changeFilePathsHandler;

        torrentFilesTable = new tableClass();

        const torrentFilesContextMenu = new window.qBittorrent.ContextMenu.ContextMenu({
            targets: `#${tableId} tbody tr`,
            menu: "torrentFilesMenu",
            actions: {
                Rename: (element, ref) => {
                    if (onFileRenameHandler !== undefined) {
                        const nodes = torrentFilesTable.selectedRowsIds().map(row => torrentFilesTable.getNode(row));
                        onFileRenameHandler(torrentFilesTable.selectedRows, nodes);
                    }
                },
                Move: (element, ref) => {
                    moveSelectedEntries();
                },
                Flatten: (element, ref) => {
                    flattenSelectedFolders();
                },
                Extract: (element, ref) => {
                    extractSelectedEntries();
                },
                Download: async (element, ref) => {
                    for (const url of getSelectedFilesURL()) {
                        await window.qBittorrent.Misc.downloadFileStream(url);

                        // https://stackoverflow.com/questions/53560991/automatic-file-downloads-limited-to-10-files-on-chrome-browser
                        await window.qBittorrent.Misc.sleep(1000);
                    }
                },
                CopyPath: async (element, ref) => {
                    const torrentID = torrentsTable.getCurrentTorrentID();
                    const torrentRow = torrentsTable.getRow(torrentID);
                    const savePath = torrentsTable.getRowData(torrentRow, true).save_path;

                    const files = [];
                    for (const rowID of torrentFilesTable.selectedRowsIds()) {
                        const names = [];
                        for (let node = torrentFilesTable.getNode(rowID);; node = node.parent) {
                            names.push(node.name);
                            if (node.depth <= 0)
                                break;
                        }
                        names.push(savePath);
                        names.reverse();

                        files.push(names.join(window.qBittorrent.Filesystem.getServerPathSeparator()));
                    }

                    await clipboardCopy(files.join("\n"));
                },
                CopyDownloadURL: async (element, ref) => {
                    const url = getSelectedFilesURL().join("\n");
                    await clipboardCopy(url);
                },
                FilePrioIgnore: (element, ref) => {
                    filesPriorityMenuClicked(FilePriority.Ignored);
                },
                FilePrioNormal: (element, ref) => {
                    filesPriorityMenuClicked(FilePriority.Normal);
                },
                FilePrioHigh: (element, ref) => {
                    filesPriorityMenuClicked(FilePriority.High);
                },
                FilePrioMaximum: (element, ref) => {
                    filesPriorityMenuClicked(FilePriority.Maximum);
                }
            },
            offsets: {
                x: 0,
                y: 2
            },
            onShow: function() {
                let hasFolder = false;
                let hasFile = false;
                let isAllComplete = true;
                for (const rowID of torrentFilesTable.selectedRowsIds()) {
                    const node = torrentFilesTable.getNode(rowID);
                    const isFullyDownloaded = node.progress >= 100;

                    if (node.isFolder)
                        hasFolder = true;
                    else
                        hasFile = true;
                    if (!isFullyDownloaded)
                        isAllComplete = false;
                }

                this.setEnabled("Flatten", (hasFolder && !hasFile));
                this.setEnabled("Extract", (window.qBittorrent.FilePaths.commonParent(getSelectedEntries()) !== null));

                // add torrent file list doesn't have "CopyDownloadURL", "Download" actions yet
                if (torrentFilesTable.constructor.name === "AddTorrentFilesTable")
                    return;

                const fileOnlyActions = ["CopyDownloadURL", "Download"];
                if (hasFolder) {
                    for (const action of fileOnlyActions) {
                        this.setEnabled(action, false)
                            .setTooltip(action, "QBT_TR(Not available for folders)QBT_TR[CONTEXT=TorrentContent]");
                    }
                }
                else {
                    // only files are selected
                    for (const action of fileOnlyActions) {
                        this.setEnabled(action, isAllComplete)
                            .setTooltip(action, (isAllComplete ? "" : "QBT_TR(Unavailable until all selected files are downloaded)QBT_TR[CONTEXT=TorrentContent]"));
                    }
                }
            }
        });

        torrentFilesTable.setup(tableId, "torrentFilesTableFixedHeaderDiv", torrentFilesContextMenu);
        torrentFilesTable.headerCheckboxClickHandler = switchGlobalCheckboxState;
        torrentFilesTable.injectHeaderCheckbox();

        // default sort by name column
        if (torrentFilesTable.getSortedColumn() === null)
            torrentFilesTable.setSortedColumn("name");

        // listen for changes to torrentFilesFilterInput
        document.getElementById("torrentFilesFilterInput").addEventListener("input", (event) => {
            clearTimeout(torrentFilesFilterInputTimer);
            torrentFilesFilterInputTimer = -1;

            const value = document.getElementById("torrentFilesFilterInput").value;
            torrentFilesTable.setFilter(value);

            torrentFilesFilterInputTimer = setTimeout(() => {
                torrentFilesFilterInputTimer = -1;

                torrentFilesTable.updateTable();

                if (value.trim() === "")
                    torrentFilesTable.collapseAllNodes();
                else
                    torrentFilesTable.expandAllNodes();
            }, window.qBittorrent.Misc.FILTER_INPUT_DELAY);
        });

        return torrentFilesTable;
    };

    const clearFilterInputTimer = () => {
        clearTimeout(torrentFilesFilterInputTimer);
        torrentFilesFilterInputTimer = -1;
    };

    const getSelectedFilesURL = () => {
        const torrentID = torrentsTable.getCurrentTorrentID();
        if (torrentID.length === 0)
            return [];

        const urls = [];
        for (const rowId of torrentFilesTable.selectedRowsIds()) {
            const node = torrentFilesTable.getNode(rowId);
            const url = new URL("api/v2/torrents/downloadFile", window.location);
            url.search = new URLSearchParams({
                hash: torrentID,
                file: node.fileId
            });
            urls.push(url.toString());
        }
        return urls;
    };

    return exports();
})();
Object.freeze(window.qBittorrent.TorrentContent);
