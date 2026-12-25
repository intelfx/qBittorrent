/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2022-2026  Vladimir Golovnev <glassez@yandex.ru>
 * Copyright (C) 2014  Ivan Sorokin <vanyacpp@gmail.com>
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

#include "torrentcontentwidget.h"

#include <algorithm>
#include <optional>
#include <utility>

#include <QApplication>
#include <QClipboard>
#include <QCompleter>
#include <QDir>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QModelIndexList>
#include <QPainter>
#include <QShortcut>
#include <QWheelEvent>

#include "base/bittorrent/torrentcontenthandler.h"
#include "base/exceptions.h"
#include "base/global.h"
#include "base/path.h"
#include "base/utils/string.h"
#include "autoexpandabledialog.h"
#include "checkedinputdialog.h"
#include "raisedmessagebox.h"
#include "torrentcontentfiltermodel.h"
#include "torrentcontentitemdelegate.h"
#include "torrentcontentlayoutdialog.h"
#include "torrentcontentmodel.h"
#include "torrentcontentmodelitem.h"
#include "uithememanager.h"
#include "utils.h"

#ifdef Q_OS_MACOS
#include "gui/macutilities.h"
#endif

namespace
{
    QList<QPersistentModelIndex> toPersistentIndexes(const QModelIndexList &indexes)
    {
        QList<QPersistentModelIndex> persistentIndexes;
        persistentIndexes.reserve(indexes.size());
        for (const QModelIndex &index : indexes)
            persistentIndexes.emplaceBack(index);

        return persistentIndexes;
    }
}

TorrentContentWidget::TorrentContentWidget(QWidget *parent)
    : QTreeView(parent)
{
    setDragDropMode(QAbstractItemView::DragOnly);
    setDragEnabled(false);
    setSelectionMode(QAbstractItemView::MultiSelection);
    setExpandsOnDoubleClick(false);
    setSortingEnabled(true);
    setUniformRowHeights(true);
    header()->setSortIndicator(0, Qt::AscendingOrder);
    header()->setFirstSectionMovable(true);
    header()->setContextMenuPolicy(Qt::CustomContextMenu);

    m_model = new TorrentContentModel(this);
    connect(m_model, &TorrentContentModel::renameFailed, this, [this](const QString &errorMessage)
    {
        RaisedMessageBox::warning(this, tr("Rename error"), errorMessage, QMessageBox::Ok);
    });

    m_filterModel = new TorrentContentFilterModel(this);
    m_filterModel->setSourceModel(m_model);
    QTreeView::setModel(m_filterModel);

    auto *itemDelegate = new TorrentContentItemDelegate(this);
    setItemDelegate(itemDelegate);

    connect(this, &QAbstractItemView::clicked, this, qOverload<const QModelIndex &>(&QAbstractItemView::edit));
    connect(this, &QAbstractItemView::doubleClicked, this, &TorrentContentWidget::onItemDoubleClicked);
    connect(this, &QWidget::customContextMenuRequested, this, &TorrentContentWidget::displayContextMenu);
    connect(header(), &QWidget::customContextMenuRequested, this, &TorrentContentWidget::displayColumnHeaderMenu);
    connect(header(), &QHeaderView::sectionMoved, this, &TorrentContentWidget::stateChanged);
    connect(header(), &QHeaderView::sectionResized, this, &TorrentContentWidget::stateChanged);
    connect(header(), &QHeaderView::sortIndicatorChanged, this, &TorrentContentWidget::stateChanged);

    const auto *renameFileHotkey = new QShortcut(Qt::Key_F2, this, nullptr, nullptr, Qt::WidgetShortcut);
    connect(renameFileHotkey, &QShortcut::activated, this, &TorrentContentWidget::renameSelectedFile);

    connect(model(), &QAbstractItemModel::modelReset, this, &TorrentContentWidget::expandRecursively);
}

void TorrentContentWidget::setContentHandler(BitTorrent::TorrentContentHandler *contentHandler)
{
    if (BitTorrent::TorrentContentHandler *oldContentHandler = m_model->contentHandler())
        oldContentHandler->disconnect(this);
    m_entriesToSelect.clear();

    m_model->setContentHandler(contentHandler);
    if (!contentHandler)
        return;

    // The model has to be connected first so its items are already updated when these signals are handled
    connect(contentHandler, &BitTorrent::TorrentContentHandler::filePathsChanged, this, &TorrentContentWidget::selectMovedEntries);
    connect(contentHandler, &BitTorrent::TorrentContentHandler::filePathsChangeFailed, this, [this] { m_entriesToSelect.clear(); });
}

BitTorrent::TorrentContentHandler *TorrentContentWidget::contentHandler() const
{
    return m_model->contentHandler();
}

void TorrentContentWidget::refresh()
{
    setUpdatesEnabled(false);
    m_model->refresh();
    setUpdatesEnabled(true);
}

bool TorrentContentWidget::openByEnterKey() const
{
    return m_openFileHotkeyEnter;
}

void TorrentContentWidget::setOpenByEnterKey(const bool value)
{
    if (value == openByEnterKey())
        return;

    if (value)
    {
        m_openFileHotkeyReturn = new QShortcut(Qt::Key_Return, this, nullptr, nullptr, Qt::WidgetShortcut);
        connect(m_openFileHotkeyReturn, &QShortcut::activated, this, &TorrentContentWidget::openSelectedFile);
        m_openFileHotkeyEnter = new QShortcut(Qt::Key_Enter, this, nullptr, nullptr, Qt::WidgetShortcut);
        connect(m_openFileHotkeyEnter, &QShortcut::activated, this, &TorrentContentWidget::openSelectedFile);
    }
    else
    {
        delete m_openFileHotkeyEnter;
        m_openFileHotkeyEnter = nullptr;
        delete m_openFileHotkeyReturn;
        m_openFileHotkeyReturn = nullptr;
    }
}

TorrentContentWidget::DoubleClickAction TorrentContentWidget::doubleClickAction() const
{
    return m_doubleClickAction;
}

void TorrentContentWidget::setDoubleClickAction(DoubleClickAction action)
{
    m_doubleClickAction = action;
}

TorrentContentWidget::ColumnsVisibilityMode TorrentContentWidget::columnsVisibilityMode() const
{
    return m_columnsVisibilityMode;
}

void TorrentContentWidget::setColumnsVisibilityMode(ColumnsVisibilityMode mode)
{
    m_columnsVisibilityMode = mode;
}

int TorrentContentWidget::getFileIndex(const QModelIndex &index) const
{
    return m_filterModel->getFileIndex(index);
}

Path TorrentContentWidget::getItemPath(const QModelIndex &index) const
{
    Path path;
    for (QModelIndex i = index; i.isValid(); i = i.parent())
        path = Path(i.data().toString()) / path;
    return path;
}

void TorrentContentWidget::setFilterPattern(const QString &patternText, const FilterPatternFormat format)
{
    if (format == FilterPatternFormat::PlainText)
    {
        m_filterModel->setFilterFixedString(patternText);
        m_filterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    }
    else
    {
        const QString pattern = ((format == FilterPatternFormat::Regex)
                ? patternText : Utils::String::wildcardToRegexPattern(patternText));
        m_filterModel->setFilterRegularExpression(QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption));
    }

    if (patternText.isEmpty())
    {
        collapseAll();
        expand(m_filterModel->index(0, 0));
    }
    else
    {
        expandAll();
    }
}

void TorrentContentWidget::checkAll()
{
    for (int i = 0; i < model()->rowCount(); ++i)
        model()->setData(model()->index(i, TorrentContentModelItem::COL_NAME), Qt::Checked, Qt::CheckStateRole);
}

void TorrentContentWidget::checkNone()
{
    for (int i = 0; i < model()->rowCount(); ++i)
        model()->setData(model()->index(i, TorrentContentModelItem::COL_NAME), Qt::Unchecked, Qt::CheckStateRole);
}

QSet<int> TorrentContentWidget::highlightedFiles() const
{
    return m_model->highlightedFiles();
}

void TorrentContentWidget::setHighlightedFiles(const QSet<int> &fileIndexes)
{
    m_model->setHighlightedFiles(fileIndexes);
}

void TorrentContentWidget::setContentDragAllowed(const bool allowed)
{
    m_contentDragAllowed = allowed;
}

void TorrentContentWidget::setContentDragEnabled(const bool enabled)
{
    m_contentDragEnabled = enabled;
}

void TorrentContentWidget::mousePressEvent(QMouseEvent *event)
{
    if (m_contentDragAllowed)
    {
        const bool hasAlt = event->modifiers().testFlag(Qt::AltModifier);
        setDragEnabled(hasAlt ? !m_contentDragEnabled : m_contentDragEnabled);
    }

    QTreeView::mousePressEvent(event);
}

void TorrentContentWidget::keyPressEvent(QKeyEvent *event)
{
    if ((event->key() != Qt::Key_Space) && (event->key() != Qt::Key_Select))
    {
        QTreeView::keyPressEvent(event);
        return;
    }

    event->accept();

    const QVariant value = currentNameCell().data(Qt::CheckStateRole);
    if (!value.isValid())
    {
        Q_ASSERT(false);
        return;
    }

    const Qt::CheckState state = (static_cast<Qt::CheckState>(value.toInt()) == Qt::Checked)
                                 ? Qt::Unchecked : Qt::Checked;
    const QList<QPersistentModelIndex> selection = toPersistentIndexes(selectionModel()->selectedRows(TorrentContentModelItem::COL_NAME));

    for (const QPersistentModelIndex &index : selection)
        model()->setData(index, state, Qt::CheckStateRole);
}

void TorrentContentWidget::renameSelectedFile()
{
    const QModelIndexList selectedIndexes = selectionModel()->selectedRows(0);
    if (selectedIndexes.size() != 1)
        return;

    const QPersistentModelIndex modelIndex = selectedIndexes.first();
    if (!modelIndex.isValid())
        return;

    // Ask for new name
    const bool isFile = (m_filterModel->itemType(modelIndex) == TorrentContentModelItem::FileType);
    bool ok = false;
    QString newName = AutoExpandableDialog::getText(this, tr("Renaming"), tr("New name:"), QLineEdit::Normal
            , modelIndex.data().toString(), &ok, isFile).trimmed();
    if (!ok || !modelIndex.isValid())
        return;

    model()->setData(modelIndex, newName);
}

PathList TorrentContentWidget::selectedEntries() const
{
    PathList entries;
    for (const QModelIndex &index : asConst(selectionModel()->selectedRows(Name)))
        entries.append(getItemPath(index));

    return BitTorrent::FilePaths::topmostEntries(entries);
}

bool TorrentContentWidget::changeFilePaths(const PathList &newFilePaths, const PathList &entriesToSelect)
{
    m_entriesToSelect = entriesToSelect;
    try
    {
        contentHandler()->setFilePaths(newFilePaths);
    }
    catch (const RuntimeError &error)
    {
        m_entriesToSelect.clear();
        RaisedMessageBox::warning(this, tr("Rename error"), error.message(), QMessageBox::Ok);
        return false;
    }

    return true;
}

void TorrentContentWidget::selectMovedEntries()
{
    const PathList entries = std::exchange(m_entriesToSelect, {});
    if (entries.isEmpty())
        return;

    clearSelection();
    bool isFirst = true;
    for (const Path &entry : entries)
    {
        const QModelIndex index = m_filterModel->mapFromSource(m_model->index(entry));
        if (!index.isValid())
            continue;

        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent())
            expand(parent);

        if (isFirst)
        {
            selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
            scrollTo(index);
            isFirst = false;
        }
        selectionModel()->select(index, (QItemSelectionModel::Select | QItemSelectionModel::Rows));
    }
}

void TorrentContentWidget::openMoveDialog(const QString &title, const QString &label, const QString &text
        , const std::function<QList<BitTorrent::FilePaths::EntryMove> (const QString &text)> &getMoves
        , const std::function<void (QLineEdit *lineEdit)> &setupLineEdit)
{
    const auto check = [this, getMoves](const QString &text) -> CheckedInputDialog::CheckResult
    {
        const PathList filePaths = contentHandler()->filePaths();
        const PathList newFilePaths = BitTorrent::FilePaths::moveEntries(filePaths, getMoves(text));

        int changedFilesCount = 0;
        for (qsizetype i = 0; i < filePaths.size(); ++i)
        {
            if (filePaths.at(i).data() != newFilePaths.at(i).data())
                ++changedFilesCount;
        }

        if (changedFilesCount == 0)
            return {};

        if (const auto result = BitTorrent::FilePaths::check(newFilePaths); !result)
            return {.isAcceptable = false, .message = result.error()};

        return {.isAcceptable = true, .message = tr("%n file(s) will be moved.", nullptr, changedFilesCount)};
    };

    auto *dialog = new CheckedInputDialog(title, label, text, check, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    setupLineEdit(dialog->lineEdit());
    // The dialog refers to the current content
    connect(m_model, &QAbstractItemModel::modelAboutToBeReset, dialog, &QDialog::reject);
    connect(dialog, &QDialog::accepted, this, [this, dialog, getMoves]
    {
        const QList<BitTorrent::FilePaths::EntryMove> moves = getMoves(dialog->text());
        PathList entriesToSelect;
        for (const BitTorrent::FilePaths::EntryMove &move : moves)
            entriesToSelect.append(move.to);

        changeFilePaths(BitTorrent::FilePaths::moveEntries(contentHandler()->filePaths(), moves), entriesToSelect);
    });
    dialog->open();
}

void TorrentContentWidget::moveSelectedEntries()
{
    const PathList entries = selectedEntries();
    if (entries.isEmpty())
        return;

    // Single entry gets the path that is entered by the user, several ones are moved into the entered folder
    const bool isSingleEntry = (entries.size() == 1);
    const auto getMoves = [entries, isSingleEntry](const QString &text) -> QList<BitTorrent::FilePaths::EntryMove>
    {
        const Path path {text};
        if (!isSingleEntry || text.endsWith(u'/'))
            return BitTorrent::FilePaths::movesIntoFolder(entries, path);

        return {{.from = entries.first(), .to = path}};
    };

    const auto setupLineEdit = [this, entries, isSingleEntry](QLineEdit *lineEdit)
    {
        QSet<QString> folders;
        for (const Path &filePath : asConst(contentHandler()->filePaths()))
        {
            for (Path folder = filePath.parentPath(); !folder.isEmpty(); folder = folder.parentPath())
                folders.insert(folder.data() + u'/');
        }

        QStringList completions {folders.cbegin(), folders.cend()};
        completions.sort();
        lineEdit->setCompleter(new QCompleter(completions, lineEdit));

        if (isSingleEntry)
        {
            const auto nameLength = static_cast<int>(entries.first().filename().size());
            lineEdit->setSelection((lineEdit->text().size() - nameLength), nameLength);
        }
    };

    openMoveDialog(tr("Move")
            , (isSingleEntry ? tr("New path:") : tr("Move into folder (empty for the top level):"))
            , (isSingleEntry ? entries.first() : BitTorrent::FilePaths::commonParent(entries).value_or(Path())).data()
            , getMoves, setupLineEdit);
}

void TorrentContentWidget::flattenSelectedFolders()
{
    const QModelIndexList selectedRows = selectionModel()->selectedRows(Name);
    PathList folders;
    for (const QModelIndex &index : selectedRows)
        folders.append(getItemPath(index));

    changeFilePaths(BitTorrent::FilePaths::flattenFolders(contentHandler()->filePaths(), folders), {});
}

void TorrentContentWidget::extractSelectedEntries()
{
    const PathList entries = selectedEntries();
    const std::optional<Path> parentPath = BitTorrent::FilePaths::commonParent(entries);
    if (!parentPath)
        return;

    const auto getMoves = [entries, parentPath = *parentPath](const QString &text) -> QList<BitTorrent::FilePaths::EntryMove>
    {
        const Path folder {text};
        if (folder.isEmpty() || folder.isAbsolute())
            return {};

        return BitTorrent::FilePaths::movesIntoFolder(entries, (parentPath / folder));
    };

    const bool isSingleFile = (entries.size() == 1)
            && (m_model->itemType(m_model->index(entries.first())) == TorrentContentModelItem::FileType);
    openMoveDialog(tr("Extract into subfolder"), tr("Subfolder name:")
            , (isSingleFile ? Path(entries.first().filename()).removedExtension().data() : QString())
            , getMoves, [](QLineEdit *) {});
}

void TorrentContentWidget::batchRenameFiles()
{
    const QModelIndexList selectedRows = selectionModel()->selectedRows();
    QSet<int> fileIndexes;
    for (const QModelIndex &rowIndex : selectedRows)
        fileIndexes.unite(m_filterModel->getFileIndexes(rowIndex));

    auto *dialog = new TorrentContentLayoutDialog(m_model->contentHandler(), fileIndexes, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_model->contentHandler(), &QObject::destroyed, dialog, &QDialog::reject);
    dialog->open();
}

void TorrentContentWidget::applyPriorities(const BitTorrent::DownloadPriority priority)
{
    const QList<QPersistentModelIndex> selectedRows = toPersistentIndexes(selectionModel()->selectedRows(Priority));
    for (const QPersistentModelIndex &index : selectedRows)
    {
        model()->setData(index, static_cast<int>(priority));
    }
}

void TorrentContentWidget::applyPrioritiesByOrder()
{
    // Equally distribute the selected items into groups and for each group assign
    // a download priority that will apply to each item. The number of groups depends on how
    // many "download priority" are available to be assigned

    const QList<QPersistentModelIndex> selectedRows = toPersistentIndexes(selectionModel()->selectedRows(Priority));

    const qsizetype priorityGroups = 3;
    const auto priorityGroupSize = std::max<qsizetype>((selectedRows.length() / priorityGroups), 1);

    for (qsizetype i = 0; i < selectedRows.length(); ++i)
    {
        auto priority = BitTorrent::DownloadPriority::Ignored;
        switch (i / priorityGroupSize)
        {
        case 0:
            priority = BitTorrent::DownloadPriority::Maximum;
            break;
        case 1:
            priority = BitTorrent::DownloadPriority::High;
            break;
        default:
        case 2:
            priority = BitTorrent::DownloadPriority::Normal;
            break;
        }

        const QPersistentModelIndex &index = selectedRows[i];
        model()->setData(index, static_cast<int>(priority));
    }
}

void TorrentContentWidget::openSelectedFile()
{
    const QModelIndexList selectedIndexes = selectionModel()->selectedRows(0);
    if (selectedIndexes.size() != 1)
        return;
    openItem(selectedIndexes.first());
}

void TorrentContentWidget::setModel([[maybe_unused]] QAbstractItemModel *model)
{
    Q_ASSERT_X(false, Q_FUNC_INFO, "Changing the model of TorrentContentWidget is not allowed.");
}

QModelIndex TorrentContentWidget::currentNameCell() const
{
    const QModelIndex current = currentIndex();
    if (!current.isValid())
    {
        Q_ASSERT(false);
        return {};
    }

    return current.siblingAtColumn(TorrentContentModelItem::COL_NAME);
}

void TorrentContentWidget::displayColumnHeaderMenu()
{
    QMenu *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);

    if (m_columnsVisibilityMode == ColumnsVisibilityMode::Editable)
    {
        menu->setTitle(tr("Column visibility"));
        for (int i = 0; i < TorrentContentModelItem::NB_COL; ++i)
        {
            const auto columnName = model()->headerData(i, Qt::Horizontal, Qt::DisplayRole).toString();
            QAction *action = menu->addAction(columnName, this, [this, i](bool checked)
            {
                setColumnHidden(i, !checked);

                if (checked && (columnWidth(i) <= 5))
                    resizeColumnToContents(i);

                emit stateChanged();
            });
            action->setCheckable(true);
            action->setChecked(!isColumnHidden(i));

            if (i == TorrentContentModelItem::COL_NAME)
                action->setEnabled(false);
        }

        menu->addSeparator();
    }

    QAction *resizeAction = menu->addAction(tr("Resize columns"), this, [this]()
    {
        for (int i = 0, count = header()->count(); i < count; ++i)
        {
            if (!isColumnHidden(i))
                resizeColumnToContents(i);
        }

        emit stateChanged();
    });
    resizeAction->setToolTip(tr("Resize all non-hidden columns to the size of their contents"));

    menu->popup(QCursor::pos());
}

void TorrentContentWidget::displayContextMenu()
{
    const QModelIndexList selectedRows = selectionModel()->selectedRows(0);
    if (selectedRows.empty())
        return;

    QMenu *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);

    if (selectedRows.size() == 1)
    {
        const QModelIndex index = selectedRows[0];

        if (!contentHandler()->actualStorageLocation().isEmpty())
        {
            menu->addAction(UIThemeManager::instance()->getIcon(u"folder-documents"_s), tr("Open")
                    , this, [this, index]() { openItem(index); });
            menu->addAction(UIThemeManager::instance()->getIcon(u"directory"_s), tr("Open containing folder")
                    , this, [this, index]() { openParentFolder(index); });
            menu->addAction(UIThemeManager::instance()->getIcon(u"edit-copy"_s), tr("Copy path")
                    , this, [this, index]() { copyFullPath(index); });
        }
        menu->addAction(UIThemeManager::instance()->getIcon(u"edit-rename"_s), tr("Rename...")
                , this, &TorrentContentWidget::renameSelectedFile);
    }

    menu->addAction(UIThemeManager::instance()->getIcon(u"edit-rename"_s), tr("Batch rename...")
            , this, &TorrentContentWidget::batchRenameFiles);
    menu->addAction(UIThemeManager::instance()->getIcon(u"directory"_s), tr("Move...")
            , this, &TorrentContentWidget::moveSelectedEntries);

    const bool areFoldersSelected = std::ranges::all_of(selectedRows, [this](const QModelIndex &index)
    {
        return m_filterModel->itemType(index) == TorrentContentModelItem::FolderType;
    });
    QAction *flattenAction = menu->addAction(UIThemeManager::instance()->getIcon(u"directory"_s), tr("Flatten")
            , this, &TorrentContentWidget::flattenSelectedFolders);
    flattenAction->setToolTip(tr("Move content of the folder into its parent folder"));
    flattenAction->setEnabled(areFoldersSelected);

    QAction *extractAction = menu->addAction(UIThemeManager::instance()->getIcon(u"folder-new"_s), tr("Extract into subfolder...")
            , this, &TorrentContentWidget::extractSelectedEntries);
    extractAction->setToolTip(tr("Move selected items into a new folder next to them"));
    extractAction->setEnabled(BitTorrent::FilePaths::commonParent(selectedEntries()).has_value());
    menu->addSeparator();

    QMenu *subMenu = menu->addMenu(tr("Priority"));
    subMenu->addAction(tr("Do not download"), this, [this]
    {
        applyPriorities(BitTorrent::DownloadPriority::Ignored);
    });
    subMenu->addAction(tr("Normal"), this, [this]
    {
        applyPriorities(BitTorrent::DownloadPriority::Normal);
    });
    subMenu->addAction(tr("High"), this, [this]
    {
        applyPriorities(BitTorrent::DownloadPriority::High);
    });
    subMenu->addAction(tr("Maximum"), this, [this]
    {
        applyPriorities(BitTorrent::DownloadPriority::Maximum);
    });
    subMenu->addSeparator();
    subMenu->addAction(tr("By shown file order"), this, &TorrentContentWidget::applyPrioritiesByOrder);

    // The selected torrent might have disappeared during exec()
    // so we just close menu when an appropriate model is reset
    connect(model(), &QAbstractItemModel::modelAboutToBeReset, menu, [menu]()
    {
        menu->setActiveAction(nullptr);
        menu->close();
    });

    menu->popup(QCursor::pos());
}

void TorrentContentWidget::openItem(const QModelIndex &index) const
{
    if (!index.isValid())
        return;

    m_model->contentHandler()->flushCache();  // Flush data
    Utils::Gui::openPath(getFullPath(index));
}

void TorrentContentWidget::openParentFolder(const QModelIndex &index)
{
    const Path path = getFullPath(index);
    m_model->contentHandler()->flushCache();  // Flush data
#ifdef Q_OS_MACOS
    MacUtils::openFiles({path});
#else
    Utils::Gui::openFolderSelect(path);
#endif
}

void TorrentContentWidget::copyFullPath(const QModelIndex &index)
{
    const Path path = getFullPath(index);
    QApplication::clipboard()->setText(path.toString());
}

Path TorrentContentWidget::getFullPath(const QModelIndex &index) const
{
    const auto *contentHandler = m_model->contentHandler();
    if (const int fileIdx = getFileIndex(index); fileIdx >= 0)
    {
        const Path fullPath = contentHandler->actualStorageLocation() / contentHandler->actualFilePath(fileIdx);
        return fullPath;
    }

    // folder type
    const Path fullPath = contentHandler->actualStorageLocation() / getItemPath(index);
    return fullPath;
}

void TorrentContentWidget::onItemDoubleClicked(const QModelIndex &index)
{
    const auto *contentHandler = m_model->contentHandler();
    Q_ASSERT(contentHandler && contentHandler->hasMetadata());

    if (!contentHandler || !contentHandler->hasMetadata()) [[unlikely]]
        return;

    if (m_doubleClickAction == DoubleClickAction::Rename)
        renameSelectedFile();
    else
        openItem(index);
}

void TorrentContentWidget::expandRecursively()
{
    QModelIndex currentIndex;
    while (model()->rowCount(currentIndex) == 1)
    {
        currentIndex = model()->index(0, 0, currentIndex);
        setExpanded(currentIndex, true);
    }
}

void TorrentContentWidget::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ShiftModifier)
    {
        // Shift + scroll = horizontal scroll
        event->accept();
        QWheelEvent scrollHEvent {event->position(), event->globalPosition()
                    , event->pixelDelta(), event->angleDelta().transposed(), event->buttons()
                    , event->modifiers(), event->phase(), event->inverted(), event->source()};
        QTreeView::wheelEvent(&scrollHEvent);
        return;
    }

    QTreeView::wheelEvent(event);  // event delegated to base class
}

void TorrentContentWidget::rowsInserted(const QModelIndex &parent, int start, int end)
{
    QTreeView::rowsInserted(parent, start, end);

    // Expand all parents if the parent(s) of the node are not expanded.
    QModelIndex p = parent;
    while (p.isValid())
    {
        if (!isExpanded(p))
            expand(p);
        p = model()->parent(p);
    }
}

void TorrentContentWidget::drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const
{
    // Background of the item doesn't cover the area of branches
    if (const QVariant background = index.data(Qt::BackgroundRole); background.isValid())
        painter->fillRect(rect, background.value<QBrush>());

    QTreeView::drawBranches(painter, rect, index);
}

void TorrentContentWidget::dataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles)
{
    QTreeView::dataChanged(topLeft, bottomRight, roles);

    // The area of branches doesn't belong to the changed items
    if (roles.contains(Qt::BackgroundRole))
        viewport()->update();
}
