// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridSelectionChangedEventArgs.h"

DataGridSelectionChangedEventArgs::DataGridSelectionChangedEventArgs(
    winrt::IVectorView<winrt::IInspectable> const& addedItems,
    winrt::IVectorView<winrt::IInspectable> const& removedItems,
    winrt::IVectorView<winrt::DataGridCellInfo> const& addedCells,
    winrt::IVectorView<winrt::DataGridCellInfo> const& removedCells)
    : m_addedItems(addedItems)
    , m_removedItems(removedItems)
    , m_addedCells(addedCells)
    , m_removedCells(removedCells)
{
}

winrt::IVectorView<winrt::IInspectable> DataGridSelectionChangedEventArgs::AddedItems()
{
    return m_addedItems;
}

winrt::IVectorView<winrt::IInspectable> DataGridSelectionChangedEventArgs::RemovedItems()
{
    return m_removedItems;
}

winrt::IVectorView<winrt::DataGridCellInfo> DataGridSelectionChangedEventArgs::AddedCells()
{
    return m_addedCells;
}

winrt::IVectorView<winrt::DataGridCellInfo> DataGridSelectionChangedEventArgs::RemovedCells()
{
    return m_removedCells;
}
