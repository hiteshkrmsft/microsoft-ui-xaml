// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridSelectionChangedEventArgs.g.h"

class DataGridSelectionChangedEventArgs :
    public winrt::implementation::DataGridSelectionChangedEventArgsT<DataGridSelectionChangedEventArgs>
{
public:
    DataGridSelectionChangedEventArgs(
        winrt::IVectorView<winrt::IInspectable> const& addedItems,
        winrt::IVectorView<winrt::IInspectable> const& removedItems,
        winrt::IVectorView<winrt::DataGridCellInfo> const& addedCells,
        winrt::IVectorView<winrt::DataGridCellInfo> const& removedCells);

    winrt::IVectorView<winrt::IInspectable> AddedItems();
    winrt::IVectorView<winrt::IInspectable> RemovedItems();
    winrt::IVectorView<winrt::DataGridCellInfo> AddedCells();
    winrt::IVectorView<winrt::DataGridCellInfo> RemovedCells();

private:
    winrt::IVectorView<winrt::IInspectable> m_addedItems{ nullptr };
    winrt::IVectorView<winrt::IInspectable> m_removedItems{ nullptr };
    winrt::IVectorView<winrt::DataGridCellInfo> m_addedCells{ nullptr };
    winrt::IVectorView<winrt::DataGridCellInfo> m_removedCells{ nullptr };
};
