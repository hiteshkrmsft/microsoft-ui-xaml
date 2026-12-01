// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include <unordered_set>

#include "DataGridCellSelection.h"
#include "DataGridRowsView.h"

class DataGrid;

// Mode and unit semantics for row and cell selection, and the single SelectionChanged publish (05-lld.md
// "Data flow" 4). The DataGrid's public SelectedItems / SelectedCells vectors mirror this controller's state; an app
// edit to either vector is coerced to the mode and unit and published like a gesture.
class DataGridSelectionController
{
public:
    DataGridSelectionController(
        DataGrid& owner,
        DataGridRowsView& rowsView,
        winrt::IObservableVector<winrt::IInspectable> const& selectedItems,
        winrt::IObservableVector<winrt::DataGridCellInfo> const& selectedCells);

    // Click, tap, Space (B-19, B-20, B-29, B-60, B-61). toggle = Ctrl, range = Shift; both only apply in Extended.
    void SelectRow(winrt::IInspectable const& item, bool toggle, bool range);
    // SelectionUnit=Cell counterpart of SelectRow (B-21).
    void SelectCell(winrt::IInspectable const& item, winrt::DataGridColumn const& column, bool toggle, bool range);
    // Extended only; one SelectionChanged (B-22, B-46).
    void SelectAll();

    void OnSelectionModeChanged();
    void OnSelectionUnitChanged();
    void OnSelectedItemChanged(winrt::IInspectable const& newValue);
    // ItemsSource replaced: selection and anchor belong to the old rows.
    void OnSourceChanged();
    // Items removed or replaced in the current source leave the selection.
    void OnSourceCollectionChanged(winrt::NotifyCollectionChangedEventArgs const& args);
    // Cells of removed columns leave the selection.
    void OnColumnsChanged();

    bool IsItemSelected(winrt::IInspectable const& item) const;
    bool IsCellSelected(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const;
    winrt::DataGridColumn AnchorColumn() const;
    bool HasAnchor() const noexcept { return m_anchorItem != nullptr; }
    // Keyboard focus moved without selecting (Extended): the next Shift range starts here (B-29, B-30).
    void SetAnchor(winrt::IInspectable const& item, winrt::DataGridColumn const& column);

private:
    struct Delta
    {
        std::vector<winrt::IInspectable> addedItems;
        std::vector<winrt::IInspectable> removedItems;
        std::vector<winrt::DataGridCellInfo> addedCells;
        std::vector<winrt::DataGridCellInfo> removedCells;

        bool empty() const noexcept
        {
            return addedItems.empty() && removedItems.empty() && addedCells.empty() && removedCells.empty();
        }
    };

    bool AddItem(winrt::IInspectable const& item, Delta& delta);
    bool RemoveItem(winrt::IInspectable const& item, Delta& delta);
    void ReplaceItems(std::vector<winrt::IInspectable> items, Delta& delta);
    winrt::DataGridCellInfo MakeCell(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const;
    void ReplaceCells(std::vector<winrt::DataGridCellInfo> const& cells, Delta& delta);
    void ClearAll(Delta& delta);
    void CoerceToMode(Delta& delta);

    // Display-order rows between the anchor and the target, inclusive; empty when either is not shown.
    std::vector<winrt::IInspectable> DisplayRange(winrt::IInspectable const& from, winrt::IInspectable const& to) const;
    int32_t ColumnIndexOf(winrt::DataGridColumn const& column) const;
    bool IsInSource(winrt::IInspectable const& item) const;

    // Writes the state to the public vectors and SelectedItem, refreshes realized visuals, then publishes.
    void Commit(Delta&& delta);
    void SyncVectors();
    void SyncSelectedItem();
    void PublishPending();

    void OnSelectedItemsVectorChanged(winrt::IObservableVector<winrt::IInspectable> const& sender, winrt::IVectorChangedEventArgs const& args);
    void OnSelectedCellsVectorChanged(winrt::IObservableVector<winrt::DataGridCellInfo> const& sender, winrt::IVectorChangedEventArgs const& args);

    DataGrid& m_owner;
    DataGridRowsView& m_rowsView;
    winrt::IObservableVector<winrt::IInspectable> m_selectedItemsVector;
    winrt::IObservableVector<winrt::DataGridCellInfo> m_selectedCellsVector;
    winrt::IObservableVector<winrt::IInspectable>::VectorChanged_revoker m_selectedItemsChangedRevoker{};
    winrt::IObservableVector<winrt::DataGridCellInfo>::VectorChanged_revoker m_selectedCellsChangedRevoker{};

    // Selected rows in selection order; m_itemKeys indexes them by identity (keys are backed by m_items).
    std::vector<winrt::IInspectable> m_items;
    std::unordered_set<void*> m_itemKeys;
    DataGridCellSelection m_cells;
    bool m_itemsDirty{ false };
    bool m_cellsDirty{ false };

    // Anchor for Shift ranges and the Extended-mode SelectedItem. Dropped when the source changes.
    winrt::IInspectable m_anchorItem{ nullptr };
    winrt::weak_ref<winrt::DataGridColumn> m_anchorColumn{ nullptr };

    // A SelectionChanged handler that changes the selection is published once after it returns, never nested
    // (hld.json re-entrancy table).
    Delta m_pending;
    uint32_t m_publishDepth{ 0 };
    bool m_isUpdatingVectors{ false };
    bool m_isSyncingSelectedItem{ false };
};
