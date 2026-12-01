// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridCellInfo.h"
#include "DataGridSelectionChangedEventArgs.h"
#include "DataGridSelectionController.h"

namespace
{
    void* KeyOf(winrt::IInspectable const& value)
    {
        return DataGridCellSelection::IdentityOf(value);
    }

    std::pair<void*, void*> CellKeyOf(winrt::DataGridCellInfo const& cell)
    {
        return cell ? std::pair<void*, void*>{ KeyOf(cell.Item()), KeyOf(cell.Column()) } : std::pair<void*, void*>{ nullptr, nullptr };
    }

    // Folds a change made inside a SelectionChanged handler into the change still waiting to be published: a value
    // added then removed (or removed then added) cancels out.
    template <typename T, typename KeyFn>
    void MergeChanges(
        std::vector<T>& pendingAdded,
        std::vector<T>& pendingRemoved,
        std::vector<T>& added,
        std::vector<T>& removed,
        KeyFn const& keyOf)
    {
        auto const cancel = [&keyOf](std::vector<T>& from, T const& value)
        {
            auto const key = keyOf(value);
            auto const found = std::find_if(from.begin(), from.end(), [&keyOf, &key](T const& candidate) { return keyOf(candidate) == key; });
            if (found == from.end())
            {
                return false;
            }

            from.erase(found);
            return true;
        };

        for (auto& value : added)
        {
            if (!cancel(pendingRemoved, value))
            {
                pendingAdded.push_back(std::move(value));
            }
        }

        for (auto& value : removed)
        {
            if (!cancel(pendingAdded, value))
            {
                pendingRemoved.push_back(std::move(value));
            }
        }
    }

    template <typename T>
    winrt::IVectorView<T> ViewOf(std::vector<T>&& values)
    {
        return winrt::single_threaded_vector<T>(std::move(values)).GetView();
    }
}

DataGridSelectionController::DataGridSelectionController(
    DataGrid& owner,
    DataGridRowsView& rowsView,
    winrt::IObservableVector<winrt::IInspectable> const& selectedItems,
    winrt::IObservableVector<winrt::DataGridCellInfo> const& selectedCells)
    : m_owner(owner)
    , m_rowsView(rowsView)
    , m_selectedItemsVector(selectedItems)
    , m_selectedCellsVector(selectedCells)
{
    // Both vectors are owned by the grid that owns this controller, so they never outlive it.
    m_selectedItemsChangedRevoker = selectedItems.VectorChanged(winrt::auto_revoke, { this, &DataGridSelectionController::OnSelectedItemsVectorChanged });
    m_selectedCellsChangedRevoker = selectedCells.VectorChanged(winrt::auto_revoke, { this, &DataGridSelectionController::OnSelectedCellsVectorChanged });
}

void DataGridSelectionController::SelectRow(winrt::IInspectable const& item, bool toggle, bool range)
{
    const auto mode = m_owner.SelectionMode();
    // B-18: None never selects; the gesture still moves focus.
    if (!item || mode == winrt::DataGridSelectionMode::None)
    {
        return;
    }

    Delta delta;
    const bool isExtended = mode == winrt::DataGridSelectionMode::Extended;
    if (isExtended && range && m_anchorItem)
    {
        auto rows = DisplayRange(m_anchorItem, item);
        if (!rows.empty())
        {
            // B-20: Shift replaces the selection with the range from the anchor; Ctrl+Shift adds it. The anchor stays.
            if (toggle)
            {
                for (auto const& row : rows)
                {
                    AddItem(row, delta);
                }
            }
            else
            {
                ReplaceItems(std::move(rows), delta);
            }

            Commit(std::move(delta));
            return;
        }
    }

    if (isExtended && toggle)
    {
        if (!RemoveItem(item, delta))
        {
            AddItem(item, delta);
        }
    }
    else
    {
        ReplaceItems({ item }, delta);
    }

    m_anchorItem = item;
    m_anchorColumn = nullptr;
    Commit(std::move(delta));
}

void DataGridSelectionController::SelectCell(winrt::IInspectable const& item, winrt::DataGridColumn const& column, bool toggle, bool range)
{
    const auto mode = m_owner.SelectionMode();
    if (!item || !column || mode == winrt::DataGridSelectionMode::None)
    {
        return;
    }

    Delta delta;
    const bool isExtended = mode == winrt::DataGridSelectionMode::Extended;
    auto const anchorColumn = AnchorColumn();
    if (isExtended && range && m_anchorItem && anchorColumn)
    {
        auto const rows = DisplayRange(m_anchorItem, item);
        const int32_t fromColumn = ColumnIndexOf(anchorColumn);
        const int32_t toColumn = ColumnIndexOf(column);
        if (!rows.empty() && fromColumn >= 0 && toColumn >= 0)
        {
            // B-21: the rectangle between the anchor cell and the target, as (item, column) pairs.
            auto const columns = m_owner.Columns();
            const int32_t first = std::min(fromColumn, toColumn);
            const int32_t last = std::max(fromColumn, toColumn);
            std::vector<winrt::DataGridCellInfo> cells;
            cells.reserve(rows.size() * static_cast<size_t>(last - first + 1));
            for (auto const& row : rows)
            {
                for (int32_t columnIndex = first; columnIndex <= last; ++columnIndex)
                {
                    if (auto const rangeColumn = columns.GetAt(static_cast<uint32_t>(columnIndex)))
                    {
                        cells.push_back(MakeCell(row, rangeColumn));
                    }
                }
            }

            if (toggle)
            {
                for (auto const& cell : cells)
                {
                    if (m_cells.Add(cell))
                    {
                        delta.addedCells.push_back(cell);
                        m_cellsDirty = true;
                    }
                }
            }
            else
            {
                ReplaceCells(cells, delta);
            }

            Commit(std::move(delta));
            return;
        }
    }

    if (isExtended && toggle)
    {
        if (auto const removed = m_cells.Remove(item, column))
        {
            delta.removedCells.push_back(removed);
        }
        else
        {
            auto const cell = MakeCell(item, column);
            m_cells.Add(cell);
            delta.addedCells.push_back(cell);
        }
        m_cellsDirty = true;
    }
    else
    {
        ReplaceCells({ MakeCell(item, column) }, delta);
    }

    m_anchorItem = item;
    m_anchorColumn = winrt::make_weak(column);
    Commit(std::move(delta));
}

void DataGridSelectionController::SelectAll()
{
    // api-spec.md: SelectAll does nothing in Single or None.
    if (m_owner.SelectionMode() != winrt::DataGridSelectionMode::Extended)
    {
        return;
    }

    auto const view = m_rowsView.SourceView();
    const int32_t count = view ? view.Count() : 0;

    Delta delta;
    if (m_owner.SelectionUnit() == winrt::DataGridSelectionUnit::FullRow)
    {
        std::vector<winrt::IInspectable> items;
        items.reserve(static_cast<size_t>(count));
        for (int32_t index = 0; index < count; ++index)
        {
            items.push_back(view.GetAt(index));
        }
        ReplaceItems(std::move(items), delta);
    }
    else
    {
        std::vector<winrt::DataGridColumn> columns;
        for (auto const& column : m_owner.Columns())
        {
            if (column)
            {
                columns.push_back(column);
            }
        }

        std::vector<winrt::DataGridCellInfo> cells;
        cells.reserve(static_cast<size_t>(count) * columns.size());
        for (int32_t index = 0; index < count; ++index)
        {
            auto const item = view.GetAt(index);
            for (auto const& column : columns)
            {
                cells.push_back(MakeCell(item, column));
            }
        }
        ReplaceCells(cells, delta);
    }

    // B-22: one SelectionChanged for the whole change; focus and anchor do not move.
    Commit(std::move(delta));
}

void DataGridSelectionController::OnSelectionModeChanged()
{
    Delta delta;
    CoerceToMode(delta);
    Commit(std::move(delta));
}

void DataGridSelectionController::OnSelectionUnitChanged()
{
    // 05-lld.md "Dependency properties": a unit change clears the selection.
    Delta delta;
    ClearAll(delta);
    m_anchorItem = nullptr;
    m_anchorColumn = nullptr;
    Commit(std::move(delta));
}

void DataGridSelectionController::OnSelectedItemChanged(winrt::IInspectable const& newValue)
{
    if (m_isSyncingSelectedItem)
    {
        return;
    }

    Delta delta;
    if (!newValue)
    {
        ClearAll(delta);
        m_anchorItem = nullptr;
        m_anchorColumn = nullptr;
        Commit(std::move(delta));
        return;
    }

    // 05-lld.md "Error handling": an item that is not in the source is ignored and the value reverted.
    if (m_owner.SelectionMode() == winrt::DataGridSelectionMode::None || !IsInSource(newValue))
    {
        SyncSelectedItem();
        return;
    }

    if (m_owner.SelectionUnit() == winrt::DataGridSelectionUnit::FullRow)
    {
        ReplaceItems({ newValue }, delta);
        m_anchorColumn = nullptr;
    }
    else
    {
        auto column = AnchorColumn();
        if (!column)
        {
            for (auto const& candidate : m_owner.Columns())
            {
                if (candidate)
                {
                    column = candidate;
                    break;
                }
            }
        }

        if (!column)
        {
            SyncSelectedItem();
            return;
        }

        ReplaceCells({ MakeCell(newValue, column) }, delta);
        m_anchorColumn = winrt::make_weak(column);
    }

    m_anchorItem = newValue;
    Commit(std::move(delta));
}

void DataGridSelectionController::OnSourceChanged()
{
    Delta delta;
    ClearAll(delta);
    m_anchorItem = nullptr;
    m_anchorColumn = nullptr;
    Commit(std::move(delta));
}

void DataGridSelectionController::OnSourceCollectionChanged(winrt::NotifyCollectionChangedEventArgs const& args)
{
    if (args.Action() == winrt::NotifyCollectionChangedAction::Add)
    {
        return;
    }

    if (m_items.empty() && m_cells.Size() == 0 && !m_anchorItem)
    {
        return;
    }

    // The source items are held while their identities are compared, so no key can be reused meanwhile.
    auto const view = m_rowsView.SourceView();
    const int32_t count = view ? view.Count() : 0;
    std::vector<winrt::IInspectable> sourceItems;
    sourceItems.reserve(static_cast<size_t>(count));
    std::unordered_set<void*> present;
    present.reserve(static_cast<size_t>(count));
    for (int32_t index = 0; index < count; ++index)
    {
        auto item = view.GetAt(index);
        present.insert(KeyOf(item));
        sourceItems.push_back(std::move(item));
    }

    auto const isPresent = [&present](winrt::IInspectable const& item) { return present.find(KeyOf(item)) != present.end(); };

    std::vector<winrt::IInspectable> keptItems;
    for (auto const& item : m_items)
    {
        if (isPresent(item))
        {
            keptItems.push_back(item);
        }
    }

    std::vector<winrt::DataGridCellInfo> keptCells;
    for (auto const& cell : m_cells.Enumerate())
    {
        if (isPresent(cell.Item()))
        {
            keptCells.push_back(cell);
        }
    }

    if (m_anchorItem && !isPresent(m_anchorItem))
    {
        m_anchorItem = nullptr;
        m_anchorColumn = nullptr;
    }

    Delta delta;
    ReplaceItems(std::move(keptItems), delta);
    ReplaceCells(keptCells, delta);
    Commit(std::move(delta));
}

void DataGridSelectionController::OnColumnsChanged()
{
    if (m_cells.Size() == 0 && !AnchorColumn())
    {
        return;
    }

    std::vector<winrt::DataGridColumn> columns;
    std::unordered_set<void*> present;
    for (auto const& column : m_owner.Columns())
    {
        if (column)
        {
            present.insert(KeyOf(column));
            columns.push_back(column);
        }
    }

    if (auto const anchorColumn = AnchorColumn(); anchorColumn && present.find(KeyOf(anchorColumn)) == present.end())
    {
        m_anchorColumn = nullptr;
    }

    std::vector<winrt::DataGridCellInfo> keptCells;
    for (auto const& cell : m_cells.Enumerate())
    {
        if (present.find(KeyOf(cell.Column())) != present.end())
        {
            keptCells.push_back(cell);
        }
    }

    Delta delta;
    ReplaceCells(keptCells, delta);
    Commit(std::move(delta));
}

bool DataGridSelectionController::IsItemSelected(winrt::IInspectable const& item) const
{
    return item && m_itemKeys.find(KeyOf(item)) != m_itemKeys.end();
}

bool DataGridSelectionController::IsCellSelected(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const
{
    return m_cells.Contains(item, column);
}

winrt::DataGridColumn DataGridSelectionController::AnchorColumn() const
{
    return m_anchorColumn.get();
}

void DataGridSelectionController::SetAnchor(winrt::IInspectable const& item, winrt::DataGridColumn const& column)
{
    // Only a row that is in the source can anchor a range; anything else leaves the anchor unset.
    if (!item || !IsInSource(item))
    {
        return;
    }

    m_anchorItem = item;
    m_anchorColumn = column ? winrt::make_weak(column) : winrt::weak_ref<winrt::DataGridColumn>{ nullptr };
}

bool DataGridSelectionController::AddItem(winrt::IInspectable const& item, Delta& delta)
{
    if (!item || !m_itemKeys.insert(KeyOf(item)).second)
    {
        return false;
    }

    m_items.push_back(item);
    delta.addedItems.push_back(item);
    m_itemsDirty = true;
    return true;
}

bool DataGridSelectionController::RemoveItem(winrt::IInspectable const& item, Delta& delta)
{
    if (!item)
    {
        return false;
    }

    void* const key = KeyOf(item);
    if (m_itemKeys.erase(key) == 0)
    {
        return false;
    }

    auto const found = std::find_if(m_items.begin(), m_items.end(), [key](winrt::IInspectable const& candidate) { return KeyOf(candidate) == key; });
    if (found != m_items.end())
    {
        delta.removedItems.push_back(*found);
        m_items.erase(found);
    }

    m_itemsDirty = true;
    return true;
}

void DataGridSelectionController::ReplaceItems(std::vector<winrt::IInspectable> items, Delta& delta)
{
    std::unordered_set<void*> keys;
    keys.reserve(items.size());
    std::vector<winrt::IInspectable> unique;
    unique.reserve(items.size());
    for (auto& item : items)
    {
        if (item && keys.insert(KeyOf(item)).second)
        {
            unique.push_back(std::move(item));
        }
    }

    bool changed = false;
    for (auto const& previous : m_items)
    {
        if (keys.find(KeyOf(previous)) == keys.end())
        {
            delta.removedItems.push_back(previous);
            changed = true;
        }
    }

    for (auto const& item : unique)
    {
        if (m_itemKeys.find(KeyOf(item)) == m_itemKeys.end())
        {
            delta.addedItems.push_back(item);
            changed = true;
        }
    }

    // The same set in another order is not a change; SelectedItems keeps its order.
    if (changed)
    {
        m_items = std::move(unique);
        m_itemKeys = std::move(keys);
        m_itemsDirty = true;
    }
}

winrt::DataGridCellInfo DataGridSelectionController::MakeCell(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const
{
    // Reuse the selected instance so an unchanged cell keeps its identity in SelectedCells.
    if (auto const existing = m_cells.Find(item, column))
    {
        return existing;
    }

    return winrt::make<DataGridCellInfo>(item, column);
}

void DataGridSelectionController::ReplaceCells(std::vector<winrt::DataGridCellInfo> const& cells, Delta& delta)
{
    DataGridCellSelection next;
    for (auto const& cell : cells)
    {
        next.Add(cell);
    }

    bool changed = false;
    for (auto const& previous : m_cells.Enumerate())
    {
        if (!next.Contains(previous.Item(), previous.Column()))
        {
            delta.removedCells.push_back(previous);
            changed = true;
        }
    }

    for (auto const& cell : next.Enumerate())
    {
        if (!m_cells.Contains(cell.Item(), cell.Column()))
        {
            delta.addedCells.push_back(cell);
            changed = true;
        }
    }

    if (changed)
    {
        m_cells = std::move(next);
        m_cellsDirty = true;
    }
}

void DataGridSelectionController::ClearAll(Delta& delta)
{
    ReplaceItems({}, delta);
    ReplaceCells({}, delta);
}

void DataGridSelectionController::CoerceToMode(Delta& delta)
{
    const auto mode = m_owner.SelectionMode();
    if (mode == winrt::DataGridSelectionMode::None)
    {
        ClearAll(delta);
        return;
    }

    // Rows belong to FullRow and cells to Cell; the other collection stays empty.
    if (m_owner.SelectionUnit() == winrt::DataGridSelectionUnit::FullRow)
    {
        ReplaceCells({}, delta);
    }
    else
    {
        ReplaceItems({}, delta);
    }

    if (mode != winrt::DataGridSelectionMode::Single)
    {
        return;
    }

    // Single keeps the anchor when it is selected, else the first selected row or cell.
    if (m_items.size() > 1)
    {
        winrt::IInspectable keep = IsItemSelected(m_anchorItem) ? m_anchorItem : m_items.front();
        ReplaceItems({ keep }, delta);
    }

    if (m_cells.Size() > 1)
    {
        winrt::DataGridCellInfo keep{ nullptr };
        if (auto const anchorColumn = AnchorColumn(); anchorColumn && m_anchorItem)
        {
            keep = m_cells.Find(m_anchorItem, anchorColumn);
        }
        if (!keep)
        {
            keep = m_cells.Enumerate().front();
        }
        ReplaceCells({ keep }, delta);
    }
}

std::vector<winrt::IInspectable> DataGridSelectionController::DisplayRange(winrt::IInspectable const& from, winrt::IInspectable const& to) const
{
    std::vector<winrt::IInspectable> rows;
    auto const view = m_rowsView.View();
    if (!view)
    {
        return rows;
    }

    const int32_t fromIndex = view.IndexOf(from);
    const int32_t toIndex = view.IndexOf(to);
    if (fromIndex < 0 || toIndex < 0)
    {
        return rows;
    }

    const int32_t first = std::min(fromIndex, toIndex);
    const int32_t last = std::max(fromIndex, toIndex);
    rows.reserve(static_cast<size_t>(last - first + 1));
    for (int32_t index = first; index <= last; ++index)
    {
        rows.push_back(view.GetAt(index));
    }
    return rows;
}

int32_t DataGridSelectionController::ColumnIndexOf(winrt::DataGridColumn const& column) const
{
    uint32_t index{};
    return column && m_owner.Columns().IndexOf(column, index) ? static_cast<int32_t>(index) : -1;
}

bool DataGridSelectionController::IsInSource(winrt::IInspectable const& item) const
{
    auto const view = m_rowsView.SourceView();
    return view && view.IndexOf(item) >= 0;
}

void DataGridSelectionController::Commit(Delta&& delta)
{
    SyncVectors();
    SyncSelectedItem();
    m_owner.OnSelectionApplied();

    if (delta.empty())
    {
        return;
    }

    if (m_pending.empty())
    {
        m_pending = std::move(delta);
    }
    else
    {
        MergeChanges(m_pending.addedItems, m_pending.removedItems, delta.addedItems, delta.removedItems,
            [](winrt::IInspectable const& item) { return KeyOf(item); });
        MergeChanges(m_pending.addedCells, m_pending.removedCells, delta.addedCells, delta.removedCells,
            [](winrt::DataGridCellInfo const& cell) { return CellKeyOf(cell); });
    }

    // Inside a SelectionChanged handler: the outer publish raises it once the handler returns.
    if (m_publishDepth > 0)
    {
        return;
    }

    PublishPending();
}

void DataGridSelectionController::SyncVectors()
{
    if (!m_itemsDirty && !m_cellsDirty)
    {
        return;
    }

    m_isUpdatingVectors = true;
    auto resetUpdating = wil::scope_exit([this]() noexcept { m_isUpdatingVectors = false; });

    // One Reset per vector, whatever the size of the change.
    if (std::exchange(m_itemsDirty, false))
    {
        m_selectedItemsVector.ReplaceAll(m_items);
    }

    if (std::exchange(m_cellsDirty, false))
    {
        m_selectedCellsVector.ReplaceAll(m_cells.Enumerate());
    }
}

void DataGridSelectionController::SyncSelectedItem()
{
    // api-spec.md: SelectedItem is the selected item in Single mode, the anchor in Extended mode, else null.
    winrt::IInspectable desired{ nullptr };
    if (!m_items.empty())
    {
        desired = IsItemSelected(m_anchorItem) ? m_anchorItem : m_items.front();
    }
    else if (m_cells.Size() > 0)
    {
        auto const anchorColumn = AnchorColumn();
        desired = m_anchorItem && anchorColumn && m_cells.Contains(m_anchorItem, anchorColumn) ?
            m_anchorItem :
            m_cells.Enumerate().front().Item();
    }

    if (m_owner.SelectedItem() != desired)
    {
        m_isSyncingSelectedItem = true;
        auto resetSyncing = wil::scope_exit([this]() noexcept { m_isSyncingSelectedItem = false; });
        m_owner.SelectedItem(desired);
    }
}

void DataGridSelectionController::PublishPending()
{
    while (!m_pending.empty())
    {
        auto delta = std::exchange(m_pending, Delta{});
        auto const args = winrt::make<DataGridSelectionChangedEventArgs>(
            ViewOf(std::move(delta.addedItems)),
            ViewOf(std::move(delta.removedItems)),
            ViewOf(std::move(delta.addedCells)),
            ViewOf(std::move(delta.removedCells)));

        const uint32_t generation = m_rowsView.Generation();
        {
            ++m_publishDepth;
            auto restoreDepth = wil::scope_exit([this]() noexcept { --m_publishDepth; });
            // App handler: exceptions propagate to the gesture or call that changed the selection, which is already
            // consistent; a change the handler made before throwing is published with the next change.
            m_owner.RaiseSelectionChanged(args);
        }

        // The handler replaced the source: the anchor belongs to the old rows (hld.json re-entrancy table).
        if (generation != m_rowsView.Generation())
        {
            m_anchorItem = nullptr;
            m_anchorColumn = nullptr;
        }
    }
}

void DataGridSelectionController::OnSelectedItemsVectorChanged(
    winrt::IObservableVector<winrt::IInspectable> const& sender,
    winrt::IVectorChangedEventArgs const& args)
{
    if (m_isUpdatingVectors)
    {
        return;
    }

    // An app edit: coerce it to the mode and unit, then publish it like a gesture.
    const auto mode = m_owner.SelectionMode();
    std::vector<winrt::IInspectable> requested;
    winrt::IInspectable inserted{ nullptr };
    if (mode != winrt::DataGridSelectionMode::None && m_owner.SelectionUnit() == winrt::DataGridSelectionUnit::FullRow)
    {
        const uint32_t size = sender.Size();
        requested.reserve(size);
        for (auto const& item : sender)
        {
            requested.push_back(item);
        }

        if (args.CollectionChange() == winrt::Windows::Foundation::Collections::CollectionChange::ItemInserted && args.Index() < size)
        {
            inserted = sender.GetAt(args.Index());
        }

        if (mode == winrt::DataGridSelectionMode::Single && requested.size() > 1)
        {
            winrt::IInspectable keep = inserted ? inserted : requested.front();
            requested = { keep };
        }
    }

    Delta delta;
    ReplaceItems(std::move(requested), delta);
    if (IsItemSelected(inserted))
    {
        m_anchorItem = inserted;
        m_anchorColumn = nullptr;
    }

    // Rewrite the vector when it holds what the mode or unit rejected (or duplicates and nulls).
    bool matches = sender.Size() == m_items.size();
    for (uint32_t index = 0; matches && index < m_items.size(); ++index)
    {
        matches = KeyOf(sender.GetAt(index)) == KeyOf(m_items[index]);
    }
    m_itemsDirty = !matches;

    Commit(std::move(delta));
}

void DataGridSelectionController::OnSelectedCellsVectorChanged(
    winrt::IObservableVector<winrt::DataGridCellInfo> const& sender,
    winrt::IVectorChangedEventArgs const& args)
{
    if (m_isUpdatingVectors)
    {
        return;
    }

    const auto mode = m_owner.SelectionMode();
    std::vector<winrt::DataGridCellInfo> requested;
    winrt::DataGridCellInfo inserted{ nullptr };
    if (mode != winrt::DataGridSelectionMode::None && m_owner.SelectionUnit() == winrt::DataGridSelectionUnit::Cell)
    {
        const uint32_t size = sender.Size();
        requested.reserve(size);
        for (auto const& cell : sender)
        {
            requested.push_back(cell);
        }

        if (args.CollectionChange() == winrt::Windows::Foundation::Collections::CollectionChange::ItemInserted && args.Index() < size)
        {
            inserted = sender.GetAt(args.Index());
        }

        if (mode == winrt::DataGridSelectionMode::Single && requested.size() > 1)
        {
            winrt::DataGridCellInfo keep = inserted ? inserted : requested.front();
            requested = { keep };
        }
    }

    Delta delta;
    ReplaceCells(requested, delta);
    if (inserted && IsCellSelected(inserted.Item(), inserted.Column()))
    {
        m_anchorItem = inserted.Item();
        m_anchorColumn = winrt::make_weak(inserted.Column());
    }

    auto const& cells = m_cells.Enumerate();
    bool matches = sender.Size() == cells.size();
    for (uint32_t index = 0; matches && index < cells.size(); ++index)
    {
        matches = sender.GetAt(index) == cells[index];
    }
    m_cellsDirty = !matches;

    Commit(std::move(delta));
}
