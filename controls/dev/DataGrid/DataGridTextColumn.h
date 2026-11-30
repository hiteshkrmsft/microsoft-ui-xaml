// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridBoundColumn.h"
#include "DataGridTextColumn.g.h"

class DataGridTextColumn :
    public winrt::implementation::DataGridTextColumnT<DataGridTextColumn, DataGridBoundColumn>
{
public:
    ForwardRefToBaseReferenceTracker(DataGridBoundColumn)

    DataGridTextColumn();
};
