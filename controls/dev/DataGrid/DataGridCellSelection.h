// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include <unordered_map>

#include "DataGridCellInfo.h"

// Selected cells for SelectionUnit=Cell (05-lld.md "Classes": CellSelection under DataGridSelectionController).
// Cells are keyed by (item, column) identity, never by row or column index, so a sort or a column move keeps them
// (CF-LLD-013). Enumerate() is the order SelectedCells reports.
class DataGridCellSelection
{
public:
    // COM identity of the object (nullptr for null). Only valid while a strong reference to the object is held:
    // every key in this class is backed by the DataGridCellInfo it indexes.
    static void* IdentityOf(winrt::IInspectable const& value);

    // Returns false when the cell is already selected or either half is null.
    bool Add(winrt::DataGridCellInfo const& cell);
    // Returns the removed cell, or null when it was not selected.
    winrt::DataGridCellInfo Remove(winrt::IInspectable const& item, winrt::DataGridColumn const& column);
    bool Contains(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const;
    // The selected DataGridCellInfo for (item, column), or null.
    winrt::DataGridCellInfo Find(winrt::IInspectable const& item, winrt::DataGridColumn const& column) const;
    void Clear() noexcept;

    size_t Size() const noexcept { return m_cells.size(); }
    std::vector<winrt::DataGridCellInfo> const& Enumerate() const noexcept { return m_cells; }

private:
    using Key = std::pair<void*, void*>;
    struct KeyHash
    {
        size_t operator()(Key const& key) const noexcept;
    };

    static Key KeyOf(winrt::IInspectable const& item, winrt::DataGridColumn const& column);

    std::vector<winrt::DataGridCellInfo> m_cells;
    std::unordered_map<Key, winrt::DataGridCellInfo, KeyHash> m_index;
};
