// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridColumn.h"
#include "DataGridBoundColumn.g.h"

class DataGridBoundColumn :
    public winrt::implementation::DataGridBoundColumnT<DataGridBoundColumn, DataGridColumn, winrt::composable>
{
public:
    ForwardRefToBaseReferenceTracker(DataGridColumn)

    DataGridBoundColumn();

    // Plain (non-DP) property so XAML hands the Binding object through instead of evaluating it.
    winrt::BindingBase Binding();
    void Binding(winrt::BindingBase const& value);

private:
    tracker_ref<winrt::BindingBase> m_binding{ this };
};
