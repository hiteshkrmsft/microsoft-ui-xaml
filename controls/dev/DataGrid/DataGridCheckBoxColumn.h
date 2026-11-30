// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridBoundColumn.h"
#include "DataGridCheckBoxColumn.g.h"

class DataGridCheckBoxColumn :
    public winrt::implementation::DataGridCheckBoxColumnT<DataGridCheckBoxColumn, DataGridBoundColumn>
{
public:
    ForwardRefToBaseReferenceTracker(DataGridBoundColumn)

    DataGridCheckBoxColumn();
};
