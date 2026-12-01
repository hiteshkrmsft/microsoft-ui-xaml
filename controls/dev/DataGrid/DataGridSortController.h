// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridRowsView.h"

class DataGrid;

struct DataGridSortKey
{
    winrt::weak_ref<winrt::DataGridColumn> column;
    winrt::SortDirection direction{ winrt::SortDirection::None };
};

// Owns the sort keys and the Sorting event (05-lld.md "Data flow" 3): header gesture -> RequestSort -> Sorting ->
// key snapshot -> stable sort -> DataGridRowsView::SetPermutation -> one Reset to the repeater.
// Column.SortDirection is the visible sort state; an app writing it directly only changes the glyph, never the data.
class DataGridSortController
{
public:
    DataGridSortController(DataGrid& owner, DataGridRowsView& rowsView) noexcept;

    // Click, tap, Enter/Space and UIA Invoke on a sortable header (B-12, B-13, B-15, B-16).
    void RequestSort(winrt::DataGridColumn const& column, bool isAdditive);

    // Ascending -> Descending -> None -> Ascending (api-spec.md "Sort").
    static winrt::SortDirection NextDirection(winrt::SortDirection current) noexcept;

    // Source replaced or changed: keys are kept and re-applied to the new rows.
    void OnSourceChanged();
    // Keys of removed columns are dropped.
    void OnColumnsChanged();
    void Clear();

    // 1-based position of the column among the sort keys; 0 when it is not a key.
    uint32_t PriorityOf(winrt::DataGridColumn const& column) const;
    size_t KeyCount() const noexcept { return m_keys.size(); }

private:
    std::vector<DataGridSortKey> ProposedKeys(winrt::DataGridColumn const& column, winrt::SortDirection next, bool isAdditive) const;
    bool IsColumnInGrid(winrt::DataGridColumn const& column) const;
    void WriteColumnDirections();
    // Returns false when the source changed while keys were read; the caller retries or falls back to source order.
    bool ApplyKeys();
    void Reapply();

    DataGrid& m_owner;
    DataGridRowsView& m_rowsView;
    std::vector<DataGridSortKey> m_keys;
    // False after the app handled the last sort: its own source order is shown as-is.
    bool m_isGridSorted{ false };
    uint32_t m_sortingDepth{ 0 };
    bool m_isApplying{ false };
    bool m_sourceChangedWhileApplying{ false };
};
