// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGridCellInfo.g.h"

class DataGridCellInfo :
    public winrt::implementation::DataGridCellInfoT<DataGridCellInfo>
{
public:
    DataGridCellInfo(winrt::IInspectable const& item, winrt::DataGridColumn const& column);

    winrt::IInspectable Item();
    winrt::DataGridColumn Column();

private:
    winrt::IInspectable m_item{ nullptr };
    winrt::DataGridColumn m_column{ nullptr };
};
