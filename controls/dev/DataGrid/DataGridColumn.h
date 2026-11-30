// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridColumn.g.h"
#include "DataGridColumn.properties.h"

class DataGridColumn :
    public ReferenceTracker<DataGridColumn, winrt::implementation::DataGridColumnT, winrt::composable>,
    public DataGridColumnProperties
{
public:
    DataGridColumn();

    // Single property-changed callback (MUX_PROPERTY_CHANGED_CALLBACK_METHODNAME in DataGrid.idl).
    void OnPropertyChanged(const winrt::DependencyPropertyChangedEventArgs& args);
};
