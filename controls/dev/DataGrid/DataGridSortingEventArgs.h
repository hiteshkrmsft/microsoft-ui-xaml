// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridSortingEventArgs.g.h"

class DataGridSortingEventArgs :
    public winrt::implementation::DataGridSortingEventArgsT<DataGridSortingEventArgs>
{
public:
    DataGridSortingEventArgs(
        winrt::DataGridColumn const& column,
        winrt::SortDirection direction,
        bool isAdditive);

    winrt::DataGridColumn Column();
    winrt::SortDirection Direction();
    bool IsAdditive();
    bool Cancel();
    void Cancel(bool value);
    bool Handled();
    void Handled(bool value);

private:
    winrt::DataGridColumn m_column{ nullptr };
    winrt::SortDirection m_direction{ winrt::SortDirection::None };
    bool m_isAdditive{ false };
    bool m_cancel{ false };
    bool m_handled{ false };
};
