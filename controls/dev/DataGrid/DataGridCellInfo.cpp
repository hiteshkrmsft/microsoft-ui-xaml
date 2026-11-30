// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridCellInfo.h"
#include "DataGridCellInfo.properties.cpp"

DataGridCellInfo::DataGridCellInfo(winrt::IInspectable const& item, winrt::DataGridColumn const& column)
    : m_item(item)
    , m_column(column)
{
}

winrt::IInspectable DataGridCellInfo::Item()
{
    return m_item;
}

winrt::DataGridColumn DataGridCellInfo::Column()
{
    return m_column;
}
