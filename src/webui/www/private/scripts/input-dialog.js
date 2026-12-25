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

window.qBittorrent ??= {};
window.qBittorrent.InputDialog ??= (() => {
    const exports = () => {
        return {
            open: open
        };
    };

    /**
     * Shows a modal dialog that checks the text while it is being entered
     * @param {Object} options
     * @param {string} options.title
     * @param {string} options.label
     * @param {string} options.value - initial text
     * @param {number} [options.selectionStart] - the text is selected starting from this position
     * @param {string[]} [options.completions]
     * @param {(text: string) => {isAcceptable: boolean, message: string}} options.check
     * @param {(text: string) => void} options.onAccepted
     */
    const open = ({ title, label, value, selectionStart = 0, completions = [], check, onAccepted }) => {
        const dialog = document.createElement("dialog");
        dialog.className = "inputDialog";

        const titleElement = document.createElement("h4");
        titleElement.textContent = title;

        const input = document.createElement("input");
        input.type = "text";
        input.value = value;
        input.autocomplete = "off";
        input.spellcheck = false;

        const labelElement = document.createElement("label");
        labelElement.append(label, input);

        const datalist = document.createElement("datalist");
        datalist.id = "inputDialogCompletions";
        for (const completion of completions) {
            const option = document.createElement("option");
            option.value = completion;
            datalist.append(option);
        }
        if (completions.length > 0)
            input.setAttribute("list", datalist.id);

        const message = document.createElement("div");
        message.className = "inputDialogMessage";
        message.setAttribute("role", "status");

        const okButton = document.createElement("button");
        okButton.type = "submit";
        okButton.textContent = "QBT_TR(OK)QBT_TR[CONTEXT=HttpServer]";

        const cancelButton = document.createElement("button");
        cancelButton.type = "button";
        cancelButton.textContent = "QBT_TR(Cancel)QBT_TR[CONTEXT=HttpServer]";
        cancelButton.addEventListener("click", (event) => { dialog.close(); });

        const buttons = document.createElement("div");
        buttons.className = "inputDialogButtons";
        buttons.append(okButton, cancelButton);

        const form = document.createElement("form");
        form.append(titleElement, labelElement, datalist, message, buttons);
        dialog.append(form);

        const update = () => {
            const result = check(input.value);
            okButton.disabled = !result.isAcceptable;
            message.textContent = result.message;
            message.classList.toggle("red", !result.isAcceptable);
            return result.isAcceptable;
        };

        input.addEventListener("input", (event) => { update(); });
        form.addEventListener("submit", (event) => {
            event.preventDefault();
            if (!update())
                return;

            dialog.close();
            onAccepted(input.value);
        });
        dialog.addEventListener("close", (event) => { dialog.remove(); });
        // the page has its own handlers of the same keys
        dialog.addEventListener("keydown", (event) => { event.stopPropagation(); });

        document.body.append(dialog);
        update();
        dialog.showModal();
        input.focus();
        input.setSelectionRange(selectionStart, input.value.length);
    };

    return exports();
})();
Object.freeze(window.qBittorrent.InputDialog);
