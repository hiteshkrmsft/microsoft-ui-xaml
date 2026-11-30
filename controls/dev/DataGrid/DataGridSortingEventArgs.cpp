// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridSortingEventArgs.h"

DataGridSortingEventArgs::DataGridSortingEventArgs(
    winrt::DataGridColumn const& column,
    winrt::SortDirection direction,
    bool isAdditive)
    : m_column(column)
    , m_direction(direction)
    , m_isAdditive(isAdditive)
{
}

winrt::DataGridColumn DataGridSortingEventArgs::Column()
{
    return m_column;
}

winrt::SortDirection DataGridSortingEventArgs::Direction()
{
    return m_direction;
}

bool DataGridSortingEventArgs::IsAdditive()
{
    return m_isAdditive;
}

bool DataGridSortingEventArgs::Cancel()
{
    return m_cancel;
}

void DataGridSortingEventArgs::Cancel(bool value)
{
    m_cancel = value;
}

bool DataGridSortingEventArgs::Handled()
{
    return m_handled;
}

void DataGridSortingEventArgs::Handled(bool value)
{
    m_handled = value;
}
