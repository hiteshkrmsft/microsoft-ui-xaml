// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGridBoundColumn.h"
#include "DataGridBoundColumn.properties.cpp"

DataGridBoundColumn::DataGridBoundColumn()
{
}

winrt::BindingBase DataGridBoundColumn::Binding()
{
    return m_binding.get();
}

void DataGridBoundColumn::Binding(winrt::BindingBase const& value)
{
    m_binding.set(value);
}
