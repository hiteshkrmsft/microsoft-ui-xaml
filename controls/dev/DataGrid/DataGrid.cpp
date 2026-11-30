// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridAutomationPeer.h"
#include "DataGrid.properties.cpp"

DataGrid::DataGrid()
{
    SetDefaultStyleKey(this);
}

void DataGrid::OnApplyTemplate()
{
    __super::OnApplyTemplate();
}

winrt::Size DataGrid::MeasureOverride(winrt::Size const& availableSize)
{
    return __super::MeasureOverride(availableSize);
}

winrt::Size DataGrid::ArrangeOverride(winrt::Size const& finalSize)
{
    return __super::ArrangeOverride(finalSize);
}

winrt::AutomationPeer DataGrid::OnCreateAutomationPeer()
{
    return winrt::make<DataGridAutomationPeer>(*this);
}

void DataGrid::OnKeyDown(winrt::KeyRoutedEventArgs const& args)
{
    __super::OnKeyDown(args);
}

void DataGrid::OnPropertyChanged(const winrt::DependencyPropertyChangedEventArgs& /*args*/)
{
}

winrt::IVector<winrt::DataGridColumn> DataGrid::Columns()
{
    return m_columns;
}

winrt::IVector<winrt::IInspectable> DataGrid::SelectedItems()
{
    return m_selectedItems;
}

winrt::IVector<winrt::DataGridCellInfo> DataGrid::SelectedCells()
{
    return m_selectedCells;
}

void DataGrid::SelectAll()
{
}

bool DataGrid::BeginEdit()
{
    return false;
}

bool DataGrid::CommitEdit()
{
    return true;
}

bool DataGrid::CancelEdit()
{
    return true;
}
