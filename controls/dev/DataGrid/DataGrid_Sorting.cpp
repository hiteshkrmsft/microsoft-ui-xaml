// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridColumnHeader.h"

void DataGrid::OnColumnHeaderClick(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& /*args*/)
{
    const int32_t columnIndex = DataGridColumnHeaderHelpers::ColumnIndexOf(sender);
    if (columnIndex < 0 || columnIndex >= static_cast<int32_t>(m_columns.Size()))
    {
        return;
    }

    // B-17: either switch off means no Sorting event and no sort.
    auto const column = m_columns.GetAt(static_cast<uint32_t>(columnIndex));
    if (!CanUserSortColumn(column))
    {
        return;
    }

    // Shift+click, Shift+tap and Shift+Enter/Space add the column as the next key (B-13, B-15).
    m_sortController.RequestSort(column, DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Shift));
}

void DataGrid::RaiseSorting(const winrt::DataGridSortingEventArgs& args)
{
    // App handler: exceptions propagate to the gesture that raised it; the controller has changed nothing yet.
    m_sortingEventSource(*this, args);
}

void DataGrid::OnSortApplied()
{
    UpdateRowsRepeaterSource();
    RefreshColumnHeaderSortStates();
}

bool DataGrid::CanUserSortColumn(const winrt::DataGridColumn& column)
{
    return column && CanUserSortColumns() && column.CanUserSort();
}

void DataGrid::RefreshColumnHeaderSortStates()
{
    for (size_t index = 0; index < m_headerElements.size(); ++index)
    {
        RefreshColumnHeaderSortState(index);
    }
}

void DataGrid::RefreshColumnHeaderSortState(size_t columnIndex)
{
    if (columnIndex >= m_headerElements.size() || columnIndex >= m_columns.Size())
    {
        return;
    }

    auto const column = m_columns.GetAt(static_cast<uint32_t>(columnIndex));
    const bool sortable = CanUserSortColumn(column);
    const auto direction = sortable ? column.SortDirection() : winrt::SortDirection::None;
    // Priority is announced only for a multi-key sort.
    const uint32_t priority = sortable && m_sortController.KeyCount() > 1 ? m_sortController.PriorityOf(column) : 0;
    DataGridColumnHeaderHelpers::SetSortState(m_headerElements[columnIndex], direction, priority);
}

void DataGrid::UpdateRowsRepeaterSource()
{
    if (!m_isRowsSourceAttached)
    {
        return;
    }

    // Setting the view already shown is a no-op; switching views is one Reset for the repeater.
    if (auto const repeater = m_rowsRepeater.get())
    {
        repeater.ItemsSource(m_rowsView.View());
    }
}
