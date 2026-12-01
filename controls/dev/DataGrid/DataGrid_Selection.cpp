// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridColumnHeader.h"
#include "DataGridSelectionChangedEventArgs.h"

void DataGrid::OnRowClick(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& /*args*/)
{
    // The repeater sets the row element's DataContext to its item.
    auto const row = sender.try_as<winrt::FrameworkElement>();
    if (!row)
    {
        return;
    }

    // Ctrl+click, Ctrl+tap and Ctrl+Space toggle in Extended mode; any other activation replaces the selection.
    SelectRowItem(row.DataContext(), DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Control));
}

void DataGrid::SelectRowItem(const winrt::IInspectable& item, bool toggle)
{
    const auto mode = SelectionMode();
    if (!item || mode == winrt::DataGridSelectionMode::None)
    {
        return;
    }

    std::vector<winrt::IInspectable> added;
    std::vector<winrt::IInspectable> removed;

    uint32_t index{};
    const bool isSelected = m_selectedItems.IndexOf(item, index);
    if (toggle && mode == winrt::DataGridSelectionMode::Extended)
    {
        if (isSelected)
        {
            m_selectedItems.RemoveAt(index);
            removed.push_back(item);
        }
        else
        {
            m_selectedItems.Append(item);
            added.push_back(item);
        }
    }
    else
    {
        if (isSelected && m_selectedItems.Size() == 1)
        {
            return;
        }

        for (auto const& previous : m_selectedItems)
        {
            if (previous != item)
            {
                removed.push_back(previous);
            }
        }
        if (!isSelected)
        {
            added.push_back(item);
        }

        m_selectedItems.ReplaceAll({ item });
    }

    SelectedItem(m_selectedItems.Size() > 0 ? m_selectedItems.GetAt(0) : winrt::IInspectable{ nullptr });

    auto const args = winrt::make<DataGridSelectionChangedEventArgs>(
        winrt::single_threaded_vector<winrt::IInspectable>(std::move(added)).GetView(),
        winrt::single_threaded_vector<winrt::IInspectable>(std::move(removed)).GetView(),
        winrt::single_threaded_vector<winrt::DataGridCellInfo>().GetView(),
        winrt::single_threaded_vector<winrt::DataGridCellInfo>().GetView());

    // App handler: exceptions propagate to the gesture that raised it; the selection is already consistent.
    m_selectionChangedEventSource(*this, args);
}
